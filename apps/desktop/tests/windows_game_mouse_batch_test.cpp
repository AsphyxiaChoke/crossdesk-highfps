#include "gui/features/input/game_mouse_motion_batch.h"
#include "gui/features/input/captured_keyboard_queue.h"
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

bool EscapeBeforeMouseTick() {
  for (const char* edge : {"", "down", "wheel"}) {
    crossdesk::CapturedKeyboardQueue keys;
    Capture capture;
    capture.batch.Start();
    bool timer_running = true;
    const int begins = begin_calls;
    const int ends = end_calls;
    std::optional<ScopedHighResTimerPeriod> period(std::in_place, Begin, End);
    capture.pending_x = 11;
    keys.Push({'A', true, 30, false});
    if (keys.Drain(true).escape_pressed) return false;
    keys.Push({VK_ESCAPE, true, 1, false});
    keys.Push({VK_ESCAPE, false, 1, false});
    const auto early = keys.Drain(true);
    if (!early.escape_pressed || early.events.size() != 3 ||
        early.events[0].key.key_code != 'A' ||
        early.events[1].key.key_code != VK_ESCAPE || !early.events[1].key.is_down ||
        early.events[2].key.key_code != VK_ESCAPE || early.events[2].key.is_down) return false;
    // 无需等 16 ms Tick 即可走停止路径；晚到的鼠标回调不消耗批次。
    timer_running = false;
    period.reset();
    capture.batch.Stop();
    if (*edge) capture.Edge(edge);
    else if (capture.Flush(1)) return false;
    if (timer_running || period || end_calls != ends + 1 || begin_calls != begins + 1 ||
        !capture.events.empty() || !keys.Drain().events.empty()) return false;
  }
  crossdesk::CapturedKeyboardQueue keys;
  for (int i = 0; i < 513; ++i) keys.Push({'A', true, 30, false});
  keys.Push({VK_ESCAPE, true, 1, false});
  keys.Push({VK_ESCAPE, false, 1, false});
  const auto overflow = keys.Drain(true);
  if (!overflow.escape_pressed || !overflow.resync || !overflow.events.empty()) return false;
  keys.Push({VK_ESCAPE, true, 1, false});
  keys.Clear();
  return !keys.Drain(true).escape_pressed;
}

bool EscapeDuringEdgeKeyboardSync(const char* edge, bool block_after_flush) {
  crossdesk::CapturedKeyboardQueue keys;
  Capture capture;
  capture.batch.Start();
  bool timer_running = true;
  bool captured = true;
  const int ends = end_calls;
  std::optional<ScopedHighResTimerPeriod> period(std::in_place, Begin, End);
  capture.pending_x = 11;
  if (!capture.Flush(1)) return false;
  // 初次检查后位移已发送；原生钩子在最后一次键盘同步前写入真实队列。
  keys.Push({'A', true, 30, false});
  keys.Push({VK_ESCAPE, true, 1, false});
  const bool input_blocked = block_after_flush;
  bool escape_seen = false;
  if (capture.batch.SyncKeyboardBeforeEdge([&] {
        const auto drained = keys.Drain();
        if (input_blocked) return drained.escape_pressed;
        escape_seen = drained.escape_pressed;
        for (const auto& event : drained.events) {
          capture.events.emplace_back(event.key.key_code == VK_ESCAPE ? "Esc" : "A");
        }
        return drained.escape_pressed;
      }, [&](bool escape_from_sync) {
        const bool queued = keys.Drain(true).escape_pressed;
        const bool seen = std::exchange(escape_seen, false);
        if (!queued && !seen && !escape_from_sync) return false;
        timer_running = false;
        period.reset();
        capture.batch.Stop();
        capture.events.emplace_back("release");
        captured = false;
        return true;
      })) {
    capture.events.emplace_back(edge);
  }
  const auto expected = input_blocked ? std::vector<std::string>{"move", "release"}
                                      : std::vector<std::string>{"move", "A", "Esc", "release"};
  if (capture.events != expected || captured || timer_running || period ||
      end_calls != ends + 1 || capture.Flush(1) || !keys.Drain().events.empty()) {
    std::cerr << "Late Escape did not stop " << edge << " in the same callback"
              << " (privacy blocked: " << input_blocked << ")\n";
    return false;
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
  if (!EscapeBeforeMouseTick()) return false;
  for (const char* edge : {"down", "wheel"}) {
    if (!EscapeDuringEdgeKeyboardSync(edge, false) || !EscapeDuringEdgeKeyboardSync(edge, true)) return false;
  }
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
