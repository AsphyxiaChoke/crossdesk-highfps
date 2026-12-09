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

  const bool automatic_enable =
      privacy_sessions_.SetSupported(remote_id, supported
#ifdef _WIN32
          , PrivacyIdentityReady(remote_id)
#endif
      );
  ApplyPrivacyAdmission(remote_id, automatic_enable &&
#ifdef _WIN32
                        ShouldAutoEnablePrivacy(remote_id)
#else
                        config_center_->IsEnablePrivacyScreen()
#endif
  );
}

void GuiRuntime::ApplyPrivacyAdmission(const std::string& remote_id, bool automatic_enable) {
#ifdef _WIN32
  if (!privacy_automatic_owner_.empty() &&
      (!privacy_sessions_.IsOnlyController(privacy_automatic_owner_) ||
       !privacy_sessions_.Supports(privacy_automatic_owner_)))
    ForgetPrivacyConnection(privacy_automatic_owner_);
  if (pending_privacy_preference_ &&
      !privacy_sessions_.IsOnlyController(pending_privacy_preference_->controller))
    pending_privacy_preference_.reset();
#endif
  if (!privacy_sessions_.CanEnable()) {
    privacy_.Disable();
  } else if (automatic_enable && privacy_sessions_.IsOnlyController(remote_id)) {
#ifdef _WIN32
    if (!AutomaticPrivacyAllowed(remote_id) ||
        privacy_.Snapshot().local_unlock_revision != privacy_preference_unlock_revision_) return;
    privacy_automatic_owner_ = remote_id;
    privacy_active_preference_key_ = PrivacyPreferenceKey(remote_id);
#endif
    privacy_.EnableOnConnection();
  }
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
      privacy_sessions_.CanAutomaticallyEnable(remote_id, TrustedControllerAllowed(remote_id),
          IsWindowsPrivacyDesktopAvailable(), config_center_->IsPrivacyLocalUnlockAllowed());
}

void GuiRuntime::ForgetPrivacyConnection(const std::string& remote_id) {
  if (pending_privacy_preference_ && pending_privacy_preference_->controller == remote_id)
    pending_privacy_preference_.reset();
  if (privacy_automatic_owner_ == remote_id) {
    privacy_automatic_owner_.clear();
    privacy_.Disconnected();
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
  std::shared_lock session_lock(connection_status_mutex_);
  const auto found = connection_status_.find(remote_id);
  if (found == connection_status_.end() ||
      found->second != MiniRtcConnectionStatus::MiniRtcConnectionConnected ||
      !privacy_sessions_.Supports(remote_id)) return;
  const auto epoch = controller_connection_epochs_.find(remote_id);
  if (epoch == controller_connection_epochs_.end()) return;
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
    if (command.flag != PrivacyCommandFlag::query)
      privacy_sessions_.CancelAutomatic(remote_id);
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
          privacy_automatic_owner_.clear();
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
          (enable ? after.state == PrivacyState::starting || after.state == PrivacyState::on
                  : after.state == PrivacyState::stopping || after.state == PrivacyState::off)) {
        privacy_active_preference_key_ = key;
        privacy_automatic_owner_.clear();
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
    const auto waiting = privacy_sessions_.WaitingForAutomatic();
    if (!waiting.empty() && privacy_sessions_.TakeAutomatic(waiting, PrivacyIdentityReady(waiting)))
      ApplyPrivacyAdmission(waiting, ShouldAutoEnablePrivacy(waiting));
    const auto owner = privacy_automatic_owner_;
    if (!owner.empty() && (!config_center_->IsPrivacyLocalUnlockAllowed() ||
        !TrustedControllerAllowed(owner) || !privacy_sessions_.IsOnlyController(owner) ||
        !privacy_sessions_.Supports(owner) || !ShouldAutoEnablePrivacy(owner))) {
      ForgetPrivacyConnection(owner);
    } else if (!owner.empty() && privacy_.AutomaticRecoveryRequested() &&
               privacy_.Snapshot().local_unlock_revision == privacy_preference_unlock_revision_) {
      privacy_.ApplyAutomaticRecovery(AutomaticPrivacyAllowed(owner));
    }
#else
    if (!privacy_sessions_.CanEnable() || !config_center_->IsEnablePrivacyScreen())
      privacy_.CancelAutomaticResume();
#endif
    status = privacy_.Snapshot();
#ifdef _WIN32
    if (status.local_unlock_revision != privacy_preference_unlock_revision_) {
      privacy_preference_unlock_revision_ = status.local_unlock_revision;
      pending_privacy_preference_.reset();
      privacy_automatic_owner_.clear();
      if (!privacy_active_preference_key_.empty() &&
          !config_center_->RememberPrivacyLastEnabled(privacy_active_preference_key_, false))
        LOG_ERROR("Could not clear remembered privacy preference after local unlock");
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
    if (status.state == PrivacyState::off || status.state == PrivacyState::failed)
      privacy_active_preference_key_.clear();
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
