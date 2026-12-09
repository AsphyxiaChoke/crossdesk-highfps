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

  // IPC 重附着可以重复通知 Connected，但不会产生新的服务传输代次。
  bool ObserveMirroredTransport(const std::string& id, uint64_t epoch,
                                bool service_allows_automatic = true) {
    const auto it = mirrored_transport_epochs_.find(id);
    if (it != mirrored_transport_epochs_.end() && it->second == epoch) return false;
    mirrored_transport_epochs_[id] = epoch;
    return service_allows_automatic;
  }

  template <typename Snapshot>
  void PruneMirroredTransports(const Snapshot& controllers) {
    std::erase_if(mirrored_transport_epochs_, [&](const auto& entry) {
      return !controllers.contains(entry.first);
    });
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
  std::unordered_map<std::string, uint64_t> mirrored_transport_epochs_;
  std::string automatic_controller_;
};

}  // namespace crossdesk

#endif
