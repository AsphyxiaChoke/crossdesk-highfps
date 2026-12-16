/*
 * @Author: DI JUNKUN
 * @Date: 2026-11-09
 * Copyright (c) 2026 by DI JUNKUN, All Rights Reserved.
 */

#ifndef _LOCAL_HOST_STATUS_H_
#define _LOCAL_HOST_STATUS_H_

#include <nlohmann/json.hpp>
#include <mutex>
#include <optional>
#include <string>

namespace crossdesk {

// 采集线程与宿主主线程共同维护。安全桌面帧始终可发，恢复后的普通帧
// 必须等到新的隔离采集，以及前端对本次恢复的物理屏确认。
class HostDisplayRecovery {
 public:
  void Apply(bool protect, uint64_t confirmed, bool secure_desktop = false) {
    std::lock_guard lock(mutex_);
    protect_ = protect;
    if (!protect || secure_desktop) {
      secure_ = protect;
      pending_ = 0;
    } else if (confirmed == pending_) {
      pending_ = 0;
    }
  }

  void SecureDesktop() {
    std::lock_guard lock(mutex_);
    if (!protect_) return;
    secure_ = true;
    pending_ = 0;
  }

  void UserFrame(uint64_t isolated_frame) {
    std::lock_guard lock(mutex_);
    if (!secure_) return;
    secure_ = false;
    baseline_ = isolated_frame;
    pending_ = ++next_;
  }

  uint64_t Captured(uint64_t isolated_frame) const {
    std::lock_guard lock(mutex_);
    return isolated_frame > baseline_ ? pending_ : 0;
  }

  bool Pending() const {
    std::lock_guard lock(mutex_);
    return secure_ || pending_;
  }

  // 仅支持拓扑回报的前端需要交接。空列表发出后，上一轮的稳定状态不能放行模式恢复。
  void AwaitFrontendRecovery(uint64_t sequence) {
    std::lock_guard lock(mutex_);
    if (!frontend_recovery_.has_value()) return;
    frontend_sequence_ = sequence;
    frontend_recovery_ = true;
  }

  void ReportFrontendRecovery(const nlohmann::json& message) {
    const auto pending = message.find("privacy_recovery_pending");
    const auto sequence = message.find("controller_sequence");
    if (pending == message.end() || !pending->is_boolean() ||
        (sequence != message.end() && !sequence->is_number_unsigned())) return;
    const auto applied = message.value("controller_sequence", uint64_t{0});
    std::lock_guard lock(mutex_);
    if (applied < frontend_sequence_) return;
    frontend_sequence_ = applied;
    frontend_recovery_ = pending->get<bool>();
  }

  void ResetFrontendRecovery() {
    std::lock_guard lock(mutex_);
    frontend_sequence_ = 0;
    frontend_recovery_.reset();
  }

  bool FrontendRecoveryPending() const {
    std::lock_guard lock(mutex_);
    return frontend_recovery_.value_or(false);
  }

 private:
  mutable std::mutex mutex_;
  uint64_t frontend_sequence_ = 0;
  std::optional<bool> frontend_recovery_;
  bool protect_ = false, secure_ = false;
  uint64_t baseline_ = 0, next_ = 0, pending_ = 0;
};

// Pending sections survive deferred settings and failed local persistence.
// Clear each flag only after its section has been applied successfully.
struct LocalHostStatus {
  nlohmann::json values = nlohmann::json::object();
  // Retain the last advertised paths across detach so a host crash can be diagnosed.
  std::string diagnostic_log_directory, diagnostic_component_directory;
  bool config_dirty = true;
  bool identity_dirty = true;
  uint64_t controller_sequence = 0;
  enum class PrivacyAction { initial, explicit_enable, recovery };
  struct PrivacyDecision {
    PrivacyAction action;
    uint64_t attachment, connection, revision;
  };
  uint64_t next_privacy_drain = 0, privacy_drain = 0;
  uint64_t privacy_drain_sequence = 0;
  PrivacyDecision privacy_decision{};
  std::optional<uint64_t> privacy_drained;
  bool controllers_dirty = true;
  bool trusted_dirty = true;

  void ClearPrivacyDrain() {
    privacy_drain = 0;
    privacy_drained.reset();
  }

  void AdvanceControllerSequence(uint64_t sequence) {
    controller_sequence = sequence;
    ClearPrivacyDrain();
  }

  // 同一连接的新命令或再次恢复也要重新排队，不能借用上一轮的回执。
  bool BeginPrivacyDrain(PrivacyDecision decision) {
    if (privacy_drain && privacy_drain_sequence == controller_sequence &&
        privacy_decision.action == decision.action && privacy_decision.attachment == decision.attachment &&
        privacy_decision.connection == decision.connection && privacy_decision.revision == decision.revision)
      return false;
    privacy_decision = decision;
    privacy_drain_sequence = controller_sequence;
    privacy_drain = ++next_privacy_drain;
    privacy_drained.reset();
    return true;
  }

  bool ReceivePrivacyDrain(uint64_t attachment, uint64_t request, uint64_t through) {
    if (!privacy_drain || request != privacy_drain || attachment != privacy_decision.attachment)
      return true;
    if (through != controller_sequence || through != privacy_drain_sequence) {
      ClearPrivacyDrain();
      return false;
    }
    privacy_drained = through;
    return true;
  }

  void Reset() {
    values.clear();
    AdvanceControllerSequence(0);
    config_dirty = identity_dirty = controllers_dirty = trusted_dirty = true;
  }

  void Merge(nlohmann::json update) {
    if (update.contains("diagnostic_log_directory")) {
      diagnostic_log_directory = update.value("diagnostic_log_directory", "");
      diagnostic_component_directory = update.value("diagnostic_component_log_directory", "");
    }
    const auto changed = [&](const char* field) {
      return update.contains(field) &&
          (!values.contains(field) || update.at(field) != values.at(field));
    };
    config_dirty |= changed("config");
    identity_dirty |= changed("identity") || changed("self_hosted") || changed("server_key");
    // 只有真正携带列表的较新采样才能更新镜像；省略列表的心跳不会刷新旧列表。
    if (update.contains("controllers")) {
      const auto sequence = update.value("controller_sequence", uint64_t{0});
      if (sequence > controller_sequence) {
        AdvanceControllerSequence(sequence);
        controllers_dirty = true;
      } else {
        update.erase("controllers");
      }
    }
    update.erase("controller_sequence");
    trusted_dirty |= changed("trusted");
    values.update(update);
  }
};

}  // namespace crossdesk

#endif
