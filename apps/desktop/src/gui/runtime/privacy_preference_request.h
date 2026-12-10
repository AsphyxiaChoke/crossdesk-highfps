#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include <remote_action.h>

namespace crossdesk {

// 本地急停只撤销当前实际连接拥有的设备对；桌面挂起不换归属。
struct PrivacyPreferenceOwner {
  std::string controller;
  std::string key;
  uint64_t epoch;
  uint32_t local_unlock_revision;
  bool automatic;

  bool Matches(const std::string& id, uint64_t current_epoch) const {
    return epoch != 0 && controller == id && epoch == current_epoch;
  }

  bool KeepAfterStatus(const PrivacyStatus& status, bool automatic_intent) const {
    return (automatic && automatic_intent) ||
           (status.state != PrivacyState::off && status.state != PrivacyState::failed &&
            status.state != PrivacyState::unsupported);
  }

  bool ShouldRememberUnlock(const std::string& id, uint64_t current_epoch,
                             const PrivacyStatus& status) const {
    return Matches(id, current_epoch) && !key.empty() &&
           status.local_unlock_revision != local_unlock_revision;
  }
};

// 仅跟踪一个明确操作；后台恢复和系统清理不能产生待写入值。
struct PrivacyPreferenceRequest {
  std::string controller;
  std::string key;
  uint64_t epoch;
  uint64_t expires_at;
  uint32_t revision;
  uint32_t local_unlock_revision;
  bool enabled;

  bool Matches(const std::string& id, uint64_t current_epoch) const {
    return controller == id && epoch == current_epoch;
  }

  bool Invalid(const PrivacyStatus& status, uint64_t now) const {
    return now >= expires_at || status.local_unlock_revision != local_unlock_revision ||
           status.state == PrivacyState::failed || status.state == PrivacyState::unsupported;
  }

  bool Confirmed(const PrivacyStatus& status) const {
    return static_cast<int32_t>(status.revision - revision) > 0 &&
           status.local_unlock_revision == local_unlock_revision &&
           (enabled ? status.state == PrivacyState::on && status.overlay_active
                    : status.state == PrivacyState::off && !status.overlay_active && !status.input_blocked);
  }
};

}  // namespace crossdesk
