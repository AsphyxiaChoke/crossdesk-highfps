#ifndef CROSSDESK_WINDOWS_WINDOW_FILE_DROP_H_
#define CROSSDESK_WINDOWS_WINDOW_FILE_DROP_H_

#include <windows.h>

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace crossdesk {

// Slint 1.17's winit backend does not forward OS Explorer file drops to
// Slint DropArea on Windows. Bind a native OLE IDropTarget (CF_HDROP) onto the
// remote stream HWND so dragging one or multiple files directly onto the remote
// desktop immediately queues high-speed file transfers.
class WindowsFileDropTarget {
 public:
  using CanAcceptCallback = std::function<bool()>;
  using HoverCallback = std::function<void(bool active, int file_count)>;
  using DropCallback = std::function<void(std::vector<std::string> paths)>;

  WindowsFileDropTarget();
  ~WindowsFileDropTarget();
  WindowsFileDropTarget(const WindowsFileDropTarget&) = delete;
  WindowsFileDropTarget& operator=(const WindowsFileDropTarget&) = delete;

  bool Attach(HWND window, CanAcceptCallback can_accept,
              HoverCallback on_hover, DropCallback on_drop);
  void Detach();

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace crossdesk

#endif  // CROSSDESK_WINDOWS_WINDOW_FILE_DROP_H_
