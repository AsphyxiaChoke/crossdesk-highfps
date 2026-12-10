/*
 * @Author: DI JUNKUN
 * @Date: 2026-09-15
 * Copyright (c) 2026 by DI JUNKUN, All Rights Reserved.
 */

#ifndef _PRIVACY_SESSION_POLICY_H_
#define _PRIVACY_SESSION_POLICY_H_

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>

#include "platform/windows/service/local_host_attachment.h"
#include "remote_action.h"

namespace crossdesk {

// Guarded by GuiRuntime's connection_status_mutex_. Privacy covers the local
// displays, so every connected controller must explicitly support its controls.
class PrivacySessionPolicy {
 public:
  enum class AutomaticAction { none, report_desktop_wait, enable };

  // Web controllers render through the browser and expose no privacy UI.
  static bool IsWebController(const std::string& remote_id) {
    return remote_id.find("web") != std::string::npos;
  }

  void Connected(const std::string& remote_id, bool automatic_privacy) {
    const auto [entry, inserted] = controllers_.try_emplace(remote_id, false);
    if (inserted && controllers_.size() == 1 && automatic_privacy &&
        !IsWebController(remote_id)) {
      automatic_controller_ = remote_id;
      reported_desktop_wait_ = false;
    }
    if (controllers_.size() > 1) automatic_controller_.clear();
    const auto early = early_support_.find(remote_id);
    if (early == early_support_.end()) return;
    const bool supported = early->second;
    early_support_.erase(early);
    SetSupported(remote_id, supported);
  }

  // Only transport-authenticated metadata from a connecting session is cached
  // by the caller. It grants no control until Connected admits that session.
  void RememberSupport(const std::string& remote_id, bool supported) {
    early_support_[remote_id] = supported;
  }

  void Disconnected(const std::string& remote_id) {
    controllers_.erase(remote_id);
    early_support_.erase(remote_id);
    if (automatic_controller_ == remote_id) automatic_controller_.clear();
    const auto mirrored = mirrored_transports_.find(remote_id);
    if (mirrored != mirrored_transports_.end()) {
      mirrored->second.active_epoch = 0;
      mirrored->second.automatic_attachment = 0;
    }
  }

  // 能力消息只更新资格；后续消息不能重新授予已经取消的机会。
  void SetSupported(const std::string& remote_id, bool supported) {
    const auto entry = controllers_.find(remote_id);
    if (entry == controllers_.end()) return;
    entry->second = supported && !IsWebController(remote_id);
    if (!entry->second) CancelAutomatic(remote_id);
  }

  const std::string& WaitingForAutomatic() const { return automatic_controller_; }

  // 硬门槛失败即取消；能力、身份晚到或桌面暂不可用时保留机会。
  template <typename DesktopAvailable>
  AutomaticAction TakeAutomatic(const std::string& remote_id, bool allowed,
                                bool identity_ready, DesktopAvailable desktop_available) {
    if (automatic_controller_.empty() || automatic_controller_ != remote_id)
      return AutomaticAction::none;
    if (!allowed || !IsOnlyController(remote_id)) {
      automatic_controller_.clear();
      return AutomaticAction::none;
    }
    if (!identity_ready || !Supports(remote_id)) return AutomaticAction::none;
    if (!desktop_available()) {
      if (reported_desktop_wait_) return AutomaticAction::none;
      reported_desktop_wait_ = true;
      return AutomaticAction::report_desktop_wait;
    }
    automatic_controller_.clear();
    return AutomaticAction::enable;
  }

  void OnPrivacyCommand(const std::string& remote_id, PrivacyCommandFlag flag) {
    if (flag != PrivacyCommandFlag::query) CancelAutomatic(remote_id);
  }

  bool CanAutomaticallyEnable(const std::string& remote_id, bool authorized,
                              bool desktop_available, bool local_unlock) const {
    return authorized && desktop_available && local_unlock &&
           IsOnlyController(remote_id) && Supports(remote_id);
  }

  // 镜像可被旧快照移除并重建，只有更高的实际传输代次可再次获得机会。
  bool ObserveMirroredTransport(const std::string& id, uint64_t epoch,
                                uint64_t automatic_attachment, uint64_t current_attachment) {
    auto& transport = mirrored_transports_[id];
    if (epoch <= transport.highest_epoch) {
      if (!transport.active_epoch) transport.active_epoch = epoch;
      return false;
    }
    const bool allowed = LocalHostAttachment::Matches(automatic_attachment, current_attachment);
    transport = {epoch, epoch, allowed ? automatic_attachment : 0};
    return allowed;
  }

  bool MirroredAutomaticAllowed(const std::string& id, uint64_t current_attachment) const {
    const auto it = mirrored_transports_.find(id);
    return it == mirrored_transports_.end() || !it->second.active_epoch ||
           LocalHostAttachment::Matches(it->second.automatic_attachment, current_attachment);
  }

  uint64_t TransportEpoch(const std::string& id, uint64_t native_epoch) const {
    const auto it = mirrored_transports_.find(id);
    return it == mirrored_transports_.end() || !it->second.active_epoch
        ? native_epoch : it->second.active_epoch;
  }

  static bool RememberedOrDefault(const std::optional<bool>& remembered, bool default_enabled) {
    return remembered.value_or(default_enabled);
  }

  bool Supports(const std::string& remote_id) const {
    const auto entry = controllers_.find(remote_id);
    return entry != controllers_.end() && entry->second;
  }

  bool IsOnlyController(const std::string& remote_id) const {
    return controllers_.size() == 1 && controllers_.find(remote_id) != controllers_.end();
  }

  bool CanEnable() const {
    return !controllers_.empty() &&
           std::all_of(controllers_.begin(), controllers_.end(),
                       [](const auto& entry) { return entry.second; });
  }

 private:
  void CancelAutomatic(const std::string& remote_id) {
    if (automatic_controller_ == remote_id) automatic_controller_.clear();
  }

  std::unordered_map<std::string, bool> controllers_;
  std::unordered_map<std::string, bool> early_support_;
  struct MirroredTransport {
    uint64_t highest_epoch = 0;
    uint64_t active_epoch = 0;
    uint64_t automatic_attachment = 0;
  };
  std::unordered_map<std::string, MirroredTransport> mirrored_transports_;
  std::string automatic_controller_;
  bool reported_desktop_wait_ = false;
};

}  // namespace crossdesk

#endif
