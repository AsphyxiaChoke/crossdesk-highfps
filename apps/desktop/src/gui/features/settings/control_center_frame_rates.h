#pragma once

#include <span>

#include <video_frame_rates.h>

namespace crossdesk {

// 旧版本被控端只支持前两项；保留完整列表的索引以复用确认和保存。
inline std::span<const int> ControlCenterFrameRates(bool high_frame_rate_supported) {
  const std::span<const int> rates{kVideoFrameRates};
  return high_frame_rate_supported ? rates : rates.first(2);
}

}  // namespace crossdesk
