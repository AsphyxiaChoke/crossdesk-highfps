#include "platform/windows/gui/game_mouse_policy.h"
#include "platform/windows/input/windows_cursor_visibility.h"

#include <cstdio>
#include <cstring>

namespace {
bool Check(bool ok, const char* message) {
  if (!ok) std::fprintf(stderr, "%s\n", message);
  return ok;
}

HCURSOR MakeCursor(uint32_t value, bool and_mask, bool monochrome, bool xor_mask = false) {
  constexpr int size = 16;
  unsigned char mask_bits[size * 4]{};
  std::memset(mask_bits, and_mask ? 0xff : 0, size * 2);
  const int height = monochrome ? size * 2 : size;
  if (xor_mask) std::memset(mask_bits + size * 2, 0xff, size * 2);
  HBITMAP mask = CreateBitmap(size, height, 1, 1, mask_bits);
  HBITMAP color = nullptr;
  if (!monochrome) {
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = size;
    info.bmiHeader.biHeight = -size;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    color = CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (bits) std::fill_n(static_cast<uint32_t*>(bits), size * size, value);
  }
  ICONINFO icon{FALSE, 2, 3, mask, color};
  const auto cursor = static_cast<HCURSOR>(CreateIconIndirect(&icon));
  if (color) DeleteObject(color);
  if (mask) DeleteObject(mask);
  return cursor;
}
}

int main() {
  using namespace crossdesk;
  using namespace std::chrono_literals;
  bool ok = true;

  const HCURSOR empty_color = MakeCursor(0, true, false);
  const HCURSOR opaque_color = MakeCursor(0xff224411U, false, false);
  const HCURSOR classic_color = MakeCursor(0x00224411U, false, false);
  const HCURSOR empty_mono = MakeCursor(0, true, true);
  const HCURSOR inverse_mono = MakeCursor(0, true, true, true);
  ok &= Check(empty_color && IsBlankWindowsCursor(empty_color), "transparent ARGB cursor");
  ok &= Check(opaque_color && !IsBlankWindowsCursor(opaque_color), "opaque ARGB cursor");
  ok &= Check(classic_color && !IsBlankWindowsCursor(classic_color), "traditional color cursor");
  ok &= Check(empty_mono && IsBlankWindowsCursor(empty_mono), "transparent monochrome cursor");
  ok &= Check(inverse_mono && !IsBlankWindowsCursor(inverse_mono), "inverting monochrome cursor");
  ok &= Check(!IsBlankWindowsCursor(LoadCursor(nullptr, IDC_ARROW)), "system arrow");
  for (auto cursor : {empty_color, opaque_color, classic_color, empty_mono, inverse_mono})
    if (cursor) DestroyCursor(cursor);

  const RECT desktop{-1920, -160, 2560, 1440};
  const auto unconfined = ClassifyHostClipCursor(desktop, desktop);
  const auto centered = ClassifyHostClipCursor({-20, 40, -17, 42}, desktop);
  const auto client = ClassifyHostClipCursor({-1820, 20, -500, 740}, desktop);
  const auto invalid = ClassifyHostClipCursor({-2000, 20, -500, 740}, desktop);
  ok &= Check(!unconfined.locked && !unconfined.confined && centered.locked &&
              !centered.confined && !client.locked && client.confined &&
              !invalid.locked && !invalid.confined, "desktop/client/center clip classification");

  using Mode = GameMouseCaptureMode;
  const GameMousePolicy::Time start{};
  GameMousePolicy policy;
  CursorState state{};
  state.render_mode = CursorRenderMode::embedded;
  ok &= Check(policy.Update(start, &state, false, false) == Mode::Free,
              "embedded visible cursor must not trigger relative capture");
  state.render_mode = CursorRenderMode::hidden;
  for (auto reason : {CursorHiddenReason::system_suppressed, CursorHiddenReason::no_pointing_device}) {
    state.hidden_reason = reason;
    ok &= Check(policy.Update(start, &state, false, false) == Mode::Free,
                "touch-suppressed or absent pointer must not trigger relative capture");
  }
  state.hidden_reason = CursorHiddenReason::system_hidden;
  ok &= Check(policy.Update(start, &state, false, false) == Mode::RelativeLock, "hidden cursor locks now");
  state.render_mode = CursorRenderMode::separate;
  ok &= Check(policy.Update(start + 10ms, &state, true, false) == Mode::RelativeLock &&
              policy.Update(start + 129ms, &state, true, false) == Mode::RelativeLock,
              "short visibility flash must not release relative capture");
  ok &= Check(policy.Update(start + 130ms, &state, true, false) == Mode::WindowConfine &&
              policy.Update(start + 1629ms, &state, false, false) == Mode::WindowConfine &&
              policy.Update(start + 1630ms, &state, false, false) == Mode::Free,
              "sustained visibility must settle through confinement then free");
  state.pointer_confined = true;
  ok &= Check(policy.Update(start + 2s, &state, false, false) == Mode::WindowConfine,
              "remote window confinement");
  state.pointer_locked = true;
  ok &= Check(policy.Update(start + 2s, &state, false, false) == Mode::RelativeLock,
              "remote center lock takes precedence");
  ok &= Check(policy.Update(start + 2s, nullptr, false, true) == Mode::WindowConfine,
              "drag protects the window boundary");

  LockedCursorPosition point;
  state.position_valid = state.position_update = true;
  state.seq = 5;
  state.x = 0.25f;
  state.y = 0.5f;
  point.Observe(state);
  point.Move(128, -64, 1024, 512);
  point.Observe(state);
  ok &= Check(point.x == 0.375f && point.y == 0.375f, "predict between position samples");
  state.seq++;
  state.position_update = false;
  point.Observe(state);
  ok &= Check(point.x == 0.375f, "shape-only updates must not reset the prediction");
  state.seq++;
  state.position_update = true;
  point.Observe(state);
  ok &= Check(point.x == 0.25f && point.y == 0.5f, "calibrate from next position sample");
  return ok ? 0 : 1;
}
