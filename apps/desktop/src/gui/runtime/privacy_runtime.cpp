#include <SDL3/SDL_timer.h>

/*
 * @Author: DI JUNKUN
 * @Date: 2026-09-11
 * Copyright (c) 2026 by DI JUNKUN, All Rights Reserved.
 */

#include <cstring>
#include <shared_mutex>

#include "rd_log.h"
#include "config_center/signal_server_settings.h"
#include "localization.h"
#include "runtime/gui_runtime.h"

#ifdef _WIN32
#include "platform/windows/service/interactive_state.h"
#endif

namespace crossdesk {

bool GuiRuntime::IsAuthorizedController(const std::string& remote_id) {
  if (!TrustedControllerAllowed(remote_id)) return false;
  if (remote_id.rfind("lan/", 0) == 0) {
    const auto events = ControllerEvents(remote_id);
    if (!events || !events->DataAllowed()) return false;
  }
  // Connections appear here only after the existing password/signalling/RTC
  // admission path. Outgoing/viewer sessions live in remote_sessions_ instead.
  std::shared_lock lock(connection_status_mutex_);
  const auto found = connection_status_.find(remote_id);
  return found != connection_status_.end() &&
         found->second == MiniRtcConnectionConnected;
}

void GuiRuntime::SetControllerPrivacySupport(const std::string& remote_id,
                                           bool supported) {
  std::unique_lock lock(connection_status_mutex_);
  const auto found = connection_status_.find(remote_id);
  if (found == connection_status_.end()) return;
  if (found->second != MiniRtcConnectionConnected) {
    if (found->second == MiniRtcConnectionConnecting ||
        found->second == MiniRtcConnectionGathering) {
      privacy_sessions_.RememberSupport(remote_id, supported);
      LOG_INFO("Privacy: retained early controller capability, supported={}",
               supported);
    }
    return;
  }

  privacy_sessions_.SetSupported(remote_id, supported);
  ApplyPrivacyAdmission();
}

void GuiRuntime::ApplyPrivacyAdmission() {
#ifdef _WIN32
  // 第二控制端可能先于 GUI 下一拍到达，先按原设备和传输代次处理急停。
  SyncLocalPrivacyUnlockLocked(privacy_.Snapshot());
  if (privacy_preference_owner_ &&
      (!privacy_sessions_.IsOnlyController(privacy_preference_owner_->controller) ||
       !privacy_sessions_.Supports(privacy_preference_owner_->controller)))
    ForgetPrivacyConnection(privacy_preference_owner_->controller);
  if (deferred_privacy_enable_) {
    const auto& id = deferred_privacy_enable_->request.remote_id;
    if (!privacy_sessions_.IsOnlyController(id) || !privacy_sessions_.Supports(id))
      deferred_privacy_enable_.reset();
  }
  if (pending_privacy_preference_ &&
      !privacy_sessions_.IsOnlyController(pending_privacy_preference_->controller))
    pending_privacy_preference_.reset();
#endif
  if (!privacy_sessions_.CanEnable()) {
    privacy_.Disable();
    return;
  }
#ifndef _WIN32
  const auto waiting = privacy_sessions_.WaitingForAutomatic();
  if (privacy_sessions_.TakeAutomatic(waiting, config_center_->IsEnablePrivacyScreen(),
                                    true, [] { return true; }) ==
      PrivacySessionPolicy::AutomaticAction::enable)
    privacy_.EnableOnConnection();
#endif
}

#ifdef _WIN32
std::string GuiRuntime::PrivacyPreferenceKey(const std::string& remote_id) {
  if (remote_id.rfind("lan/", 0) == 0) {
    const auto verified = VerifiedController(remote_id);
    return verified && !verified->public_key.empty()
        ? nlohmann::json::array({"lan", verified->public_key}).dump() : std::string{};
  }
  // 采用信令已接纳的传输 ID，不使用 HostInfo 自报的设备名称或身份。
  const auto id = Thumbnail::IncomingCloudControllerId(remote_id);
  if (id.empty() || id.rfind("peer-", 0) == 0 || PrivacySessionPolicy::IsWebController(remote_id))
    return {};
  const auto [self_hosted, server, port] = GetSignalServerSettings(*config_center_);
  return nlohmann::json::array({"signal", self_hosted, server, port, id}).dump();
}

bool GuiRuntime::ShouldAutoEnablePrivacy(const std::string& remote_id) {
  if (!PrivacyIdentityReady(remote_id)) return false;
  return PrivacySessionPolicy::RememberedOrDefault(
      config_center_->PrivacyLastEnabled(PrivacyPreferenceKey(remote_id)),
      config_center_->IsEnablePrivacyScreen());
}

bool GuiRuntime::PrivacyIdentityReady(const std::string& remote_id) {
  return remote_id.rfind("lan/", 0) != 0 || !PrivacyPreferenceKey(remote_id).empty();
}

bool GuiRuntime::AutomaticPrivacyAllowed(const std::string& remote_id) {
  return !unattended_host_ && !PrivacySessionPolicy::IsWebController(remote_id) &&
      PrivacyIdentityReady(remote_id) &&
      privacy_sessions_.MirroredAutomaticAllowed(remote_id, local_host_ ? local_host_->Attachment() : 0) &&
      privacy_sessions_.CanAutomaticallyEnable(remote_id, TrustedControllerAllowed(remote_id),
          IsWindowsPrivacyDesktopAvailable(config_center_->GetPrivacyScreenMode() == PrivacyScreenMode::display_off), config_center_->IsPrivacyLocalUnlockAllowed());
}

uint64_t GuiRuntime::PrivacyTransportEpoch(const std::string& remote_id) const {
  const auto current = controller_connection_epochs_.find(remote_id);
  return current == controller_connection_epochs_.end()
      ? 0 : privacy_sessions_.TransportEpoch(remote_id, current->second);
}

bool GuiRuntime::InitialPrivacyAllowed(const std::string& id, const std::string& key,
                                       bool identity_ready) {
  if (!identity_ready) {
    // 复用验签期限，旧客户端不提供证明时不能永久遮挡普通帧。
    std::lock_guard lock(controller_trust_mutex_);
    const auto proof = controller_trust_.find(id);
    if (proof == controller_trust_.end() || proof->second.invalid || proof->second.closing ||
        (!proof->second.verified && std::chrono::steady_clock::now() >= proof->second.deadline))
      return false;
  }
  return !unattended_host_ && PrivacyTransportEpoch(id) && TrustedControllerAllowed(id) &&
         config_center_->IsPrivacyLocalUnlockAllowed() &&
         privacy_.Snapshot().local_unlock_revision == privacy_preference_unlock_revision_ &&
         privacy_sessions_.MirroredAutomaticAllowed(id, local_host_ ? local_host_->Attachment() : 0) &&
         (!identity_ready || privacy_sessions_.AllowsInitialPreference(
              config_center_->PrivacyLastEnabled(key), config_center_->IsEnablePrivacyScreen()));
}

bool GuiRuntime::PendingInitialPrivacy() {
  std::shared_lock lock(connection_status_mutex_);
  if (deferred_privacy_enable_) return true;
  const auto& id = privacy_sessions_.WaitingForAutomatic();
  if (id.empty() || !privacy_sessions_.Supports(id)) return false;
  const auto key = PrivacyPreferenceKey(id);
  const bool identity_ready = id.rfind("lan/", 0) != 0 || !key.empty();
  // 身份确认前只延迟普通帧；真正开启仍须等到验签和设备偏好复核通过。
  return privacy_sessions_.IsOnlyController(id) && InitialPrivacyAllowed(id, key, identity_ready);
}

void GuiRuntime::SyncLocalPrivacyUnlockLocked(const PrivacyStatus& status) {
  if (status.local_unlock_revision == privacy_preference_unlock_revision_) return;
  privacy_preference_unlock_revision_ = status.local_unlock_revision;
  pending_privacy_preference_.reset();
  if (deferred_privacy_enable_ &&
      deferred_privacy_enable_->unlock_revision != status.local_unlock_revision)
    deferred_privacy_enable_.reset();
  if (!privacy_sessions_.WaitingForAutomatic().empty())
    privacy_sessions_.OnPrivacyCommand(privacy_sessions_.WaitingForAutomatic(),
                                       PrivacyCommandFlag::disable);
  if (privacy_preference_owner_) {
    const auto& owner = *privacy_preference_owner_;
    if (owner.ShouldRememberUnlock(owner.controller, PrivacyTransportEpoch(owner.controller), status) &&
        !config_center_->RememberPrivacyLastEnabled(owner.key, false))
      LOG_ERROR("Could not clear remembered privacy preference after local unlock");
    privacy_preference_owner_.reset();
  }
}

void GuiRuntime::TrackExplicitPrivacyPreference(const std::string& id, std::string key,
                                                 uint64_t epoch, const PrivacyStatus& before,
                                                 bool enable) {
  if (key.empty()) return;
  const auto after = privacy_.Snapshot();
  if (after.revision == before.revision ||
      before.local_unlock_revision != privacy_preference_unlock_revision_ ||
      after.local_unlock_revision != before.local_unlock_revision ||
      !(enable ? after.state == PrivacyState::starting || after.state == PrivacyState::on
               : after.state == PrivacyState::stopping || after.state == PrivacyState::off)) return;
  // 已提交的自动开启和手机的一次显式开启可重合；保留原启动的恢复责任。
  if (!enable || !privacy_preference_owner_ || !privacy_preference_owner_->automatic ||
      !privacy_preference_owner_->Matches(id, PrivacyTransportEpoch(id)))
    privacy_preference_owner_ = PrivacyPreferenceOwner{id, key, PrivacyTransportEpoch(id),
                                                         before.local_unlock_revision, false};
  pending_privacy_preference_ = PrivacyPreferenceRequest{id, std::move(key), epoch,
      SDL_GetTicks() + 180000, before.revision, before.local_unlock_revision, enable};
}

void GuiRuntime::ForgetPrivacyConnection(const std::string& remote_id) {
  if (deferred_privacy_enable_ && deferred_privacy_enable_->request.remote_id == remote_id)
    deferred_privacy_enable_.reset();
  if (pending_privacy_preference_ && pending_privacy_preference_->controller == remote_id)
    pending_privacy_preference_.reset();
  if (privacy_preference_owner_ && privacy_preference_owner_->controller == remote_id) {
    SyncLocalPrivacyUnlockLocked(privacy_.Snapshot());
    if (!privacy_preference_owner_) return;
    const bool automatic = privacy_preference_owner_->automatic;
    privacy_preference_owner_.reset();
    if (automatic) privacy_.Disconnected();
  }
}

bool GuiRuntime::WaitingForPrivacyDisplay() {
  if (virtual_follow_.Transitioning()) return true;
  if (unattended_host_) {
    if (!local_gui_ready_) return false;
    if (host_display_recovery_.Pending()) return true;
    if (frontend_display_off_mode_ && PrivacySessionPolicy::AwaitingDisplayAck(
          frontend_applied_controller_sequence_, host_display_barrier_sequence_,
          SDL_GetTicks(), host_display_barrier_deadline_)) return true;
    // The frontend owns the guard. Allow its mirrored admission to catch up
    // within the existing hello deadline, even if the host got metadata early.
    if (frontend_auto_display_off_) {
      const auto now = SDL_GetTicks();
      std::lock_guard lock(display_resolution_commands_mutex_);
      for (const auto& [id, initial] : initial_display_resolutions_)
        if (!PrivacySessionPolicy::IsWebController(id) && now < initial.state.capture_deadline)
          return true;
    }
    return frontend_preparing_display_off_;
  }
  // A controller's privacy capability can arrive after Connected. Reuse the
  // bounded display handshake for legacy peers that never send a hello.
  if (config_center_->IsEnablePrivacyScreen() &&
      config_center_->GetPrivacyScreenMode() == PrivacyScreenMode::display_off &&
      !DisplayResolutionsReadyForCapture())
    return true;
  return privacy_.PreparingDisplayOff() ||
         (config_center_->GetPrivacyScreenMode() == PrivacyScreenMode::display_off &&
          (PendingInitialPrivacy() || privacy_.Snapshot().state == PrivacyState::starting));
}

bool GuiRuntime::DeferDisplayPublication(bool user_frame) {
  // 普通帧以采集来源为准；显示信息沿用桌面探测，不能让旧的 UAC 缓存放行普通帧。
  const bool pending = display_publication_pending_.load() || WaitingForPrivacyDisplay();
  if (!pending || !PrivacySessionPolicy::HoldFirstFrame(
        config_center_->GetPrivacyScreenMode() == PrivacyScreenMode::display_off || unattended_host_,
        user_frame || (!windows_consent_ui_.load() && IsWindowsPrivacyDesktopAvailable(config_center_->GetPrivacyScreenMode() == PrivacyScreenMode::display_off)), pending)) return false;
  if (!display_publication_pending_.exchange(true))
    LOG_INFO("Privacy: deferring desktop video and display geometry");
  return true;
}
#endif

void GuiRuntime::QueuePrivacyCommand(const std::string& remote_id,
                                     const PrivacyCommand& command) {
  if (!TrustedControllerAllowed(remote_id)) return;
#ifdef _WIN32
  std::unique_lock session_lock(connection_status_mutex_);
#else
  std::shared_lock session_lock(connection_status_mutex_);
#endif
  const auto found = connection_status_.find(remote_id);
  if (found == connection_status_.end() ||
      found->second != MiniRtcConnectionConnected) return;
  const auto epoch = controller_connection_epochs_.find(remote_id);
  if (epoch == controller_connection_epochs_.end()) return;
#ifdef _WIN32
  const bool had_candidate = privacy_sessions_.WaitingForAutomatic() == remote_id;
  privacy_sessions_.OnPrivacyCommand(remote_id, command.flag);
  if (command.flag != PrivacyCommandFlag::query) deferred_privacy_enable_.reset();
  if (command.flag == PrivacyCommandFlag::enable && !unattended_host_ &&
      privacy_sessions_.IsOnlyController(remote_id) && privacy_sessions_.Supports(remote_id)) {
    // 显式开启接管首次候选。保留命令输入策略和设备记忆，不改成自动命令。
    const auto unlock_revision = privacy_.Snapshot().local_unlock_revision;
    deferred_privacy_enable_ = DeferredPrivacyEnable{{remote_id, command, epoch->second},
        unlock_revision, had_candidate ? 0 : SDL_GetTicks() + 10000, ++next_privacy_enable_};
    return;
  }
#endif
  if (!privacy_sessions_.Supports(remote_id)) return;
  std::lock_guard lock(privacy_commands_mutex_);
  if (privacy_commands_.size() >= 32) return;
  LOG_INFO("Privacy: queued controller command, flag={}",
           static_cast<int>(command.flag));
  privacy_commands_.push_back({remote_id, command, epoch->second});
}

void GuiRuntime::SyncPrivacyScreenSettings() {
  const int language = localization::detail::ClampLanguageIndex(
      static_cast<int>(config_center_->GetLanguage()));
  const auto mode = config_center_->GetPrivacyScreenMode();
  privacy_.SetText({localization::privacy_screen_unlock_hint[language],
                    localization::privacy_screen_locked_hint[language],
                    config_center_->IsPrivacyLocalUnlockAllowed()
                        ? config_center_->LocalShortcuts()[shortcuts::PrivacyUnlock] : 0,
                    mode == PrivacyScreenMode::black,
                    mode == PrivacyScreenMode::display_off});
}

void GuiRuntime::HandlePrivacy() {
  SyncPrivacyScreenSettings();
  std::deque<QueuedPrivacyCommand> commands;
  {
    std::lock_guard lock(privacy_commands_mutex_);
    commands.swap(privacy_commands_);
  }
#ifdef _WIN32
  {
    std::unique_lock lock(connection_status_mutex_);
    SyncLocalPrivacyUnlockLocked(privacy_.Snapshot());
  }
  const auto attachment = local_host_ ? local_host_->Attachment() : 0;
  const auto& mirror = local_host_status_.values;
  const bool service_capture_managed = managed_host_frontend_ && attachment &&
      mirror.contains("controllers") && !mirror.at("controllers").empty();
  const bool privacy_needs_desktop = [&] {
    std::shared_lock lock(connection_status_mutex_);
    return !commands.empty() || privacy_.Engaged() || deferred_privacy_enable_ || privacy_preference_owner_ ||
           !privacy_sessions_.WaitingForAutomatic().empty();
  }();
  const bool desktop_ready = privacy_needs_desktop && !windows_consent_ui_.load() &&
                             IsWindowsPrivacyDesktopAvailable(config_center_->GetPrivacyScreenMode() == PrivacyScreenMode::display_off);
  if (service_capture_managed && privacy_needs_desktop) {
    if (!desktop_ready) privacy_.SuspendForDesktop();
    const bool capture_ready = desktop_ready && mirror.value("capture", false);
    if (privacy_.CaptureReady() != capture_ready) privacy_.CaptureChanged(capture_ready);
    if (desktop_ready) privacy_.ResumeAfterDesktopRecovery();
  }
#endif
  for (const auto& [remote_id, command, queued_epoch] : commands) {
    if (!TrustedControllerAllowed(remote_id)) continue;
    // Keep admission and activation under the connection lock so an unknown
    // controller cannot join between the capability check and enabling.
    std::unique_lock lock(connection_status_mutex_);
    const auto found = connection_status_.find(remote_id);
    const auto epoch = controller_connection_epochs_.find(remote_id);
    if (epoch == controller_connection_epochs_.end() || epoch->second != queued_epoch ||
        found == connection_status_.end() ||
        found->second != MiniRtcConnectionConnected ||
        !privacy_sessions_.Supports(remote_id)) continue;
#ifdef _WIN32
    const bool explicit_toggle = command.flag == PrivacyCommandFlag::enable ||
                                 command.flag == PrivacyCommandFlag::disable;
    const auto before = privacy_.Snapshot();
    auto key = explicit_toggle && !unattended_host_ && privacy_sessions_.IsOnlyController(remote_id)
        ? PrivacyPreferenceKey(remote_id) : std::string{};
#endif
    if (command.flag == PrivacyCommandFlag::enable) {
      if (privacy_sessions_.CanEnable()) {
#ifdef _WIN32
        if (desktop_ready)
          privacy_.Enable(command.block_local_input);
        else
          privacy_.RejectCommand("Privacy screen is unavailable on the lock screen or secure desktop");
#else
        privacy_.Enable(command.block_local_input);
#endif
      }
    } else if (command.flag == PrivacyCommandFlag::lock) {
      if (privacy_sessions_.CanEnable()) {
        if (config_center_->SetPrivacyLocalUnlock(false) == 0) {
#ifdef _WIN32
          // 这是用户明确锁定，不再归自动恢复路径负责。
          SyncLocalPrivacyUnlockLocked(privacy_.Snapshot());
          privacy_preference_owner_.reset();
#endif
          privacy_settings_changed_ = true;
          SyncPrivacyScreenSettings();
#ifdef _WIN32
          if (desktop_ready)
            privacy_.Enable(true, true);
          else
            privacy_.RejectCommand("Privacy screen is unavailable on the lock screen or secure desktop");
#else
          privacy_.Enable(true, true);
#endif
        } else {
          privacy_.RejectCommand("Could not save the local privacy unlock setting; try again");
        }
      }
    } else if (command.flag == PrivacyCommandFlag::disable) {
      privacy_.Disable();
    }
#ifdef _WIN32
    if (command.flag != PrivacyCommandFlag::query) pending_privacy_preference_.reset();
    if (explicit_toggle)
      TrackExplicitPrivacyPreference(remote_id, std::move(key), queued_epoch, before,
                                     command.flag == PrivacyCommandFlag::enable);
#endif
    last_privacy_status_tick_ = 0;
  }
  PrivacyStatus status{};
  const uint64_t now = SDL_GetTicks();
  std::vector<std::string> controllers;
  {
    std::unique_lock lock(connection_status_mutex_);
#ifdef _WIN32
    bool waiting_for_drain = false;
    using Action = LocalHostStatus::PrivacyAction;
    const auto commit_after_input = [&](const std::string& id, Action action, uint64_t revision, auto commit) {
      if (!managed_host_frontend_ || (!attachment && id.rfind("lan/", 0) == 0)) {
        commit();
      } else if (local_host_ && attachment) {
        auto& host = local_host_status_;
        waiting_for_drain = true;
        if (host.BeginPrivacyDrain({action, attachment, controller_connection_epochs_.at(id), revision})) {
          if (!local_host_->Send({{"op", "privacy_drain"}, {"request", host.privacy_drain}}, attachment))
            host.ClearPrivacyDrain();
        } else if (host.privacy_drained == host.controller_sequence && !host.controllers_dirty &&
                   local_host_->WithDrainedInput(attachment, commit)) {
          host.ClearPrivacyDrain();
          waiting_for_drain = false;
        }
      }
    };
    if (deferred_privacy_enable_) {
      auto& deferred = *deferred_privacy_enable_;
      const auto& [id, command, queued_epoch] = deferred.request;
      const auto current = controller_connection_epochs_.find(id);
      const auto before = privacy_.Snapshot();
      const bool allowed = current != controller_connection_epochs_.end() && current->second == queued_epoch &&
          TrustedControllerAllowed(id) && privacy_sessions_.IsOnlyController(id) &&
          privacy_sessions_.Supports(id) && before.local_unlock_revision == deferred.unlock_revision;
      const auto action = PrivacySessionPolicy::DeferredEnable(
          allowed, desktop_ready, privacy_.CaptureReady(),
          now, deferred.capture_deadline);
      if (action == PrivacySessionPolicy::DeferredEnableAction::cancel) {
        deferred_privacy_enable_.reset();
      } else if (action == PrivacySessionPolicy::DeferredEnableAction::enable) {
        auto key = PrivacyPreferenceKey(id);
        commit_after_input(id, Action::explicit_enable, deferred.revision, [&] {
          // 控制器等待新采集就绪，并在执行前再由 Windows 后端检查桌面。
          pending_privacy_preference_.reset();
          privacy_.Enable(command.block_local_input, true, deferred.unlock_revision);
          TrackExplicitPrivacyPreference(id, std::move(key), queued_epoch, before, true);
          deferred_privacy_enable_.reset();
          last_privacy_status_tick_ = 0;
        });
      } else if (action == PrivacySessionPolicy::DeferredEnableAction::expire) {
        deferred_privacy_enable_.reset();
        privacy_.RejectCommand("Windows desktop capture did not become ready");
      }
    }
    const auto waiting = privacy_sessions_.WaitingForAutomatic();
    if (!waiting.empty()) {
      const auto epoch = PrivacyTransportEpoch(waiting);
      const auto unlock_revision = privacy_.Snapshot().local_unlock_revision;
      const auto key = PrivacyPreferenceKey(waiting);
      const bool identity_ready = waiting.rfind("lan/", 0) != 0 || !key.empty();
      const bool allowed = InitialPrivacyAllowed(waiting, key, identity_ready);
      const auto decide = [&] {
        switch (privacy_sessions_.TakeAutomatic(waiting, allowed, identity_ready,
                                               [&] { return desktop_ready; })) {
          case PrivacySessionPolicy::AutomaticAction::report_desktop_wait:
            LOG_INFO("Privacy: desktop not ready; deferring automatic activation (epoch={})", epoch);
            break;
          case PrivacySessionPolicy::AutomaticAction::enable:
            privacy_preference_owner_ = PrivacyPreferenceOwner{waiting, key, epoch, unlock_revision, true};
            privacy_.EnableOnConnection(unlock_revision);
            break;
          case PrivacySessionPolicy::AutomaticAction::none:
            break;
        }
      };
      if (desktop_ready && privacy_sessions_.AutomaticReady(waiting, allowed, identity_ready))
        commit_after_input(waiting, Action::initial, epoch, decide);
      else
        decide();
    }
    if (privacy_preference_owner_) {
      const auto& owner = *privacy_preference_owner_;
      const auto& id = owner.controller;
      if (!owner.Matches(id, PrivacyTransportEpoch(id)) ||
          !TrustedControllerAllowed(id) || !privacy_sessions_.IsOnlyController(id) ||
          !privacy_sessions_.Supports(id) || !PrivacyIdentityReady(id) ||
          (owner.automatic && (!config_center_->IsPrivacyLocalUnlockAllowed() ||
             !privacy_sessions_.MirroredAutomaticAllowed(id, local_host_ ? local_host_->Attachment() : 0) ||
             !ShouldAutoEnablePrivacy(id)))) {
        ForgetPrivacyConnection(id);
      } else if (owner.automatic && !deferred_privacy_enable_) {
        const auto recovery = privacy_.AutomaticRecoveryRequest();
        if (recovery && desktop_ready && AutomaticPrivacyAllowed(id) &&
            privacy_.Snapshot().local_unlock_revision == privacy_preference_unlock_revision_)
          commit_after_input(id, Action::recovery, recovery, [&] { privacy_.ApplyAutomaticRecovery(recovery); });
      }
    }
    if (!waiting_for_drain) local_host_status_.ClearPrivacyDrain();
    bool automatic_intent = false;
    status = privacy_.Snapshot(&automatic_intent);
#else
    if (!privacy_sessions_.CanEnable() || !config_center_->IsEnablePrivacyScreen())
      privacy_.CancelAutomaticResume();
    status = privacy_.Snapshot();
#endif
#ifdef _WIN32
    SyncLocalPrivacyUnlockLocked(status);
    if (pending_privacy_preference_) {
      const auto& pending = *pending_privacy_preference_;
      const auto epoch = controller_connection_epochs_.find(pending.controller);
      if (epoch == controller_connection_epochs_.end() || !pending.Matches(epoch->first, epoch->second) ||
          !privacy_sessions_.IsOnlyController(pending.controller) || pending.Invalid(status, now)) {
        pending_privacy_preference_.reset();
      } else if (pending.Confirmed(status)) {
        if (!config_center_->RememberPrivacyLastEnabled(pending.key, pending.enabled))
          LOG_ERROR("Could not save confirmed privacy preference");
        pending_privacy_preference_.reset();
      }
    }
    if (privacy_preference_owner_ && !privacy_preference_owner_->KeepAfterStatus(status, automatic_intent))
      privacy_preference_owner_.reset();
#endif
    for (const auto& [id, state] : connection_status_)
      if (state == MiniRtcConnectionConnected &&
          privacy_sessions_.Supports(id))
        controllers.push_back(id);
    if (!privacy_sessions_.CanEnable()) {
      status.state = PrivacyState::unsupported;
      status.supported = false;
      status.input_block_supported = false;
      std::strcpy(status.reason,
                  "A connected controller does not support privacy screen");
    }
  }
  if (last_privacy_status_tick_ != 0 &&
       status.revision == last_privacy_revision_ &&
       now - last_privacy_status_tick_ < 1000)
    return;
  RemoteAction action{};
  action.type = ControlType::privacy_status;
  action.ps = status;
  const auto message = action.to_json();
  bool sent = true;
  for (const auto& id : controllers) {
    const int result = SendControllerData(id, message.data(), message.size(),
                                          control_data_label_.c_str());
    if (result != 0) {
      sent = false;
      LOG_WARN("Privacy status send failed, ret={}", result);
    }
  }
  if (sent) {
    last_privacy_revision_ = status.revision;
    last_privacy_status_tick_ = now;
  }
}

}  // namespace crossdesk
