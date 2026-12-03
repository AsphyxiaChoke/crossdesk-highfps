#include "game_mouse_capture.h"

#include <commctrl.h>

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include "../input/windows_input_marker.h"
#include "../windows_thread_dpi.h"

namespace crossdesk {
namespace {

constexpr UINT_PTR kSubclassId = 1;
constexpr USHORT kGenericDesktop = 1;
constexpr USHORT kMouseUsage = 2;
constexpr double kMaxBatchDelta = 4096.0;

bool RegisteredRawMouse(std::optional<RAWINPUTDEVICE>& mouse) {
  mouse.reset();
  for (int attempt = 0; attempt < 3; ++attempt) {
    UINT count = 0;
    if (GetRegisteredRawInputDevices(nullptr, &count, sizeof(RAWINPUTDEVICE))
        == static_cast<UINT>(-1)) return false;
    if (!count) return true;
    std::vector<RAWINPUTDEVICE> devices(count);
    const UINT read = GetRegisteredRawInputDevices(devices.data(), &count,
                                                   sizeof(RAWINPUTDEVICE));
    if (read == static_cast<UINT>(-1)) {
      if (GetLastError() == ERROR_INSUFFICIENT_BUFFER) continue;
      return false;
    }
    for (UINT index = 0; index < read; ++index) {
      if (devices[index].usUsagePage == kGenericDesktop &&
          devices[index].usUsage == kMouseUsage) {
        mouse = devices[index];
        break;
      }
    }
    return true;
  }
  return false;
}

bool VideoClipRect(HWND window, const RECT& video, bool relative, RECT& clip) {
  RECT client{};
  RECT bounds{};
  if (!GetClientRect(window, &client) || !IntersectRect(&bounds, &video, &client))
    return false;
  POINT top_left{bounds.left, bounds.top};
  POINT bottom_right{bounds.right, bounds.bottom};
  if (!ClientToScreen(window, &top_left) || !ClientToScreen(window, &bottom_right))
    return false;
  const RECT screen{top_left.x, top_left.y, bottom_right.x, bottom_right.y};
  if (!relative) {
    clip = screen;
    return true;
  }
  MONITORINFO monitor{};
  monitor.cbSize = sizeof(monitor);
  const HMONITOR handle = MonitorFromRect(&screen, MONITOR_DEFAULTTONULL);
  if (!handle || !GetMonitorInfoW(handle, &monitor) ||
      !IntersectRect(&bounds, &screen, &monitor.rcMonitor)) return false;

  const LONG width = (std::min)(32L, bounds.right - bounds.left);
  const LONG height = (std::min)(32L, bounds.bottom - bounds.top);
  const LONG x = bounds.left + (bounds.right - bounds.left - width) / 2;
  const LONG y = bounds.top + (bounds.bottom - bounds.top - height) / 2;
  clip = {x, y, x + width, y + height};
  return true;
}

}  // namespace

WindowsGameMouseCapture::~WindowsGameMouseCapture() {
  released_ = {};
  Detach();
}

void WindowsGameMouseCapture::SetCallbacks(std::function<void()> toggle,
                                           std::function<void()> released) {
  toggle_ = std::move(toggle);
  released_ = std::move(released);
}

bool WindowsGameMouseCapture::Attach(HWND window) {
  if (window && window == window_) return true;
  Detach();
  if (!window || !SetWindowSubclass(window, WindowProc, kSubclassId,
                                    reinterpret_cast<DWORD_PTR>(this))) return false;
  window_ = window;
  return true;
}

bool WindowsGameMouseCapture::SetHotkeyEnabled(bool enabled) {
  if (hotkey_enabled_ == enabled) return true;
  if (!window_) return false;
  if (enabled && !SetPropW(window_, kGameMouseHotkeyProperty,
                           reinterpret_cast<HANDLE>(this))) return false;
  if (!enabled) RemovePropW(window_, kGameMouseHotkeyProperty);
  hotkey_enabled_ = enabled;
  return true;
}

std::optional<POINT> WindowsGameMouseCapture::ClientCursor() const {
  ScopedWindowsPhysicalCoordinates physical_coordinates;
  POINT point{};
  if (!window_ || !GetCursorPos(&point) ||
      GetAncestor(WindowFromPoint(point), GA_ROOT) != window_ ||
      !ScreenToClient(window_, &point)) return std::nullopt;
  return point;
}

void WindowsGameMouseCapture::WarpToClientPoint(POINT target) const {
  ScopedWindowsPhysicalCoordinates physical_coordinates;
  if (window_ && GetForegroundWindow() == window_ && ClientToScreen(window_, &target) &&
      GetAncestor(WindowFromPoint(target), GA_ROOT) == window_) {
    SetCursorPos(target.x, target.y);
  }
}

bool WindowsGameMouseCapture::SetMode(GameMouseCaptureMode mode, const RECT& video_client_rect) {
  if (mode == GameMouseCaptureMode::Free) {
    Release();
    return true;
  }
  const bool was_relative = IsRelativeLocked();
  const bool relative = mode == GameMouseCaptureMode::RelativeLock;
  ScopedWindowsPhysicalCoordinates physical_coordinates;
  RECT desired{};
  if (!window_ || sizing_ || GetForegroundWindow() != window_ || IsIconic(window_) ||
      !IsWindowVisible(window_) || !VideoClipRect(window_, video_client_rect, relative, desired)) {
    Release();
    return false;
  }
  if (mode_ == mode && EqualRect(&clip_, &desired)) return true;
  if (relative && !was_relative) {
    if (!RegisteredRawMouse(previous_mouse_)) return false;
    const RAWINPUTDEVICE mouse{kGenericDesktop, kMouseUsage, 0, window_};
    if (!RegisterRawInputDevices(&mouse, 1, sizeof(mouse))) {
      previous_mouse_.reset();
      return false;
    }
  }
  // 替换裁剪区域时不解除裁剪，避免快速转视角期间指针逃出窗口。
  if (!ClipCursor(&desired)) {
    if (relative && !was_relative) RestoreRawMouse();
    Release();
    return false;
  }
  clip_ = desired;
  mode_ = mode;
  if (relative) {
    SetCursor(nullptr);
  } else if (was_relative) {
    dx_ = dy_ = remainder_x_ = remainder_y_ = 0.0;
    RestoreRawMouse();
    SetCursor(LoadCursor(nullptr, IDC_ARROW));
    if (released_) released_();
  }
  return true;
}

void WindowsGameMouseCapture::RestoreRawMouse() {
  std::optional<RAWINPUTDEVICE> current;
  if (RegisteredRawMouse(current) && current && current->hwndTarget == window_) {
    const RAWINPUTDEVICE removal{kGenericDesktop, kMouseUsage, RIDEV_REMOVE, nullptr};
    const bool restore = previous_mouse_ &&
        (!previous_mouse_->hwndTarget || IsWindow(previous_mouse_->hwndTarget));
    const RAWINPUTDEVICE& device = restore ? *previous_mouse_ : removal;
    RegisterRawInputDevices(&device, 1, sizeof(device));
  }
  previous_mouse_.reset();
}

void WindowsGameMouseCapture::Release() {
  dx_ = dy_ = remainder_x_ = remainder_y_ = 0.0;
  const auto previous = std::exchange(mode_, GameMouseCaptureMode::Free);
  if (previous == GameMouseCaptureMode::Free) return;
  ScopedWindowsPhysicalCoordinates physical_coordinates;
  RECT current{};
  // 切换窗口后，其他应用可能已接管裁剪，只释放自己设置的范围。
  if (!GetClipCursor(&current) || EqualRect(&current, &clip_)) ClipCursor(nullptr);
  if (previous == GameMouseCaptureMode::RelativeLock) {
    RestoreRawMouse();
    if (GetForegroundWindow() == window_) SetCursor(LoadCursor(nullptr, IDC_ARROW));
    if (released_) released_();
  }
}

void WindowsGameMouseCapture::Detach() {
  Release();
  if (!window_) return;
  SetHotkeyEnabled(false);
  RemoveWindowSubclass(window_, WindowProc, kSubclassId);
  window_ = nullptr;
  sizing_ = false;
  window_hotkey_down_ = false;
}

void WindowsGameMouseCapture::ReadMotion(HRAWINPUT handle) {
  RAWINPUT input{};
  UINT size = sizeof(input);
  if (GetRawInputData(handle, RID_INPUT, &input, &size, sizeof(RAWINPUTHEADER))
          != sizeof(input) || input.header.dwType != RIM_TYPEMOUSE) return;
  const auto& mouse = input.data.mouse;
  if (!input.header.hDevice || (mouse.usFlags & MOUSE_MOVE_ABSOLUTE) ||
      mouse.ulExtraInformation == static_cast<ULONG>(kInjectedMouseInputMarker)) return;
  dx_ += mouse.lLastX;
  dy_ += mouse.lLastY;
}

POINT WindowsGameMouseCapture::TakeMotion(int sensitivity_percent) {
  const double scale = static_cast<double>(sensitivity_percent) / 100.0;
  const auto take_axis = [scale](double& raw, double& remainder) {
    const double scaled = std::exchange(raw, 0.0) * scale + remainder;
    const double pixels = std::trunc(scaled);
    remainder = scaled - pixels;
    return static_cast<LONG>(std::clamp(pixels, -kMaxBatchDelta, kMaxBatchDelta));
  };
  return {take_axis(dx_, remainder_x_), take_axis(dy_, remainder_y_)};
}

LRESULT CALLBACK WindowsGameMouseCapture::WindowProc(
    HWND window, UINT message, WPARAM wparam, LPARAM lparam,
    UINT_PTR, DWORD_PTR reference) {
  auto& capture = *reinterpret_cast<WindowsGameMouseCapture*>(reference);
  if ((message == WM_ACTIVATE && LOWORD(wparam) == WA_INACTIVE) ||
      (message == WM_SIZE && wparam == SIZE_MINIMIZED) ||
      (message == WM_SHOWWINDOW && wparam == FALSE) ||
      message == WM_CANCELMODE || message == WM_CLOSE) {
    capture.Release();
  } else if (message == WM_ENTERSIZEMOVE) {
    capture.sizing_ = true;
    capture.Release();
  } else if (message == WM_EXITSIZEMOVE) {
    capture.sizing_ = false;
  } else if (message == WM_SYSCOMMAND && (wparam & 0xFFF0) == SC_KEYMENU &&
             capture.IsRelativeLocked()) {
    return 0;
  } else if (message == WM_NCDESTROY) {
    capture.Detach();
  } else if (message == WM_INPUT && capture.IsRelativeLocked() &&
             GET_RAWINPUT_CODE_WPARAM(wparam) == RIM_INPUT &&
             GetForegroundWindow() == window) {
    capture.ReadMotion(reinterpret_cast<HRAWINPUT>(lparam));
  } else if (message == WM_SETCURSOR && capture.IsRelativeLocked() && LOWORD(lparam) == HTCLIENT) {
    SetCursor(nullptr);
    return TRUE;
  } else if (message == kGameMouseHotkeyMessage) {
    if (capture.hotkey_enabled_ && GetForegroundWindow() == window && capture.toggle_)
      capture.toggle_();
    return 0;
  } else if ((message == WM_KEYDOWN || message == WM_SYSKEYDOWN) && wparam == 'M') {
    // 原生键盘钩子未启用时，仍可在当前远控窗口使用快捷键。
    if (capture.window_hotkey_down_) return 0;
    if (capture.hotkey_enabled_ && GetForegroundWindow() == window &&
        (GetKeyState(VK_CONTROL) & 0x8000) && (GetKeyState(VK_MENU) & 0x8000) &&
        (lparam & (1L << 30)) == 0) {
      capture.window_hotkey_down_ = true;
      if (capture.toggle_) capture.toggle_();
      return 0;
    }
  } else if ((message == WM_KEYUP || message == WM_SYSKEYUP) && wparam == 'M' &&
             std::exchange(capture.window_hotkey_down_, false)) {
    return 0;
  }

  // 继续交给 Winit/DefWindowProc，回收本次前台 WM_INPUT 的系统资源。
  return DefSubclassProc(window, message, wparam, lparam);
}

}  // namespace crossdesk
