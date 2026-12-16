#include "gui/features/input/game_mouse_motion_batch.h"
#include "gui/features/input/captured_keyboard_queue.h"
#include "gui/features/input/game_mode_enter.h"
#include <optional>
#include "platform/windows/gui/scoped_high_res_timer_period.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

namespace {
using crossdesk::GameMouseMotionBatch;
using crossdesk::Mouse;
using crossdesk::ScopedHighResTimerPeriod;

struct Capture {
  GameMouseMotionBatch batch;
  double pending_x = 0, pending_y = 0;
  std::vector<std::pair<float, float>> output;
  std::vector<std::string> events;

  bool Flush(float gain) {
    return batch.Flush(gain, [this](double& x, double& y) {
      x = std::exchange(pending_x, 0);
      y = std::exchange(pending_y, 0);
      return true;
    }, [this](const Mouse& motion) {
      output.emplace_back(motion.dx, motion.dy);
      events.emplace_back("move");
    });
  }

  void Edge(const char* edge) {
    if (Flush(1)) events.emplace_back(edge);
  }
};

Capture RunAtDpi(int dpi, int rate = 1000) {
  Capture capture;
  capture.batch.Start();
  double sample_x = 0, sample_y = 0;
  for (int ms = 1; ms <= 1000; ++ms) {
    // 模拟原始计数随指针显示缩放独立到达，不把窗口坐标送入合批。
    const auto raw_x = ms <= 500 ? 9 : -7;
    const auto raw_y = ms <= 700 ? -9 : 12;
    const double display_scale = dpi / 96.0;
    const auto logical_x = raw_x / display_scale;
    if (std::abs(logical_x * display_scale - raw_x) > 1e-6) return {};
    sample_x += raw_x;
    sample_y += raw_y;
    if (ms * rate / 1000 != (ms - 1) * rate / 1000) {
      capture.pending_x += std::exchange(sample_x, 0);
      capture.pending_y += std::exchange(sample_y, 0);
    }
    if (ms % 4 == 0) capture.Flush(0.137f);
  }
  return capture;
}

int begin_calls = 0, end_calls = 0;
MMRESULT begin_result = TIMERR_NOERROR;
MMRESULT WINAPI Begin(UINT period) {
  if (period != 1) return TIMERR_NOCANDO;
  ++begin_calls;
  return begin_result;
}
MMRESULT WINAPI End(UINT period) {
  if (period != 1) return TIMERR_NOCANDO;
  ++end_calls;
  return TIMERR_NOERROR;
}

struct Keyboard {
  crossdesk::CapturedKeyboardQueue queue;
  crossdesk::PressedKeys pressed;
  std::mutex mutex;
  std::bitset<2> consumed;
  std::vector<int> sent;
  int requests = 0;
  bool active = true;

  void Forward(const crossdesk::KeyboardInput& key) {
    if (crossdesk::HandleGameModeEnter(key, consumed, pressed, mutex, [this] {
        if (!active) return false;
        ++requests;
        return true;
      })) return;
    crossdesk::UpdatePressedKey(pressed, {key.key_code, key.scan_code, key.extended}, key.is_down);
    sent.push_back(key.is_down ? key.key_code : -key.key_code);
  }

  void Drain() {
    const auto batch = queue.Drain();
    if (batch.resync) {
      for (const auto& key : crossdesk::ReconcileKeyboardState(pressed, batch.pressed)) Forward(key);
    }
    for (const auto& event : batch.events) Forward(event.key);
  }
};

bool EscapePassesThrough() {
  Keyboard keys;
  Capture capture;
  capture.batch.Start();
  keys.queue.Push({VK_ESCAPE, true, 1});
  keys.queue.Push({VK_ESCAPE, false, 1});
  keys.Drain();
  capture.pending_x = 9;
  return keys.sent == std::vector<int>{VK_ESCAPE, -VK_ESCAPE} && !keys.requests &&
      capture.Flush(1) && capture.output == std::vector<std::pair<float, float>>{{9.0f, 0.0f}};
}

bool ExitBeforeEdge(const std::string& edge, bool extended, bool blocked, bool overflow) {
  Keyboard keys;
  Capture capture;
  capture.batch.Start();
  const int ends = end_calls;
  std::optional<ScopedHighResTimerPeriod> period(std::in_place, Begin, End);
  capture.pending_x = 8;
  keys.queue.Push({VK_RCONTROL, true, 29, true});
  keys.queue.Push({VK_LMENU, true, 56});
  keys.Drain();
  const auto sync = [&] {
    if (overflow) for (int i = 0; i < 514; ++i) keys.queue.PushText("a");
    keys.queue.Push({VK_RETURN, true, 28, extended});
    keys.queue.Push({VK_RETURN, true, 28, extended});
    if (!blocked) keys.Drain();
  };
  const auto check = [&] {
    if (!keys.requests && !blocked) return true;
    if (keys.requests) keys.active = false;
    period.reset();
    capture.batch.Stop();
    capture.events.emplace_back("stop");
    return false;
  };
  if (edge.empty()) {
    sync();
    if (check() || capture.Flush(1) || capture.events != std::vector<std::string>{"stop"}) return false;
  } else {
    if (!capture.Flush(1)) return false;
    if (capture.batch.SyncKeyboardBeforeEdge(sync, check)) capture.events.push_back(edge);
    if (capture.events != std::vector<std::string>{"move", "stop"}) return false;
  }
  if (end_calls != ends + 1 || capture.Flush(1)) return false;
  if (blocked) return keys.active && !keys.requests;
  keys.queue.Push({VK_RETURN, true, 28, extended});
  keys.queue.Push({VK_RETURN, false, 28, extended});
  keys.queue.Push({VK_LMENU, false, 56});
  keys.queue.Push({VK_RCONTROL, false, 29, true});
  keys.Drain();
  return keys.requests == 1 && !keys.consumed.any() && keys.pressed.empty() &&
      keys.sent == std::vector<int>{VK_RCONTROL, VK_LMENU, -VK_LMENU, -VK_RCONTROL};
}

bool OtherChordsPass() {
  for (int excluded : {VK_SHIFT, VK_LWIN, VK_RWIN, VK_RETURN, VK_CONTROL, VK_MENU, 0, -1}) {
    Keyboard keys;
    if (excluded == 0) keys.active = false;
    if (excluded != VK_CONTROL) keys.queue.Push({VK_LCONTROL, true});
    if (excluded != VK_MENU) keys.queue.Push({VK_RMENU, true});
    if (excluded == VK_RETURN) keys.pressed[{VK_RETURN, false}] = {VK_RETURN};
    if (excluded == VK_SHIFT || excluded == VK_LWIN || excluded == VK_RWIN)
      keys.queue.Push({excluded, true});
    keys.queue.Push({VK_RETURN, true, 28, false, excluded == -1});
    keys.Drain();
    if (keys.requests || keys.sent.back() != VK_RETURN) return false;
  }
  return true;
}

bool Run() {
  auto capture = RunAtDpi(96);
  if (capture.output.size() != 250 || capture.output != RunAtDpi(144).output ||
      capture.output != RunAtDpi(192).output) return false;
  for (int rate : {125, 500, 1000}) {
    const auto sample = RunAtDpi(96, rate);
    if (sample.output.size() != static_cast<size_t>((std::min)(rate, 250))) return false;
    float total_x = 0, total_y = 0;
    for (auto [x, y] : sample.output) {
      total_x += x;
      total_y += y;
    }
    if (std::abs(total_x - 1000 * 0.137) >= 1 ||
        std::abs(total_y - (-2700 * 0.137)) >= 1) return false;
  }
  capture.Flush(1);
  if (capture.output.size() != 250) return false;

  Capture edges;
  edges.batch.Start();
  edges.pending_x = 4;
  edges.Edge("down");
  edges.pending_y = -4;
  edges.Edge("up");
  edges.Edge("wheel");
  if (edges.events != std::vector<std::string>{"move", "down", "move", "up", "wheel"})
    return false;
  edges.pending_x = 40000;
  edges.pending_y = -40000;
  edges.Flush(1);
  if (edges.output.back() != std::pair{crossdesk::kMaxRelativeMouseDelta,
                                       -crossdesk::kMaxRelativeMouseDelta}) return false;
  edges.pending_x = 1;
  edges.pending_y = -1;
  edges.Flush(0.5f);
  edges.pending_x = -1;
  edges.pending_y = 1;
  edges.Flush(0.5f);
  if (edges.output.size() != 3) return false;

  for (int reason = 0; reason < 4; ++reason) {
    // 四种停止事件共用 Stop；模拟旧定时回调晚到及下一会话首次取批。
    Capture old_capture;
    Capture new_capture;
    old_capture.batch.Start();
    old_capture.pending_x = 1;
    old_capture.Flush(0.75f);
    old_capture.pending_x = 99;
    old_capture.batch.Stop();
    new_capture.batch.Start();
    new_capture.pending_x = 1;
    if (old_capture.Flush(1) || !new_capture.Flush(0.75f) ||
        !old_capture.output.empty() || !new_capture.output.empty()) return false;
    old_capture.pending_x = 1;
    old_capture.batch.Start();
    old_capture.Flush(0.75f);
    if (!old_capture.output.empty()) return false;
  }

  { ScopedHighResTimerPeriod period(Begin, End); if (!period.active()) return false; }
  if (begin_calls != 1 || end_calls != 1) return false;
  try {
    ScopedHighResTimerPeriod period(Begin, End);
    throw 0;
  } catch (int) {}
  begin_result = TIMERR_NOCANDO;
  { ScopedHighResTimerPeriod period(Begin, End); if (period.active()) return false; }
  if (begin_calls != 3 || end_calls != 2) return false;
  begin_result = TIMERR_NOERROR;
  if (!EscapePassesThrough() || !OtherChordsPass()) return false;
  for (const char* edge : {"", "down", "up", "wheel"})
    for (bool extended : {false, true})
      if (!ExitBeforeEdge(edge, extended, false, false) || !ExitBeforeEdge(edge, extended, true, false) ||
          !ExitBeforeEdge(edge, extended, false, true)) return false;
  return true;
}
}  // namespace

int main() {
  if (!Run()) {
    std::cerr << "Game mouse motion batch or timer period test failed\n";
    return 1;
  }
  std::cout << "Game mouse motion batch and timer period passed\n";
}
