#include "crossdesk_ui.h"
#include "ui/model_update.h"

#ifdef CROSSDESK_TEST_VIDEO_PRESENTER
#include <filesystem>
#include "platform/common/gui/opengl_video_renderer.h"
#include "rd_log.h"
#include "rendering/slint_video_presenter.h"
#endif

#include <slint-platform.h>

#include <chrono>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace {
// Match the retained software buffer used by the Harmony desktop adapter.
// A full window snapshot would conceal missing damage/redraw notifications.
class TestWindow : public slint::platform::WindowAdapter {
 public:
  slint::platform::SoftwareRenderer software{
      slint::platform::SoftwareRenderer::RepaintBufferType::ReusedBuffer};
  std::vector<slint::Rgb8Pixel> pixels = std::vector<slint::Rgb8Pixel>(1280 * 720);
  bool dirty = true;
  slint::PhysicalSize size() override { return slint::PhysicalSize({1280, 720}); }
  slint::platform::AbstractRenderer& renderer() override { return software; }
  void request_redraw() override { dirty = true; }
  void Render() {
    if (!dirty && !window().has_active_animations()) return;
    dirty = false;
    software.render(pixels, 1280);
  }
};

class TestPlatform : public slint::platform::Platform {
 public:
  TestWindow* adapter = nullptr;
  std::unique_ptr<slint::platform::WindowAdapter> create_window_adapter() override {
    auto result = std::make_unique<TestWindow>();
    adapter = result.get();
    return result;
  }
};
}  // namespace

int main() {
  auto platform = std::make_unique<TestPlatform>();
  auto* backend = platform.get();
  slint::platform::set_platform(std::move(platform));
  auto stream = crossdesk::ui::StreamWindow::create();
  auto& adapter = *backend->adapter;
#ifdef CROSSDESK_TEST_VIDEO_PRESENTER
  {
    crossdesk::InitLogger(std::filesystem::temp_directory_path().string(), "crossdesk-presenter-test");
    auto detached = crossdesk::ui::StreamWindow::create();
    crossdesk::SlintVideoPresenter first(
        std::make_shared<crossdesk::OpenGlVideoRenderer>(), "first");
    crossdesk::SlintVideoPresenter second(
        std::make_shared<crossdesk::OpenGlVideoRenderer>(), "second");
    int wakeups = 0;
    bool dirty_at_wakeup = false;
    first.PrepareWindow(stream, [&] {
      ++wakeups;
      dirty_at_wakeup = first.NeedsRedraw();
    });
    second.PrepareWindow(detached, [] {});
    if (first.NeedsRedraw() || second.NeedsRedraw()) return 1;

    // 离屏模拟渲染完成通知，无需显卡；两个窗口应独立唤醒。
    first.AcknowledgeRenderingForTest();
    if (!dirty_at_wakeup || !first.NeedsRedraw() || second.NeedsRedraw()) {
      std::cerr << "first render did not wake its presenter independently\n";
      return 1;
    }
    crossdesk::SlintVideoPresenter::Frame frame;
    frame.nv12 = std::make_shared<std::vector<unsigned char>>(6, 128);
    frame.width = 2;
    frame.height = 2;
    frame.sequence = 1;
    first.Present(frame);
    if (first.NeedsRedraw() || !stream->get_has_frame()) {
      std::cerr << "present did not consume the wakeup and publish the frame\n";
      return 1;
    }
    first.ResetFrame();
    first.AcknowledgeRenderingForTest();
    frame.sequence = 2;
    if (!first.NeedsRedraw() || second.NeedsRedraw() || wakeups != 2 ||
        first.Present(frame).new_frames != 1 || !stream->get_has_frame() ||
        first.NeedsRedraw()) {
      std::cerr << "second render did not publish a static frame after reset\n";
      return 1;
    }
    first.AcknowledgeRenderingForTest();
    first.Detach();
    second.Detach();
    if (first.NeedsRedraw()) return 1;
    stream->set_has_frame(false);
    stream->set_frame(slint::Image{});
  }
#endif
  stream->window().dispatch_resize_event(slint::LogicalSize({1280, 720}));
  stream->show();
  stream->set_secure_attention_supported(false);
  stream->set_privacy_visible(true);
  auto rows = std::make_shared<slint::VectorModel<crossdesk::ui::NetworkStatsRow>>();
  stream->set_stats_rows(rows);
  std::vector<crossdesk::ui::NetworkStatsRow> stats(4);
  unsigned samples = 0;
  bool stats_visible = false;
  stream->on_toggle_stats([&] { stats_visible = !stats_visible; });
  // Synchronize inside a Slint timer, exactly as GuiApplication does. Updating
  // before update_timers_and_animations would use the previous animation tick.
  slint::Timer sync;
  sync.start(slint::TimerMode::Repeated, std::chrono::milliseconds(16), [&] {
    stream->set_stats_visible(stats_visible);
    // Keep values changing while the panel animates, as during a live session.
    stats[0].inbound = slint::SharedString(std::to_string(++samples) + " kbps");
    crossdesk::ui::UpdateModelRows(*rows, stats);
  });
  const auto tick = [&] {
    slint::platform::update_timers_and_animations();
    adapter.Render();
  };
  const auto settle = [&](int frames = 12) {
    for (int i = 0; i < frames; ++i) {
      std::this_thread::sleep_for(std::chrono::milliseconds(16));
      tick();
    }
  };
  settle();
  const float top = stream->get_video_area_top();
  const auto is_dark_surface = [](slint::Rgb8Pixel p) {
    return p.r >= 12 && p.r <= 80 && p.g >= 14 && p.g <= 90 && p.b >= 20 && p.b <= 110;
  };
  const auto click_at = [&](float x, float y) {
    const slint::LogicalPosition point({x, y});
    stream->window().dispatch_pointer_move_event(point);
    stream->window().dispatch_pointer_press_event(point, slint::PointerEventButton::Left);
    stream->window().dispatch_pointer_release_event(point, slint::PointerEventButton::Left);
    settle();
  };
  const auto pill_center = [&] {
    return slint::LogicalPosition({
        stream->get_control_pill_x() + stream->get_control_pill_width() / 2,
        stream->get_video_area_top() + stream->get_control_pill_y() + stream->get_control_pill_height() / 2});
  };
  const auto click_pill = [&] {
    const auto p = pill_center();
    click_at(p.x, p.y);
  };
  const auto toolbar_click = [&](float offset) {
    click_at(stream->get_toolbar_x() + offset,
             stream->get_video_area_top() + stream->get_toolbar_y() + stream->get_toolbar_height() / 2);
  };
  float saved_x = -1;
  int saves = 0;
  stream->on_save_toolbar([&](bool, int x) { saved_x = float(x); ++saves; });
  if (pill_center().x != 640 || stream->get_control_pill_y() < 0) {
    std::cerr << "The collapsed handle must start at the top center of the video\n";
    return 1;
  }

  for (bool dragged : {false, true}) {
    if (dragged) {
      auto& window = stream->window();
      const auto from = pill_center();
      const slint::LogicalPosition to({from.x + 400, from.y + 15});
      window.dispatch_pointer_move_event(from);
      window.dispatch_pointer_press_event(from, slint::PointerEventButton::Left);
      window.dispatch_pointer_move_event(to);
      settle(2);
      if (saves != 0 || !stream->get_game_mouse_local_blocked()) {
        std::cerr << "Dragging may only save on drop and must block game capture\n";
        return 1;
      }
      window.dispatch_pointer_release_event(to, slint::PointerEventButton::Left);
      settle(2);
      if (saves != 1 || saved_x <= 500 || pill_center().x < 1000 || pill_center().y != from.y) {
        std::cerr << "Drag must remember the horizontal position without moving down the video\n";
        return 1;
      }
    }
    click_pill();
    const int x = int(stream->get_toolbar_x() + 8);
    const int y = int(top + stream->get_toolbar_y() + 3);
    if (!stream->get_video_menu_open() || !is_dark_surface(adapter.pixels[y * 1280 + x])) {
      std::cerr << "The toolbar did not repaint after opening; dragged=" << dragged << '\n';
      return 1;
    }
    for (bool expanded : {true, false, true, false}) {
      toolbar_click(452);
      const int stats_x = int(stream->get_stats_card_x());
      const int stats_y = int(stream->get_stats_card_y());
      if (stats_visible != expanded) {
        std::cerr << "The toolbar statistics button did not toggle the panel\n";
        return 1;
      }
      for (int probe : {stats_y + 25, stats_y + 180}) {
        const auto pixel = adapter.pixels[(int(top) + probe) * 1280 + stats_x + 4];
        const bool painted = is_dark_surface(pixel);
        const bool cleared = pixel.r == 0 && pixel.g == 0 && pixel.b == 0;
        if ((expanded ? !painted : !cleared) ||
            stream->invoke_is_local_control_area(stats_x + 4, probe) != expanded) {
          std::cerr << "Statistics rendering and local hit testing must change together\n";
          return 1;
        }
      }
    }
    click_pill();
    const auto cleared = adapter.pixels[y * 1280 + x];
    if (cleared.r != 0 || cleared.g != 0 || cleared.b != 0) {
      std::cerr << "Collapsing the toolbar must clear its retained pixels\n";
      return 1;
    }
  }
  stream->set_toolbar_position(500);
  const auto display_names = std::make_shared<slint::VectorModel<slint::SharedString>>(
      std::vector<slint::SharedString>{"Display 1", "Display 2"});
  const auto tabs = std::make_shared<slint::VectorModel<crossdesk::ui::MonitorTabEntry>>(
      std::vector<crossdesk::ui::MonitorTabEntry>{
          {0, "Display 1", "Main · 1920×1080", true, true, false, true},
          {1, "Display 2", "1280×720", false, false, false, true}});
  stream->set_displays(display_names);
  stream->set_monitor_tabs(tabs);
  settle(3);
  if (stream->get_video_area_top() != top + 34) {
    std::cerr << "Multiple monitor tabs must move the video down by 34 pixels\n";
    return 1;
  }

  int selected = -1, detached = -1, torn = -1, tear_preview = 0, docked = 0;
  int focused = -1;
  stream->on_switch_display([&](int id) { selected = id; });
  stream->on_focus_display([&](int id) { focused = id; });
  stream->on_detach_display([&](int id) { detached = id; });
  stream->on_tab_tear_drag([&](int id, int phase, float, float) {
    if (phase == 1) ++tear_preview;
    if (phase == 0) torn = id;
  });
  stream->on_dock_back_display([&] { ++docked; });
  auto& window = stream->window();
  const auto click = [&](float x, float y, auto button) {
    const slint::LogicalPosition point({x, y});
    window.dispatch_pointer_move_event(point);
    window.dispatch_pointer_press_event(point, button);
    window.dispatch_pointer_release_event(point, button);
    settle(2);
  };
  const auto left = slint::PointerEventButton::Left;
  const auto right = slint::PointerEventButton::Right;
  click(252, top + 15, left);
  if (selected != 1) {
    std::cerr << "Clicking a monitor tab did not select display 2\n";
    return 1;
  }
  click(409, top + 15, left);
  if (detached != 1) {
    std::cerr << "The hover detach button did not select display 2\n";
    return 1;
  }
  detached = -1;
  click(252, top + 15, right);
  click(300, top + 50, left);
  if (detached != 1) {
    std::cerr << "The right click menu did not detach display 2\n";
    return 1;
  }
  const slint::LogicalPosition start({252, top + 15}), finish({260, top + 72});
  window.dispatch_pointer_move_event(start);
  window.dispatch_pointer_press_event(start, left);
  window.dispatch_pointer_move_event(finish);
  settle(2);
  if (!stream->get_game_mouse_local_blocked() || tear_preview != 1) {
    std::cerr << "Drag preview did not block remote input\n";
    return 1;
  }
  window.dispatch_pointer_release_event(finish, left);
  if (torn != 1) {
    std::cerr << "Dragging a monitor tab did not tear out display 2\n";
    return 1;
  }
  tabs->set_row_data(1, {1, "Display 2", "1280×720", false, false, true, false});
  settle(2);
  selected = -1;
  click(252, top + 15, left);
  if (focused != 1 || selected != -1) {
    std::cerr << "An already detached tab must focus its own window\n";
    return 1;
  }

  stream->set_is_detached_window(true);
  settle(2);
  if (stream->get_video_area_top() != top + 30) {
    std::cerr << "Detached window did not show its 30-pixel bar\n";
    return 1;
  }
  click(1180, top + 14, left);
  stream->set_fullscreen_enabled(true);
  settle(2);
  if (docked != 1 || stream->get_video_area_top() != top) {
    std::cerr << "Dock button or fullscreen layout did not work\n";
    return 1;
  }
  using Group = crossdesk::ui::StreamControlGroup;
  stream->set_fullscreen_enabled(false);
  stream->set_is_detached_window(false);
  stream->set_remote_resolution_visible(true);
  stream->set_remote_resolution_enabled(true);
  stream->set_game_mouse_available(true);
  stream->set_remote_resolutions(std::make_shared<slint::VectorModel<slint::SharedString>>(
      std::vector<slint::SharedString>{"1920×1080", "1600×900", "1280×720", "800×600"}));
  window.dispatch_resize_event(slint::LogicalSize({640, 360}));
  const auto check_layout = [&](float expected_top) {
    const float video_top = stream->get_video_area_top();
    const float pill_y = stream->get_control_pill_y();
    const float toolbar_y = stream->get_toolbar_y();
    return video_top == expected_top && pill_y >= 0 &&
        toolbar_y >= pill_y + stream->get_control_pill_height() &&
        stream->get_toolbar_x() >= 0 &&
        stream->get_toolbar_x() + stream->get_toolbar_width() <= 640 &&
        stream->get_control_panel_y_pos() >= toolbar_y + stream->get_toolbar_height() &&
        stream->get_control_panel_y_pos() + stream->get_control_panel_height() <=
            stream->get_video_area_height();
  };
  settle(3);
  click_pill();
  toolbar_click(68);
  if (stream->get_control_group() != Group::Video || !check_layout(top + 34)) {
    std::cerr << "The toolbar and video group must fit under the 34px tabs at 640px\n";
    return 1;
  }
  stream->set_is_detached_window(true);
  settle(3);
  if (!check_layout(top + 30)) {
    std::cerr << "The detached toolbar must stay below its 30px docking strip\n";
    return 1;
  }
  stream->set_fullscreen_enabled(true);
  settle(3);
  if (!check_layout(top)) {
    std::cerr << "The toolbar must stay at the top of the video in fullscreen\n";
    return 1;
  }
  std::cout << "Stream stats and monitor tab rendering passed.\n";
}
