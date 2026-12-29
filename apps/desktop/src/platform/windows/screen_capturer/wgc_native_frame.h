#pragma once

#include <memory>
#include "minirtc_types.h"

namespace crossdesk {
// 接管转换器返回的一份引用。不能让异步消费者依赖插件内的删除器。
struct ReleaseWgcNative {
  void operator()(const MiniRtcNativeVideoFrame* frame) const noexcept {
    frame->release(frame->owner);
  }
};
using WgcNativeFrame = std::unique_ptr<const MiniRtcNativeVideoFrame, ReleaseWgcNative>;
}  // namespace crossdesk
