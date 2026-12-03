/*
 * @Author: DI JUNKUN
 * @Date: 2026-10-12
 * Copyright (c) 2026 by DI JUNKUN, All Rights Reserved.
 */

#ifndef _PREVIEW_SUBSCRIPTIONS_H_
#define _PREVIEW_SUBSCRIPTIONS_H_

#include <preview_subscription.h>
#include <remote_action.h>

#include <algorithm>
#include <chrono>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace crossdesk {
inline bool SameEncoderSettings(const VideoSettings& a, const VideoSettings& b) {
  return a.quality == b.quality && a.frame_rate == b.frame_rate &&
         a.preference == b.preference && a.chroma_444 == b.chroma_444;
}

// Accessed by the network callback and screen-capture callback. Legacy
// controllers have no entry and continue receiving their normal stream.
class PreviewSubscriptions {
public:
  using Clock = std::chrono::steady_clock;
  std::optional<PreviewSubscription> Get(const std::string &id) {
    std::lock_guard lock(mutex_);
    const auto found = states_.find(id);
    return found == states_.end() ? std::nullopt
                                 : std::optional(found->second.request);
  }
  bool Set(const std::string &id, const PreviewSubscription &request) {
    std::lock_guard lock(mutex_);
    const auto found = states_.find(id);
    if (found != states_.end() &&
        !request.IsNewerThan(found->second.request))
      return false;
    auto &state = states_[id];
    if (state.request.fps != request.fps) state.next.clear();
    state.request = request;
    if (request.fps > 0)
      state.last_active_encoder = VideoSettings{request.quality, request.frame_rate,
                                               request.EncoderPreference()};
    return true;
  }
  template <typename Apply>
  bool ApplyVideoSettings(const std::string& id, const VideoSettings& settings, Apply apply) {
    if (!apply(settings)) return false;
    std::lock_guard lock(mutex_);
    video_settings_[id] = settings;
    return true;
  }

  template <typename Apply>
  bool ApplyPreviewEncoder(const std::string& id, const PreviewSubscription& request,
                           Apply apply) {
    if (request.fps == 0) return true;
    VideoSettings settings{request.quality, request.frame_rate, request.EncoderPreference(),
                           0, false, false};
    const auto same_encoder = [&](const VideoSettings& last) {
      return last.quality == settings.quality && last.frame_rate == settings.frame_rate &&
          last.preference == settings.preference;
    };
    {
      std::lock_guard lock(mutex_);
      const auto previous = states_.find(id);
      // 暂停不抹去上次画面请求；恢复原画面时不覆盖独立协商的参数。
      if (previous != states_.end() && previous->second.last_active_encoder &&
          same_encoder(*previous->second.last_active_encoder)) return true;
      const auto applied = video_settings_.find(id);
      if (applied != video_settings_.end()) {
        const auto& last = applied->second;
        if (same_encoder(last)) return true;
        settings.chroma_444 = last.chroma_444;
      }
    }
    return ApplyVideoSettings(id, settings, apply);
  }

  bool WantsChroma444(const std::vector<std::string>& connected) {
    std::lock_guard lock(mutex_);
    return std::any_of(connected.begin(), connected.end(), [&](const auto& id) {
      const auto settings = video_settings_.find(id);
      return settings != video_settings_.end() && settings->second.chroma_444;
    });
  }
  // Share the highest interactive request. Legacy controllers expect 60 FPS.
  int CaptureFrameRate(const std::vector<std::string>& connected) {
    std::lock_guard lock(mutex_);
    int highest = 30;
    for (const auto& id : connected) {
      const auto preview = states_.find(id);
      if (preview != states_.end() && preview->second.request.fps < 60) continue;
      const auto settings = video_settings_.find(id);
      int rate = 60;
      if (settings != video_settings_.end()) rate = settings->second.frame_rate;
      else if (preview != states_.end()) rate = preview->second.request.frame_rate;
      highest = std::max(highest, rate);
    }
    return highest;
  }
  bool WantsVideo(const std::vector<std::string>& connected) {
    std::lock_guard lock(mutex_);
    for (const auto& id : connected) {
      const auto it = states_.find(id);
      if (it == states_.end() || it->second.request.fps > 0) return true;
    }
    return false;
  }
  bool ShouldSend(const std::string &id, Clock::time_point now = Clock::now(),
                  const std::string &stream = {}) {
    std::lock_guard lock(mutex_);
    const auto found = states_.find(id);
    if (found == states_.end())
      return true;
    auto &state = found->second;
    // MiniRTC owns pause/resume. This gate only limits preview cadence, so
    // paused input reaches its cheap send gate without dividing by zero here.
    if (!state.request.fps)
      return true;
    // Interactive streams use the encoder's own cadence. A second
    // time gate here can drop valid frames because capture timing varies.
    if (state.request.fps == 60)
      return true;
    auto &next = state.next[stream];
    if (state.request.fps == 15) {
      // Keep a stable 15 FPS deadline across capture jitter. Rebasing every
      // frame can turn small timing errors into extra dropped capture frames.
      const auto interval = std::chrono::nanoseconds(1'000'000'000 / 15);
      if (now + std::chrono::milliseconds(1) < next) return false;
      next = next == Clock::time_point{} || now - next > interval
          ? now + interval : next + interval;
      return true;
    }
    if (now < next)
      return false;
    next = now + std::chrono::milliseconds(1000 / state.request.fps);
    return true;
  }
  void Remove(const std::string &id) {
    std::lock_guard lock(mutex_);
    states_.erase(id);
    video_settings_.erase(id);
  }

private:
  struct State {
    PreviewSubscription request;
    std::optional<VideoSettings> last_active_encoder;
    // One display must not consume another display's preview frame budget.
    std::unordered_map<std::string, Clock::time_point> next;
  };
  std::mutex mutex_;
  std::unordered_map<std::string, State> states_;
  std::unordered_map<std::string, VideoSettings> video_settings_;
};
} // namespace crossdesk

#endif
