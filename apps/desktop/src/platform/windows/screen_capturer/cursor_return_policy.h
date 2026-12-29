#pragma once

#include <cstdint>

namespace crossdesk {
// 未知平面沿用 500 ms；确认过隐藏后出现矛盾时只给三个新呈现或 50 ms。
struct CursorGuardReview {
  uint64_t deadline = 0;
  unsigned conflicts = 0;
  bool Wait(uint64_t now, bool software, bool known) {
    if (software) return false;
    if (!deadline) deadline = now + (known ? 50 : 500);
    if (known) {
      if (deadline > now + 50) deadline = now + 50;
      if (++conflicts >= 3) return false;
    }
    return now < deadline;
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
}  // namespace crossdesk
