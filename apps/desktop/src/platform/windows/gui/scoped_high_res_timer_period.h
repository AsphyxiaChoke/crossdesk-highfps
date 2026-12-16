#pragma once

#include <windows.h>
#include <mmsystem.h>

namespace crossdesk {

class ScopedHighResTimerPeriod {
 public:
  using SetPeriod = MMRESULT(WINAPI*)(UINT);

  explicit ScopedHighResTimerPeriod(SetPeriod begin = timeBeginPeriod,
                                    SetPeriod end = timeEndPeriod) noexcept
      : end_(end), active_(begin(1) == TIMERR_NOERROR) {}

  ~ScopedHighResTimerPeriod() {
    if (active_) end_(1);
  }

  ScopedHighResTimerPeriod(const ScopedHighResTimerPeriod&) = delete;
  ScopedHighResTimerPeriod& operator=(const ScopedHighResTimerPeriod&) = delete;

  bool active() const { return active_; }

 private:
  SetPeriod end_;
  bool active_;
};

}  // namespace crossdesk
