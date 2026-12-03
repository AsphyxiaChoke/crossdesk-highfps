#ifndef CROSSDESK_WINDOWS_GAME_MOUSE_CAPTURE_H
#define CROSSDESK_WINDOWS_GAME_MOUSE_CAPTURE_H

#include <windows.h>

#include <functional>
#include <optional>

#include "game_mouse_policy.h"

namespace crossdesk {

inline constexpr UINT kGameMouseHotkeyMessage = WM_APP + 73;
inline constexpr wchar_t kGameMouseHotkeyProperty[] = L"CrossDesk.GameMouseHotkey";

// 仅在 Slint 界面线程使用；原始输入按窗口注册，释放时交还给原接收方。
class WindowsGameMouseCapture {
 public:
  WindowsGameMouseCapture() = default;
  ~WindowsGameMouseCapture();
  WindowsGameMouseCapture(const WindowsGameMouseCapture&) = delete;
  WindowsGameMouseCapture& operator=(const WindowsGameMouseCapture&) = delete;

  void SetCallbacks(std::function<void()> toggle, std::function<void()> released);
  bool Attach(HWND window);
  bool SetHotkeyEnabled(bool enabled);
  bool SetMode(GameMouseCaptureMode mode, const RECT& video_client_rect);
  void Release();
  GameMouseCaptureMode mode() const { return mode_; }
  bool IsRelativeLocked() const { return mode_ == GameMouseCaptureMode::RelativeLock; }
  std::optional<POINT> ClientCursor() const;
  void WarpToClientPoint(POINT target) const;
  POINT TakeMotion(int sensitivity_percent);

 private:
  static LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wparam,
                                     LPARAM lparam, UINT_PTR subclass,
                                     DWORD_PTR reference);
  void Detach();
  void RestoreRawMouse();
  void ReadMotion(HRAWINPUT input);

  HWND window_ = nullptr;
  GameMouseCaptureMode mode_ = GameMouseCaptureMode::Free;
  bool sizing_ = false;
  bool hotkey_enabled_ = false;
  bool window_hotkey_down_ = false;
  RECT clip_{};
  std::optional<RAWINPUTDEVICE> previous_mouse_;
  double dx_ = 0.0;
  double dy_ = 0.0;
  double remainder_x_ = 0.0;
  double remainder_y_ = 0.0;
  std::function<void()> toggle_;
  std::function<void()> released_;
};

}  // namespace crossdesk

#endif
