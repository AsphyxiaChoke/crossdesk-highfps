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
         found->second == MiniRtcConnectionStatus::MiniRtcConnectionConnected;
}

void GuiRuntime::SetControllerPrivacySupport(const std::string& remote_id,
                                           bool supported) {
  std::unique_lock lock(connection_status_mutex_);
  const auto found = connection_status_.find(remote_id);
  if (found == connection_status_.end()) return;
  if (found->second != MiniRtcConnectionStatus::MiniRtcConnectionConnected) {
    if (found->second == MiniRtcConnectionStatus::MiniRtcConnectionConnecting ||
        found->second == MiniRtcConnectionStatus::MiniRtcConnectionGathering) {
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
  if (privacy_preference_owner_ &&
      (!privacy_sessions_.IsOnlyController(privacy_preference_owner_->controller) ||
       !privacy_sessions_.Supports(privacy_preference_owner_->controller)))
    ForgetPrivacyConnection(privacy_preference_owner_->controller);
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
          IsWindowsPrivacyDesktopAvailable(), config_center_->IsPrivacyLocalUnlockAllowed());
}

uint64_t GuiRuntime::PrivacyTransportEpoch(const std::string& remote_id) const {
  const auto current = controller_connection_epochs_.find(remote_id);
  return current == controller_connection_epochs_.end()
      ? 0 : privacy_sessions_.TransportEpoch(remote_id, current->second);
}

void GuiRuntime::ForgetPrivacyConnection(const std::string& remote_id) {
  if (pending_privacy_preference_ && pending_privacy_preference_->controller == remote_id)
    pending_privacy_preference_.reset();
  if (privacy_preference_owner_ && privacy_preference_owner_->controller == remote_id) {
    const bool automatic = privacy_preference_owner_->automatic;
    privacy_preference_owner_.reset();
    if (automatic) privacy_.Disconnected();
  }
}

bool GuiRuntime::WaitingForPrivacyDisplay() {
  if (unattended_host_) {
    if (!local_gui_ready_) return false;
    // The frontend owns the guard. Allow its mirrored admission to catch up
    // within the existing hello deadline, even if the host got metadata early.
    if (frontend_auto_display_off_) {
      const auto now = SDL_GetTicks();
      std::lock_guard lock(display_resolution_commands_mutex_);
      for (const auto& [id, initial] : initial_display_resolutions_)
        if (!PrivacySessionPolicy::IsWebController(id) && now < initial.state.deadline)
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
          privacy_.Snapshot().state == PrivacyState::starting);
}

bool GuiRuntime::DeferDisplayPublication() {
  if (display_publication_pending_.load()) return true;
  if (!WaitingForPrivacyDisplay()) return false;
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
      found->second != MiniRtcConnectionStatus::MiniRtcConnectionConnected) return;
  const auto epoch = controller_connection_epochs_.find(remote_id);
  if (epoch == controller_connection_epochs_.end()) return;
#ifdef _WIN32
  // 显式命令一到即撤销候选，防止 GUI 已取出上一批命令时抢先自动开启。
  privacy_sessions_.OnPrivacyCommand(remote_id, command.flag);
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
                    config_center_->IsPrivacyLocalUnlockAllowed(),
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
  for (const auto& [remote_id, command, queued_epoch] : commands) {
    if (!TrustedControllerAllowed(remote_id)) continue;
    // Keep admission and activation under the connection lock so an unknown
    // controller cannot join between the capability check and enabling.
    std::unique_lock lock(connection_status_mutex_);
    const auto found = connection_status_.find(remote_id);
    const auto epoch = controller_connection_epochs_.find(remote_id);
    if (epoch == controller_connection_epochs_.end() || epoch->second != queued_epoch ||
        found == connection_status_.end() ||
        found->second != MiniRtcConnectionStatus::MiniRtcConnectionConnected ||
        !privacy_sessions_.Supports(remote_id)) continue;
#ifdef _WIN32
    const bool explicit_toggle = command.flag == PrivacyCommandFlag::enable ||
                                 command.flag == PrivacyCommandFlag::disable;
    const auto before = privacy_.Snapshot();
    auto key = explicit_toggle && !unattended_host_ && privacy_sessions_.IsOnlyController(remote_id)
        ? PrivacyPreferenceKey(remote_id) : std::string{};
#endif
    if (command.flag == PrivacyCommandFlag::enable) {
      if (privacy_sessions_.CanEnable())
        privacy_.Enable(command.block_local_input);
    } else if (command.flag == PrivacyCommandFlag::lock) {
      if (privacy_sessions_.CanEnable()) {
        if (config_center_->SetPrivacyLocalUnlock(false) == 0) {
#ifdef _WIN32
          // 这是用户明确锁定，不再归自动恢复路径负责。
          privacy_preference_owner_.reset();
#endif
          privacy_settings_changed_ = true;
          SyncPrivacyScreenSettings();
          privacy_.Enable(true, true);
        } else {
          privacy_.RejectCommand("Could not save the local privacy unlock setting; try again");
        }
      }
    } else if (command.flag == PrivacyCommandFlag::disable) {
      privacy_.Disable();
    }
#ifdef _WIN32
    if (command.flag != PrivacyCommandFlag::query) pending_privacy_preference_.reset();
    if (explicit_toggle && !key.empty()) {
      const auto after = privacy_.Snapshot();
      const bool enable = command.flag == PrivacyCommandFlag::enable;
      if (after.revision != before.revision &&
          before.local_unlock_revision == privacy_preference_unlock_revision_ &&
          after.local_unlock_revision == before.local_unlock_revision &&
          (enable ? after.state == PrivacyState::starting || after.state == PrivacyState::on
                  : after.state == PrivacyState::stopping || after.state == PrivacyState::off)) {
        privacy_preference_owner_ = PrivacyPreferenceOwner{remote_id, key,
            PrivacyTransportEpoch(remote_id), before.local_unlock_revision, false};
        pending_privacy_preference_ = PrivacyPreferenceRequest{remote_id, std::move(key), queued_epoch,
            SDL_GetTicks() + 180000, before.revision, before.local_unlock_revision, enable};
      }
    }
#endif
    last_privacy_status_tick_ = 0;
  }
  PrivacyStatus status{};
  const uint64_t now = SDL_GetTicks();
  std::vector<std::string> controllers;
  {
    std::unique_lock lock(connection_status_mutex_);
#ifdef _WIN32
    // 先接收本轮管道镜像和显式命令，再在会话写锁内检查并消费首次机会。
    const auto waiting = privacy_sessions_.WaitingForAutomatic();
    if (!waiting.empty()) {
      const auto epoch = PrivacyTransportEpoch(waiting);
      const auto unlock_revision = privacy_.Snapshot().local_unlock_revision;
      const auto key = PrivacyPreferenceKey(waiting);
      const bool lan = waiting.rfind("lan/", 0) == 0;
      const bool identity_ready = !lan || !key.empty();
      const bool allowed = epoch && !unattended_host_ &&
          TrustedControllerAllowed(waiting) && config_center_->IsPrivacyLocalUnlockAllowed() &&
          unlock_revision == privacy_preference_unlock_revision_ &&
          privacy_sessions_.MirroredAutomaticAllowed(
              waiting, local_host_ ? local_host_->Attachment() : 0) &&
          (!identity_ready || PrivacySessionPolicy::RememberedOrDefault(
              config_center_->PrivacyLastEnabled(key), config_center_->IsEnablePrivacyScreen()));
      const auto desktop_ready = [&] {
        // 服务镜像先等恢复采样，避免锁屏时发出的旧探测挂起刚启动的遮屏。
        if (managed_host_frontend_ && !lan && local_interactive_stage_ != "user-desktop")
          return false;
        return !windows_consent_ui_.load() &&
               !IsSecureDesktopInteractionRequired(local_interactive_stage_) &&
               IsWindowsPrivacyDesktopAvailable();
      };
      switch (privacy_sessions_.TakeAutomatic(waiting, allowed, identity_ready, desktop_ready)) {
        case PrivacySessionPolicy::AutomaticAction::report_desktop_wait:
          LOG_INFO("Privacy: desktop not ready; deferring automatic activation (epoch={})", epoch);
          break;
        case PrivacySessionPolicy::AutomaticAction::enable:
          privacy_preference_owner_ = PrivacyPreferenceOwner{
              waiting, key, epoch, unlock_revision, true};
          privacy_.EnableOnConnection();
          break;
        case PrivacySessionPolicy::AutomaticAction::none:
          break;
      }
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
      } else if (owner.automatic && privacy_.AutomaticRecoveryRequested() &&
                 privacy_.Snapshot().local_unlock_revision == privacy_preference_unlock_revision_) {
        privacy_.ApplyAutomaticRecovery(AutomaticPrivacyAllowed(id));
      }
    }
    bool automatic_intent = false;
    status = privacy_.Snapshot(&automatic_intent);
#else
    if (!privacy_sessions_.CanEnable() || !config_center_->IsEnablePrivacyScreen())
      privacy_.CancelAutomaticResume();
    status = privacy_.Snapshot();
#endif
#ifdef _WIN32
    if (status.local_unlock_revision != privacy_preference_unlock_revision_) {
      privacy_preference_unlock_revision_ = status.local_unlock_revision;
      pending_privacy_preference_.reset();
      if (privacy_preference_owner_) {
        const auto& owner = *privacy_preference_owner_;
        if (owner.ShouldRememberUnlock(owner.controller, PrivacyTransportEpoch(owner.controller), status) &&
            !config_center_->RememberPrivacyLastEnabled(owner.key, false))
          LOG_ERROR("Could not clear remembered privacy preference after local unlock");
        privacy_preference_owner_.reset();
      }
    }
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
      if (state == MiniRtcConnectionStatus::MiniRtcConnectionConnected &&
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
