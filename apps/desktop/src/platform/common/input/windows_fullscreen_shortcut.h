/*
 * @Author: DI JUNKUN
 * @Date: 2026-12-02
 * Copyright (c) 2026 by DI JUNKUN, All Rights Reserved.
 */

#ifndef _WINDOWS_FULLSCREEN_SHORTCUT_H_
#define _WINDOWS_FULLSCREEN_SHORTCUT_H_

#include <windows.h>

#include <optional>

namespace crossdesk {

// Private thread message shared by the capture worker and the UI message hook.
inline constexpr UINT kWindowsKeyboardInputReady = WM_APP + 73;

// 消息只传递本地窗口的请求，由现有消息钩子在 GUI 线程验证和处理。
inline constexpr UINT kNextStreamDisplayMessage = WM_APP + 0x2c7;
inline constexpr wchar_t kNextStreamDisplayEnabled[] = L"CrossDesk.NextStreamDisplay";

inline bool NextStreamDisplayAllowed(bool game_mouse_active, bool sensitivity_capture_active) {
  return !game_mouse_active && !sensitivity_capture_active;
}

inline bool NextStreamDisplayEnabled(HWND window) {
  return GetPropW(window, kNextStreamDisplayEnabled) != nullptr;
}

class WindowsFullscreenShortcut {
 public:
  explicit WindowsFullscreenShortcut(int trigger = 'F') : trigger_(trigger) {}
  bool InProgress() const { return owns_trigger_; }
  bool AltGrHeld() const { return altgr_; }

  void Reset(bool inherited_altgr = false) {
    left_ctrl_time_.reset();
    altgr_ = inherited_altgr;
    owns_trigger_ = false;
  }

  template <typename Held, typename Request>
  bool Handle(int key, bool down, bool repeat, DWORD time, Held held, Request request) {
    // AltGr generates an adjacent left Ctrl and extended right Alt with the
    // same timestamp. Both modifier edges keep their usual forwarding path.
    if (key == VK_RMENU && !repeat)
      altgr_ = down && left_ctrl_time_ == time;
    left_ctrl_time_.reset();
    if (key == VK_LCONTROL && down && !repeat) left_ctrl_time_ = time;

    if (key != trigger_) return false;
    if (owns_trigger_) {
      if (!down) owns_trigger_ = false;
      return true;
    }
    if (!down || repeat || altgr_) return false;
    if (!(held(VK_LCONTROL) || held(VK_RCONTROL)) ||
        !(held(VK_LMENU) || held(VK_RMENU)) ||
        held(VK_LSHIFT) || held(VK_RSHIFT) || held(VK_LWIN) || held(VK_RWIN))
      return false;
    owns_trigger_ = request();
    return owns_trigger_;
  }

 private:
  int trigger_;
  std::optional<DWORD> left_ctrl_time_;
  bool altgr_ = false;
  bool owns_trigger_ = false;
};

}  // namespace crossdesk

#endif
