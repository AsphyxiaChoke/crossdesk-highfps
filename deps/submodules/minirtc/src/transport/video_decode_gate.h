#pragma once

#include <atomic>
#include <cstdint>

namespace minirtc {

class VideoDecodeGate {
 public:
  bool Admit(bool is_keyframe, int queued_tasks, int pending_decodes,
             int max_backlog, bool allow_timeout_recovery) {
    if (is_keyframe) {
      const int recovery_limit = max_backlog + 2;
      return queued_tasks < recovery_limit &&
             (pending_decodes < recovery_limit || allow_timeout_recovery);
    }
    if (awaiting_keyframe_.load(std::memory_order_acquire) ||
        failed_decode_generation_.load(std::memory_order_acquire) ==
            generation_.load(std::memory_order_acquire)) {
      return false;
    }
    if (queued_tasks >= max_backlog || pending_decodes >= max_backlog) {
      MarkAwaitingKeyFrame();
      return false;
    }
    return true;
  }

  std::uint64_t OnFrameEnqueued(bool is_keyframe) {
    if (!is_keyframe) {
      return generation_.load(std::memory_order_acquire);
    }
    const auto generation =
        generation_.fetch_add(1, std::memory_order_acq_rel) + 1;
    awaiting_keyframe_.store(false, std::memory_order_release);
    return generation;
  }

  bool ShouldSkipBeforeDecode(std::uint64_t frame_generation) const {
    return frame_generation < generation_.load(std::memory_order_acquire) ||
           frame_generation ==
               failed_decode_generation_.load(std::memory_order_acquire);
  }

  void MarkAwaitingKeyFrame() {
    awaiting_keyframe_.store(true, std::memory_order_release);
  }

  // 已在解码的旧帧可能在新关键帧入队后才报错。只截断失败帧所在代。
  bool MarkAwaitingKeyFrame(std::uint64_t frame_generation) {
    failed_decode_generation_.store(frame_generation, std::memory_order_release);
    return frame_generation == generation_.load(std::memory_order_acquire);
  }

  // 只在接收和解码停止后重置。
  void Reset() {
    generation_.store(0, std::memory_order_relaxed);
    failed_decode_generation_.store(kNoFailedGeneration,
                                    std::memory_order_relaxed);
    awaiting_keyframe_.store(false, std::memory_order_release);
  }

 private:
  static constexpr std::uint64_t kNoFailedGeneration = UINT64_MAX;
  std::atomic<std::uint64_t> generation_{0};
  std::atomic<bool> awaiting_keyframe_{false};
  std::atomic<std::uint64_t> failed_decode_generation_{kNoFailedGeneration};
};

}  // namespace minirtc
