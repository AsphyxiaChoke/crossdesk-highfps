#ifndef CROSSDESK_DISPLAY_CAPTURE_CADENCE_H_
#define CROSSDESK_DISPLAY_CAPTURE_CADENCE_H_

#include <chrono>

namespace crossdesk {

struct PerStreamDeliveryState {
  using Clock = std::chrono::steady_clock;
  enum class Delivery { skip, frame, keyframe };

  Delivery Admit(Clock::time_point now, int fps, bool secure) {
    const bool first = !initialized || secure != previous_secure;
    if (!first && now + std::chrono::milliseconds(1) < next) return Delivery::skip;
    const auto interval = std::chrono::nanoseconds(std::chrono::seconds(1)) /
                          (fps > 0 ? fps : 1);
    next = first || next + interval <= now ? now + interval : next + interval;
    initialized = true;
    previous_secure = secure;
    return first ? Delivery::keyframe : Delivery::frame;
  }

 private:
  Clock::time_point next{};
  bool initialized = false;
  bool previous_secure = false;
};

}  // namespace crossdesk

#endif
