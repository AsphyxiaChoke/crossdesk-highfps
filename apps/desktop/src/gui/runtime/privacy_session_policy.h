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

namespace crossdesk {

// Guarded by GuiRuntime's connection_status_mutex_. Privacy covers the local
// displays, so every connected controller must explicitly support its controls.
class PrivacySessionPolicy {
 public:
  // Web controllers render through the browser and expose no privacy UI.
  static bool IsWebController(const std::string& remote_id) {
    return remote_id.find("web") != std::string::npos;
  }

  bool Connected(const std::string& remote_id, bool automatic_privacy,
                 bool identity_ready = true) {
    const auto [entry, inserted] = controllers_.try_emplace(remote_id, false);
    if (inserted && controllers_.size() == 1 && automatic_privacy &&
        !IsWebController(remote_id)) {
      automatic_controller_ = remote_id;
    }
    if (controllers_.size() > 1) automatic_controller_.clear();
    const auto early = early_support_.find(remote_id);
    if (early == early_support_.end()) return false;
    const bool supported = early->second;
    early_support_.erase(early);
    return SetSupported(remote_id, supported, identity_ready);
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

  // Consume automatic activation once, on the first controller's host info.
  // Repeated metadata or a later join must not undo an explicit privacy exit.
  bool SetSupported(const std::string& remote_id, bool supported,
                    bool identity_ready = true) {
    const auto entry = controllers_.find(remote_id);
    if (entry == controllers_.end()) return false;
    entry->second = supported && !IsWebController(remote_id);
    if (!entry->second) CancelAutomatic(remote_id);
    return TakeAutomatic(remote_id, identity_ready);
  }

  const std::string& WaitingForAutomatic() const { return automatic_controller_; }

  bool TakeAutomatic(const std::string& remote_id, bool identity_ready) {
    if (automatic_controller_ != remote_id || !identity_ready ||
        !IsOnlyController(remote_id) || !Supports(remote_id)) return false;
    automatic_controller_.clear();
    return true;
  }

  void CancelAutomatic(const std::string& remote_id) {
    if (automatic_controller_ == remote_id) automatic_controller_.clear();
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
  std::unordered_map<std::string, bool> controllers_;
  std::unordered_map<std::string, bool> early_support_;
  struct MirroredTransport {
    uint64_t highest_epoch = 0;
    uint64_t active_epoch = 0;
    uint64_t automatic_attachment = 0;
  };
  std::unordered_map<std::string, MirroredTransport> mirrored_transports_;
  std::string automatic_controller_;
};

}  // namespace crossdesk

#endif
