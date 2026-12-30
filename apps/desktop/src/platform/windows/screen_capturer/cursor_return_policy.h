#pragma once

#include <cstdint>
#include <optional>

namespace crossdesk {
// 未知平面沿用 500 ms；确认过隐藏后出现矛盾时需持续至少 150 ms 且不少于 6 个
// 冲突呈现（低帧率或静止场景最长等待 200 ms 兜底），避免高刷瞬态抖动误切 WGC。
struct CursorGuardReview {
  static constexpr uint64_t kUnknownGraceMs = 500;
  static constexpr uint64_t kKnownMinDurationMs = 150;
  static constexpr uint64_t kKnownMaxDurationMs = 200;
  static constexpr unsigned kKnownMinConflicts = 6;

  uint64_t deadline = 0;
  uint64_t known_since = 0;
  unsigned conflicts = 0;
  bool known_active = false;

  bool Wait(uint64_t now, bool software, bool known) {
    if (software) return false;
    if (!deadline) deadline = now + (known ? kKnownMaxDurationMs : kUnknownGraceMs);
    if (known) {
      if (!known_active) {
        known_active = true;
        known_since = now;
        const uint64_t cap = now + kKnownMaxDurationMs;
        if (deadline > cap) deadline = cap;
      }
      ++conflicts;
      if (now >= deadline) return false;
      if (conflicts >= kKnownMinConflicts &&
          now >= known_since && now - known_since >= kKnownMinDurationMs) {
        return false;
      }
      return true;
    }
    return now < deadline;
  }

  std::optional<uint64_t> RemainingMs(uint64_t now) const {
    if (!deadline) return std::nullopt;
    return deadline > now ? deadline - now : 0;
  }
};

struct CursorPlaneProof {
  int64_t start = 0, last_present = 0;
  bool independent = false;
  unsigned consecutive = 0;
  void Observe(int64_t mouse, bool visible, int64_t present, bool clean) {
    if (mouse > start) independent = visible;
    if (!clean || !independent) consecutive = 0;
    if (present <= start || present <= last_present) return;
    last_present = present;
    if (clean && independent) ++consecutive;
  }
  bool Ready() const { return consecutive >= 3; }
};

struct CursorProbeSchedule {
  unsigned attempts = 0;
  uint64_t due = 0, expires = 0;
  void Cooldown(uint64_t now) {
    constexpr unsigned delays[] = {10000, 30000, 60000};
    due = attempts < 3 ? now + delays[attempts] : 0;
    expires = 0;
  }
  bool Start(uint64_t now) {
    if (!due || now < due) return false;
    ++attempts;
    due = 0;
    expires = now + 1000;
    return true;
  }
};

// 由采集线程在 probe_mutex_ 内发布的带代次一致快照，消除管理线程跨线程读取
// duplication_ / hdr_white_scale_ / software_cursor_output_ 的数据竞争。
struct CursorProbeSnapshot {
  uint64_t generation = 0;
  bool valid = false;
  bool invalidated = false;
  bool ready = false;
  int monitor_index = -1;
  void* monitor_handle = nullptr;

  void Arm() {
    ++generation;
    valid = false;
    invalidated = false;
    ready = false;
    monitor_index = -1;
    monitor_handle = nullptr;
  }

  void Invalidate(bool mark_invalidated = true) {
    ++generation;
    valid = false;
    ready = false;
    monitor_index = -1;
    monitor_handle = nullptr;
    if (mark_invalidated) invalidated = true;
  }

  bool Publish(int index, void* handle, bool software_cursor, bool hdr_active,
               bool proof_ready) {
    if (invalidated || software_cursor || hdr_active || index < 0 || !handle) {
      Invalidate(true);
      return false;
    }
    if (valid && (monitor_index != index || monitor_handle != handle)) {
      Invalidate(true);
      return false;
    }
    valid = true;
    monitor_index = index;
    monitor_handle = handle;
    ready = proof_ready;
    return true;
  }

  bool IsReadyForCommit(uint64_t expected_generation = 0) const {
    if (!valid || invalidated || !ready || monitor_index < 0 || !monitor_handle)
      return false;
    return expected_generation == 0 || generation == expected_generation;
  }
};

enum class CursorFastRetryDecision {
  Idle,
  Waiting,
  DeferredBusy,
  RetryNow,
};

// 光标排除解除后持续 2 s 的单次 DXGI 快速重试状态机。
// 影子回探仍在运行或旧 DXGI/影子实例尚未完成异步回收时推迟重试并保留
// 唯一一次重试机会，避免在同一输出上并发启动第二个 DXGI 实例。
struct CursorFastRetryPolicy {
  bool retry_used = false;
  bool safe_active = false;
  uint64_t safe_since = 0;

  void Reset() {
    retry_used = false;
    ClearSafe();
  }

  void ClearSafe() {
    safe_active = false;
    safe_since = 0;
  }

  CursorFastRetryDecision Evaluate(uint64_t now, bool eligible, bool safe,
                                   bool dxgi_busy) {
    if (!eligible || retry_used) {
      ClearSafe();
      return CursorFastRetryDecision::Idle;
    }
    if (!safe) {
      ClearSafe();
      return CursorFastRetryDecision::Idle;
    }
    if (!safe_active) {
      safe_active = true;
      safe_since = now;
      return CursorFastRetryDecision::Waiting;
    }
    if (now < safe_since || now - safe_since < 2000)
      return CursorFastRetryDecision::Waiting;
    if (dxgi_busy) return CursorFastRetryDecision::DeferredBusy;
    retry_used = true;
    ClearSafe();
    return CursorFastRetryDecision::RetryNow;
  }
};
}  // namespace crossdesk
