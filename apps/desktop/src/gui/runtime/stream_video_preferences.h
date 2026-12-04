#ifndef CROSSDESK_STREAM_VIDEO_PREFERENCES_H
#define CROSSDESK_STREAM_VIDEO_PREFERENCES_H

#include <algorithm>
#include <optional>
#include <remote_action.h>

#include "config_center.h"
#include "runtime/remote_session.h"

namespace crossdesk {

// 仅文件会话不覆盖普通窗口的偏好；普通窗口打开后才算加载。
inline void ApplyStreamPreferences(gui_detail::RemoteSession& session,
                                   const ConfigCenter::StreamPreferences& preferences) {
  if (session.stream_preferences_loaded_ || session.file_only_) return;
  session.clipboard_sync_enabled_ = preferences.clipboard;
  if (!session.stream_window_open_) return;
  session.stream_preferences_loaded_ = true;
  session.net_traffic_stats_button_pressed_ = preferences.stats;
  session.stream_gamepad_enabled_ = preferences.gamepad;
  session.control_mouse_ = preferences.control_mouse;
  session.enable_mouse_control_ = preferences.control_mouse;
  session.audio_capture_button_pressed_ = preferences.audio;
  session.stream_bitrate_mbps_ = preferences.bitrate_mbps;
  session.preferred_stream_display_ = preferences.display;
  std::lock_guard lock(session.video_settings_mutex_);
  session.preferred_video_settings_ = {preferences.quality, preferences.frame_rate,
      preferences.video_preference, 0, false, preferences.chroma_444};
  session.stream_video_safe_fallback_ = false;
  session.stream_video_settings_need_sync_ = true;
}

// 调用者持有 video_settings_mutex_。旧端继续使用原有的视频通路。
inline std::optional<PreviewSubscription> StreamPreviewDemand(
    const gui_detail::RemoteSession& session, bool has_view, bool visible,
    bool pause_when_minimized) {
  if (session.closing_ || !session.preview_subscription_supported_ ||
      session.connection_status_ != MiniRtcConnectionStatus::MiniRtcConnectionConnected)
    return std::nullopt;
  const auto& video = session.applied_video_settings_;
  auto demand = PreviewSubscription::Interactive(
      video.quality, video.frame_rate, video.preference, session.audio_allowed_.load());
  if (!session.high_frame_rate_supported_) demand.frame_rate = std::min(demand.frame_rate, 60);
  if (session.preview_bandwidth_supported_)
    demand.max_bitrate_bps = session.stream_bitrate_mbps_ * 1'000'000;
  if (session.preview_resolution_supported_) demand.version = 2;
  if (!has_view || !session.stream_window_open_ || (!visible && pause_when_minimized))
    demand.fps = 0;
  return demand;
}

// 协商只修改本次发给对端的副本，保留用户原始选择。
inline VideoSettings StreamVideoForHost(VideoSettings preferred, bool high_rate, bool chroma_444) {
  if (!high_rate) preferred.frame_rate = std::min(60, preferred.frame_rate);
  preferred.chroma_444 = preferred.chroma_444 && chroma_444;
  return preferred;
}

}  // namespace crossdesk

#endif
