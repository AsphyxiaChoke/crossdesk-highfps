#ifndef CROSSDESK_GAME_MOUSE_POLICY_H
#define CROSSDESK_GAME_MOUSE_POLICY_H

#include <remote_action.h>

#include <algorithm>
#include <chrono>
#include <optional>

namespace crossdesk {

enum class GameMouseMode { Auto = 0, ForceLocked = 1, Off = 2 };
enum class GameMouseCaptureMode { Free, WindowConfine, RelativeLock };

inline bool GameCursorHidden(const CursorState& cursor) {
  if (cursor.hidden_reason == CursorHiddenReason::no_pointing_device ||
      cursor.hidden_reason == CursorHiddenReason::system_suppressed) return false;
  return cursor.render_mode == CursorRenderMode::hidden ||
         (cursor.render_mode == CursorRenderMode::legacy && !cursor.visible);
}

struct GameMousePolicy {
  using Time = std::chrono::steady_clock::time_point;
  std::optional<Time> visible_since;
  std::optional<Time> confine_until;

  GameMouseCaptureMode Update(Time now, const CursorState* cursor,
                              bool relative, bool dragging) {
    using namespace std::chrono_literals;
    if (cursor && (cursor->pointer_locked || GameCursorHidden(*cursor))) {
      visible_since.reset();
      confine_until.reset();
      return GameMouseCaptureMode::RelativeLock;
    }
    if (relative) {
      if (!visible_since) visible_since = now;
      if (now - *visible_since < 120ms) return GameMouseCaptureMode::RelativeLock;
      confine_until = now + 1500ms;
    }
    visible_since.reset();
    if (dragging || (cursor && cursor->pointer_confined) ||
        (confine_until && now < *confine_until)) {
      return GameMouseCaptureMode::WindowConfine;
    }
    return GameMouseCaptureMode::Free;
  }
};

// 旧端回传坐标较慢：先用增量预测，新的有效坐标到达后再校准。
struct LockedCursorPosition {
  float x = 0.5f;
  float y = 0.5f;
  std::optional<uint32_t> seq;

  void Observe(const CursorState& cursor) {
    if (!cursor.position_valid || (seq && (!cursor.position_update || *seq == cursor.seq)))
      return;
    x = cursor.x;
    y = cursor.y;
    seq = cursor.seq;
  }

  void Move(long dx, long dy, int width, int height) {
    if (width <= 0 || height <= 0) return;
    x = std::clamp(x + static_cast<float>(dx) / static_cast<float>(width), 0.0f, 1.0f);
    y = std::clamp(y + static_cast<float>(dy) / static_cast<float>(height), 0.0f, 1.0f);
  }
};

}  // namespace crossdesk

#endif
