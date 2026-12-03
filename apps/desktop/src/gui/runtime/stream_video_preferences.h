#ifndef CROSSDESK_STREAM_VIDEO_PREFERENCES_H
#define CROSSDESK_STREAM_VIDEO_PREFERENCES_H

#include <algorithm>
#include <remote_action.h>

#include "config_center.h"
#include "features/gallery/gallery_stream_settings.h"
#include "runtime/remote_session.h"

namespace crossdesk {

inline constexpr VideoSettings kWallPreviewVideoSettings{2, 60, 1, 0, false, false};

// 预览也允许主动接管剪贴板；交互窗口的偏好要等到开窗才算加载。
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

inline void ReturnToWallPreview(gui_detail::RemoteSession& session) {
  session.stream_window_open_ = false;
  session.stream_preferences_loaded_ = false;
  session.control_mouse_ = false;
  session.enable_mouse_control_ = false;
  session.audio_capture_button_pressed_ = session.wall_preview_audio_;
  session.preferred_stream_display_ = -1;
  session.selected_display_ = session.wall_preview_display_;
  session.preview_needs_sync_ = true;
  std::lock_guard lock(session.video_settings_mutex_);
  // 暂停或订阅尚未更新时，仍须明确切回墙面编码档。
  session.stream_video_safe_fallback_ = false;
  session.stream_video_settings_need_sync_ = true;
  session.video_settings_pending_ = false;
  session.video_settings_failed_ = false;
}

// 调用者持有 video_settings_mutex_。等宿主确认，发送成功本身不结束恢复。
inline bool WallPreviewEncoderRestoreDue(const gui_detail::RemoteSession& session, uint64_t tick) {
  const auto delay = session.video_settings_pending_ || session.video_settings_failed_ ? 5000u : 250u;
  return session.UsesWallPreview() && session.video_settings_supported_ &&
      session.stream_video_settings_need_sync_ && tick - session.video_settings_request_tick_ >= delay;
}

// 调用者持有 video_settings_mutex_。墙面只读取自己的策略。
inline PreviewSubscription StreamPreviewDemand(const gui_detail::RemoteSession& session,
                                               const gallery::StreamSettings& wall) {
  const bool wall_preview = session.UsesWallPreview();
  const auto& video = wall_preview ? kWallPreviewVideoSettings : session.applied_video_settings_;
  auto demand = PreviewSubscription::Interactive(
      video.quality, video.frame_rate, video.preference, session.audio_allowed_.load());
  if (wall_preview) wall.ApplyFrameRate(demand, session.preview_fps15_supported_);
  if (!session.high_frame_rate_supported_) demand.frame_rate = std::min(demand.frame_rate, 60);
  if (session.preview_bandwidth_supported_)
    demand.max_bitrate_bps = wall_preview ? 0 : session.stream_bitrate_mbps_ * 1'000'000;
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
