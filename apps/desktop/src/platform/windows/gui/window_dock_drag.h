#ifndef CROSSDESK_WINDOWS_WINDOW_DOCK_DRAG_H_
#define CROSSDESK_WINDOWS_WINDOW_DOCK_DRAG_H_

#include <windows.h>

#include <functional>

namespace crossdesk {

class WindowsWindowDockDrag {
 public:
  using Move = std::function<void(POINT, bool)>;
  ~WindowsWindowDockDrag() { Detach(); }
  void Attach(HWND window, Move on_move);
  void Detach();

 private:
  static LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wparam,
                                     LPARAM lparam, UINT_PTR id, DWORD_PTR data);
  HWND window_ = nullptr;
  Move on_move_;
  bool moving_ = false;
};

}  // namespace crossdesk

#endif
