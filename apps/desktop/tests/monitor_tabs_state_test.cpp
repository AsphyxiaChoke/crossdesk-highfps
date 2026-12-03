#include "application/monitor_tabs_state.h"
#include "features/devices/display_capture_cadence.h"
#include "features/input/remote_input_dispatcher.h"
#include "platform/windows/screen_capturer/captured_cursor_state.h"
#include "platform/windows/screen_capturer/dxgi_cursor_state.h"

#include <display_stream_id.h>

#include <future>
#include <iostream>

namespace {

bool Expect(bool condition, const char* message) {
  if (!condition) std::cerr << message << '\n';
  return condition;
}

bool VerifyDispatcher() {
  using namespace crossdesk;
  std::promise<void> executing;
  std::promise<void> resume;
  auto allow = resume.get_future().share();
  std::vector<int> seen;
  RemoteInputDispatcher dispatcher(
      [&](const std::string&, const RemoteAction& action) {
        if (action.type == ControlType::display_streams) {
          executing.set_value();
          allow.wait();
        } else {
          seen.push_back(action.m.display_id);
        }
        return InputOutcome::applied;
      },
      [](const std::string&) { return InputOutcome::applied; });
  dispatcher.Connect("viewer");
  RemoteAction subscriptions{};
  subscriptions.type = ControlType::display_streams;
  subscriptions.display_streams = {0, 1};
  using Result = RemoteInputDispatcher::Result;
  if (!Expect(dispatcher.Push("viewer", subscriptions) == Result::queued,
              "subscriptions must stay in the ordered control queue"))
    return false;
  auto ready = executing.get_future();
  if (ready.wait_for(std::chrono::seconds(2)) != std::future_status::ready) {
    resume.set_value();
    return Expect(false, "input worker did not start");
  }

  RemoteAction move{};
  move.type = ControlType::mouse;
  move.m.flag = MouseFlag::move;
  move.m.display_id = 0;
  bool ok = Expect(dispatcher.Push("viewer", move) == Result::queued, "first move");
  move.m.display_id = 1;
  ok &= Expect(dispatcher.Push("viewer", move) == Result::queued,
               "cross-display motion cannot coalesce");
  ok &= Expect(dispatcher.Push("viewer", move) == Result::coalesced,
               "same-display motion should still coalesce");
  move.m.relative = true;
  ok &= Expect(dispatcher.Push("viewer", move) == Result::queued &&
                   dispatcher.Push("viewer", move) == Result::queued,
               "relative motion is never compressed");
  resume.set_value();
  dispatcher.WaitIdle();
  return Expect(seen == std::vector<int>({0, 1, 1, 1}), "wrong input delivery order") && ok;
}

}  // namespace

int main() {
  using namespace crossdesk;
  using namespace crossdesk::monitor_tabs;
  std::set<int> detached;
  int main = 0;
  bool ok = Expect(!CanDetach({0}, detached, 0), "single screen cannot detach");
  ok &= Expect(Detach({0, 1, 2}, detached, main, 2) && main == 0,
               "detaching another tab changed the main screen");
  ok &= Expect(Detach({0, 1, 2}, detached, main, 0) && main == 1,
               "the active tab must leave another screen in the main window");
  ok &= Expect(!Detach({0, 1, 2}, detached, main, 1), "last docked tab detached");
  ok &= Expect(Dock(detached, main, 0, true) && main == 0 &&
                   detached == std::set<int>({2}),
               "docking activates the returned screen");
  ReconcileOnTopologyChange({0, 1}, detached, main);
  ok &= Expect(detached.empty() && main == 0, "unplugged detached screen left a window");
  detached.insert(1);
  ReconcileOnTopologyChange({1}, detached, main);
  ok &= Expect(detached.empty() && main == 1, "topology must keep a valid main window");
  for (float scale : {1.0f, 1.5f, 2.0f}) {
    const int edge = static_cast<int>(72 * scale);
    ok &= Expect(DropZoneHitTest(-1440, 10, 800, 600, scale, -1440, 9 + edge) &&
                     !DropZoneHitTest(-1440, 10, 800, 600, scale, -1440, 10 + edge) &&
                     !DropZoneHitTest(-1440, 10, 800, 600, scale, -640, 10),
                 "wrong dock target bounds or DPI");
  }
  ok &= Expect(VisibleSubscriptions({{0, false}, {1, true}}, true, 4) ==
                   std::vector<int>({1}) &&
                   VisibleSubscriptions({{0, false}, {1, true}}, false, 4) ==
                   std::vector<int>({0, 1}),
               "minimizing the main window must not pause the detached screen");
  ok &= Expect(ResolveIncomingDisplay("Display1", 0, true) == 0 &&
                   ResolveIncomingDisplay("Display2", 0, true) == 1,
               "concurrent decoded frames must go to separate display slots");
  ok &= Expect(ResolveIncomingDisplay("Display1", 1, false) == std::nullopt &&
                   ResolveIncomingDisplay("Display2", 1, false) == 1 &&
                   ResolveIncomingDisplay("", 1, false) == 1,
               "legacy viewers should keep the old display frozen after focus changes");

  using State = PerStreamDeliveryState;
  using namespace std::chrono_literals;
  const auto now = State::Clock::time_point{} + 1s;
  State cadence[2];
  for (int i = 0; i < 120; ++i) {
    const auto when = now + i * (1s / 120.0);
    const auto sample = std::chrono::time_point_cast<State::Clock::duration>(when);
    const auto expected = i == 0 ? State::Delivery::keyframe : State::Delivery::frame;
    for (const auto& id : {"Display1", "Display2"}) {
      const auto display = ParseDisplayStreamId(id);
      ok &= Expect(display && cadence[*display].Admit(sample, 120, false) == expected,
                   "interleaved displays dropped frames or requested extra keyframes");
    }
  }
  ok &= Expect(cadence[1].Admit(now + 4s, 120, true) == State::Delivery::keyframe &&
                   cadence[0].Admit(now + 4s, 120, false) == State::Delivery::frame,
               "secure transition affected another display");
  int monitor_one{};
  int monitor_two{};
  CapturedCursorState captured_cursor;
  captured_cursor.Update(true, &monitor_one);
  captured_cursor.Update(true, &monitor_two);
  captured_cursor.Update(false, &monitor_one);
  ok &= Expect(!captured_cursor.IsEmbedded(&monitor_one) &&
                   captured_cursor.IsEmbedded(&monitor_two),
               "removing one monitor cursor erased another monitor");
  DxgiCursorState dxgi_cursor;
  dxgi_cursor.BeginOutput(&monitor_one, true);
  dxgi_cursor.BeginOutput(&monitor_two, false);
  dxgi_cursor.Update(1, false, &monitor_two);
  ok &= Expect(!dxgi_cursor.ShouldDrawCursor(true, &monitor_one) &&
                   !dxgi_cursor.ShouldDrawCursor(true, &monitor_two),
               "DXGI output updates must preserve separate cursor state");
  dxgi_cursor.EndOutput(&monitor_two);
  ok &= Expect(!dxgi_cursor.ShouldDrawCursor(true, &monitor_one) &&
                   dxgi_cursor.ShouldDrawCursor(true, &monitor_two),
               "ending one DXGI output erased another monitor");
  ok &= VerifyDispatcher();
  return ok ? 0 : 1;
}
