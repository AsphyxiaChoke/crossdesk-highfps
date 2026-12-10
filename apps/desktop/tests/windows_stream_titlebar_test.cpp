#include <windows.h>
#include <windowsx.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <functional>
#include <iostream>
#include <optional>
#include <type_traits>

#include "crossdesk_ui.h"
#include "gui/features/gallery/preview_resolution.h"
#include "gui/features/settings/control_center_frame_rates.h"
#include "gui/rendering/video_geometry.h"
#include "gui/runtime/disconnect_lock_policy.h"
#include "platform/windows/gui/stream_fullscreen.h"
#include "platform/windows/gui/stream_titlebar.h"

namespace {
using namespace std::chrono_literals;
using crossdesk::ui::DisplayWindow;
using crossdesk::ui::StreamWindow;

bool Check(bool condition, const char* message) {
  if (!condition) std::cerr << message << '\n';
  return condition;
}

bool DisconnectFailure() {
  using namespace crossdesk;
  for (bool timeout : {false, true}) {
    for (int obstacle = 0; obstacle < 3; ++obstacle) {
      DisconnectLockRequest request;
      const auto now = DisconnectLockRequest::Clock::now();
      request.Begin(42, now);
      if (!timeout) request.Complete(42, false, now + 1ms);
      const auto result = request.TakeResult(timeout ? now + 10s : now + 1ms);
      if (!Check(result == false && !request.TakeResult(), "only a successful ACK can disconnect"))
        return false;
      DisconnectLockFailurePresentation failure;
      failure.Queue();
      const bool origin_exists = obstacle != 0;
      bool modal = obstacle == 2, minimized = obstacle == 1;
      int main_page = 0, detached_page = 0, restored = 0;
      const auto present = [&](bool detached) {
        if (detached && minimized) {
          ++restored;
          minimized = false;
          return false;
        }
        ++(detached ? detached_page : main_page);
        return true;
      };
      const bool immediate = failure.TryPresent(modal, origin_exists, present);
      if (!Check(immediate == !origin_exists && restored == (obstacle == 1 ? 1 : 0),
                 "closed origin must fall back; blocked origin must retain its failure")) return false;
      if (origin_exists && !Check(failure.TryPresent(false, true, present),
                                 "show failure after origin is restored or its modal ends")) return false;
      if (!Check(main_page == (origin_exists ? 0 : 1) && detached_page == (origin_exists ? 1 : 0) &&
                     !failure.TryPresent(false, origin_exists, present),
                 "present failure in the intended window exactly once")) return false;
    }
  }
  return true;
}

template <typename Window>
class Probe {
 public:
  explicit Probe(bool& ok) : ok_(ok) {}

  void Start(std::function<void()> done) {
    auto& native = window_->window();
    native.set_size(slint::PhysicalSize({900, 560}));
    window_->set_control_center_enabled(true);
    window_->set_windows_titlebar(true);
    window_->set_microphone_visible(true);
    window_->on_toggle_microphone([this] { ++mic_; });
    window_->on_minimize_stream_window([this] {
      ++minimized_;
      window_->window().set_minimized(true);
    });
    if constexpr (std::is_same_v<Window, StreamWindow>) {
      window_->set_session_title("CrossDesk titlebar test (stream)");
      window_->set_mouse_control_enabled(true);
      window_->set_game_mode_enabled(true);
      window_->on_capture_game_mouse([this](float, float) {
        ++capture_;
        window_->invoke_start_game_mouse_capture();
      });
    } else {
      window_->set_display_title("CrossDesk titlebar test (display)");
      window_->set_session_modal_message("Respond in the main remote control window.");
      window_->set_session_modal_open_main_label("Open main remote control window");
      window_->on_show_main_stream([this] { ++show_main_; });
    }
    window_->show();
    timer_.start(slint::TimerMode::Repeated, 200ms, [this, done = std::move(done)] {
      if (!Step() || ++step_ == 10) {
        timer_.stop();
        window_->hide();
        slint::invoke_from_event_loop(done);
      }
    });
  }

 private:
  void Move(float x, float y) { window_->window().dispatch_pointer_move_event(slint::LogicalPosition({x, y})); }
  void Click(float x, float y) {
    auto& native = window_->window();
    const slint::LogicalPosition point({x, y});
    Move(x, y);
    native.dispatch_pointer_press_event(point, slint::PointerEventButton::Left);
    native.dispatch_pointer_release_event(point, slint::PointerEventButton::Left);
  }
  auto Geometry() const {
    return std::array{window_->get_video_area_top(), window_->get_video_area_width(),
                      window_->get_video_area_height()};
  }
  auto MappedPoint() const {
    const auto [top, width, height] = Geometry();
    return crossdesk::MapVideoPoint(width / 2, height / 2 - top, width, height, 1920, 1080,
                                    window_->window().scale_factor());
  }
  bool StableVideo() const {
    const auto point = MappedPoint();
    const auto fit = crossdesk::gallery::PreviewResolution::Viewport(
        window_->get_video_area_width(), window_->get_video_area_height(), window_->window().scale_factor());
    return geometry_ == Geometry() && point && mapping_ &&
           point->x == mapping_->x && point->y == mapping_->y && fit == auto_fit_;
  }
  bool Require(bool condition, const char* message) {
    if (!condition) {
      std::cerr << (std::is_same_v<Window, StreamWindow> ? "stream" : "display")
                << " step " << step_ << ": ";
      ok_ = false;
    }
    return Check(condition, message);
  }
  bool Step() {
    auto& native = window_->window();
    const HWND hwnd = native.win32_hwnd();
    if (!Require(hwnd && crossdesk::ConfigureWindowsStreamTitlebar(window_),
                 "native titlebar attachment")) return false;
    const bool caption = (GetWindowLongW(hwnd, GWL_STYLE) & WS_CAPTION) == WS_CAPTION;
    const auto hit = [&](float x, float y) {
      POINT point{static_cast<LONG>(x * native.scale_factor()), static_cast<LONG>(y * native.scale_factor())};
      ClientToScreen(hwnd, &point);
      return SendMessageW(hwnd, WM_NCHITTEST, 0, MAKELPARAM(point.x, point.y));
    };
    const float middle = window_->get_video_area_width() / 2;
    if (step_ == 0) {
      if (!Require(caption && window_->get_windows_caption_height() > 0, "decorated HWND")) return false;
      const float mic_x = window_->get_windows_right_start() + 13;
      const auto y = window_->get_windows_caption_height() / 2;
      const float drag_x = (window_->get_windows_tabs_width() + window_->get_windows_right_start()) / 2;
      if (!Require(hit(mic_x, y) == HTCLIENT && hit(drag_x, y) == HTCAPTION,
                   "native drag and action hit regions")) return false;
      if constexpr (std::is_same_v<Window, StreamWindow>) window_->set_privacy_unlock_visible(true);
      else window_->set_session_modal_visible(true);
      Click(mic_x, y);
      Click(window_->get_windows_right_end() - 20, y);
      if (!Require(mic_ == 0 && !window_->get_control_center_open() &&
                       window_->get_local_input_active(), "modal must gate both top shortcuts")) return false;
      if constexpr (std::is_same_v<Window, StreamWindow>) window_->set_privacy_unlock_visible(false);
      else {
        Click(middle, y * 2 + 57);
        if (!Require(show_main_ == 1, "detached modal routes back to the main window")) return false;
        window_->set_session_modal_visible(false);
      }
      Click(mic_x, y);
      if (!Require(mic_ == 1, "microphone resumes after the modal")) return false;
      native.set_fullscreen(true);
      window_->set_fullscreen_enabled(true);
      window_->set_fullscreen_top_padding(fullscreen_.Update(hwnd, true));
    } else if (step_ == 1) {
      if (!Require(!caption && native.is_fullscreen(), "actual Win32 fullscreen without WS_CAPTION")) return false;
      geometry_ = Geometry();
      mapping_ = MappedPoint();
      auto_fit_ = crossdesk::gallery::PreviewResolution::Viewport(
          geometry_[1], geometry_[2], native.scale_factor());
      Move(middle, 2);
    } else if (step_ == 2) {
      const float x = window_->get_windows_right_end();
      if (!Require(x > 0 && hit(x - 48, 17) == HTCLIENT,
                   "fullscreen top edge must reveal a native client hit region")) return false;
      Click(window_->get_windows_right_start() + 13, 17);
      Click(x - 48, 17);
      if (!Require(mic_ == 2 && window_->get_control_center_open() && StableVideo(),
                   "fullscreen buttons must work without moving or resizing video")) return false;
      if constexpr (std::is_same_v<Window, StreamWindow>) {
        if (!Require(window_->get_game_mode_enabled() && !window_->get_game_mouse_active(),
                     "opening the menu leaves the game option set without capturing the pointer")) return false;
      }
      window_->invoke_close_control_center();
      Move(middle, 100);
    } else if (step_ >= 3 && step_ <= 5) {
      if (!Require(StableVideo(), "video geometry and mapping remain fixed as the titlebar retracts")) return false;
    } else if (step_ == 6) {
      if (!Require(window_->get_windows_right_end() == 0, "fullscreen titlebar retracts after pointer leaves")) return false;
      Move(middle, 2);
    } else if (step_ == 7) {
      if constexpr (std::is_same_v<Window, StreamWindow>) {
        const bool was_visible = window_->get_windows_right_end() > 0;
        Click(middle, 100);
        if (!Require(was_visible && capture_ == 1 && window_->get_game_mouse_active() &&
                         window_->get_windows_right_end() == 0 && geometry_ == Geometry(),
                     "clicking video starts capture and immediately hides the revealed bar")) return false;
        Move(middle, 2);
        if (!Require(window_->get_windows_right_end() == 0, "active capture blocks edge reveal")) return false;
        window_->set_game_mouse_active(false);
        Move(middle, 100);
        Move(middle, 2);
      } else {
        Click(window_->get_windows_right_end() - 13, 17);
      }
    } else if (step_ == 8) {
      if constexpr (std::is_same_v<Window, StreamWindow>) Click(window_->get_windows_right_end() - 13, 17);
    } else if (step_ == 9) {
      if (!Require(minimized_ == 1 && IsIconic(hwnd),
                   "fullscreen minimize belongs to the current HWND")) return false;
      native.set_minimized(false);
      if (!Require(native.is_fullscreen(), "restore preserves fullscreen state")) return false;
      window_->set_fullscreen_top_padding(fullscreen_.Update(hwnd, false));
      native.set_fullscreen(false);
    }
    return true;
  }

  bool& ok_;
  slint::ComponentHandle<Window> window_ = Window::create();
  slint::Timer timer_;
  crossdesk::WindowsStreamFullscreen fullscreen_;
  std::array<float, 3> geometry_{};
  std::optional<crossdesk::VideoPoint> mapping_;
  crossdesk::gallery::PreviewResolution auto_fit_;
  int step_ = 0, mic_ = 0, show_main_ = 0, minimized_ = 0, capture_ = 0;
};
}  // namespace

int main() {
  bool ok = DisconnectFailure() &&
      Check(std::ranges::equal(crossdesk::ControlCenterFrameRates(false), std::array{30, 60}) &&
                std::ranges::equal(crossdesk::ControlCenterFrameRates(true), std::array{30, 60, 120, 144}),
            "remote capability changes the visible FPS choices");
  Probe<StreamWindow> stream(ok);
  std::optional<Probe<DisplayWindow>> detached;
  stream.Start([&] {
    detached.emplace(ok).Start([] { slint::quit_event_loop(); });
  });
  slint::run_event_loop(slint::EventLoopMode::RunUntilQuit);
  if (ok) std::cout << "Win32 stream and detached fullscreen, modal, lock failure and FPS regressions passed.\n";
  return ok ? 0 : 1;
}
