#include "window_dock_drag.h"

#include <commctrl.h>

#include <utility>

namespace crossdesk {
namespace {
constexpr UINT_PTR kDockDragSubclass = 0x4344444b;
}

void WindowsWindowDockDrag::Attach(HWND window, Move on_move) {
  if (window == window_) return;
  Detach();
  if (window && SetWindowSubclass(window, WindowProc, kDockDragSubclass,
                                  reinterpret_cast<DWORD_PTR>(this))) {
    window_ = window;
    on_move_ = std::move(on_move);
  }
}

void WindowsWindowDockDrag::Detach() {
  if (window_) RemoveWindowSubclass(window_, WindowProc, kDockDragSubclass);
  window_ = nullptr;
  on_move_ = {};
  moving_ = false;
}

LRESULT CALLBACK WindowsWindowDockDrag::WindowProc(
    HWND window, UINT message, WPARAM wparam, LPARAM lparam, UINT_PTR id,
    DWORD_PTR data) {
  auto* self = reinterpret_cast<WindowsWindowDockDrag*>(data);
  if (message == WM_MOVING) {
    POINT cursor{};
    self->moving_ = true;
    if (GetCursorPos(&cursor) && self->on_move_) self->on_move_(cursor, false);
  } else if (message == WM_EXITSIZEMOVE && std::exchange(self->moving_, false)) {
    POINT cursor{};
    if (GetCursorPos(&cursor) && self->on_move_) self->on_move_(cursor, true);
  } else if (message == WM_NCDESTROY) {
    self->Detach();
  }
  return DefSubclassProc(window, message, wparam, lparam);
}

}  // namespace crossdesk
