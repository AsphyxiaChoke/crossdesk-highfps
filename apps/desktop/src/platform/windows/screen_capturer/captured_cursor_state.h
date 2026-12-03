/*
 * @Author: DI JUNKUN
 * @Date: 2026-09-16
 * Copyright (c) 2026 by DI JUNKUN, All Rights Reserved.
 */

#ifndef _CAPTURED_CURSOR_STATE_H_
#define _CAPTURED_CURSOR_STATE_H_

#include <mutex>
#include <unordered_set>

namespace crossdesk {

// Metadata belongs to the frame callback, not to the requested capture mode.
// WGC's DLL adapter copies its frame metadata into this executable-local scope.
inline thread_local bool current_frame_has_cursor = false;

class CapturedCursorFrameScope {
 public:
  explicit CapturedCursorFrameScope(bool embedded)
      : previous_(current_frame_has_cursor) {
    current_frame_has_cursor = embedded;
  }
  ~CapturedCursorFrameScope() { current_frame_has_cursor = previous_; }
  CapturedCursorFrameScope(const CapturedCursorFrameScope&) = delete;
  CapturedCursorFrameScope& operator=(const CapturedCursorFrameScope&) = delete;

 private:
  bool previous_;
};

class CapturedCursorState {
 public:
  void Update(bool embedded, void* monitor) {
    if (!monitor) return;
    std::lock_guard lock(mutex_);
    if (embedded) embedded_monitors_.insert(monitor);
    else embedded_monitors_.erase(monitor);
  }
  void Reset() {
    std::lock_guard lock(mutex_);
    embedded_monitors_.clear();
  }
  bool IsEmbedded(void* monitor) const {
    std::lock_guard lock(mutex_);
    return embedded_monitors_.count(monitor) != 0;
  }

 private:
  mutable std::mutex mutex_;
  std::unordered_set<void*> embedded_monitors_;
};

inline CapturedCursorState& SharedCapturedCursorState() {
  static CapturedCursorState state;
  return state;
}

}  // namespace crossdesk

#endif
