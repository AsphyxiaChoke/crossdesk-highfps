#pragma once

#include "relative_mouse_motion.h"

namespace crossdesk {

class GameMouseMotionBatch {
 public:
  void Start() {
    motion_ = {};
    active_ = true;
  }

  void Stop() {
    active_ = false;
    motion_ = {};
  }

  template <typename Take, typename Send>
  bool Flush(float gain, Take take, Send send) {
    if (!active_) return false;
    double dx = 0, dy = 0;
    if (!take(dx, dy)) return false;
    if (dx || dy) {
      const auto motion = motion_.Move(float(dx * gain), float(dy * gain));
      if (motion.dx || motion.dy) send(motion);
    }
    return true;
  }

  template <typename SyncKeyboard, typename CheckCapture>
  bool SyncKeyboardBeforeEdge(SyncKeyboard sync_keyboard, CheckCapture check_capture) {
    if (!active_) return false;
    sync_keyboard();
    return check_capture() && active_;
  }

 private:
  bool active_ = false;
  RelativeMouseMotion motion_;
};

}  // namespace crossdesk
