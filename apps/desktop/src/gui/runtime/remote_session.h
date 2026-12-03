/*
 * @Author: DI JUNKUN
 * @Date: 2026-09-04
 * Copyright (c) 2026 by DI JUNKUN, All Rights Reserved.
 */

#ifndef _REMOTE_SESSION_H_
#define _REMOTE_SESSION_H_

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>
#include <queue>
#include <string>
#include <vector>
#include <set>
#include <unordered_map>

#include <remote_action.h>
#include <preview_subscription.h>
#include <stream_names.h>
#include "display_info.h"
#include "features/gallery/preview_resolution.h"
#include "features/input/macos_modifier_swap.h"
#include "features/input/scroll_accumulator.h"
#include "runtime/display_resolution_state.h"
#include "cursor_presentation.h"
#include "minirtc.h"
#include "rendering/video_latency.h"
#include "runtime/net_traffic_stats_cache.h"
#include "runtime/received_video_stats.h"
#include "runtime/connection_auth_state.h"
#include "runtime/confirmed_video_frame_rate.h"

namespace crossdesk {
class PeerEventHandler;
class Thumbnail;
class VideoRenderer;
namespace lan {
struct Session;
}
}  // namespace crossdesk

namespace crossdesk::gui_detail {

struct FileTransferState {
  std::atomic<bool> file_sending_ = false;
  std::atomic<size_t> active_send_count_{0};
  std::atomic<uint64_t> file_sent_bytes_ = 0;
  std::atomic<uint64_t> file_total_bytes_ = 0;
  std::atomic<uint32_t> file_send_rate_bps_ = 0;
  std::mutex file_send_wire_mutex_;
  std::atomic<bool> file_transfer_window_visible_ = false;
  std::atomic<uint32_t> current_file_id_{0};

  struct QueuedFile {
    std::filesystem::path file_path;
    std::string file_label;
    std::string remote_id;
    uint32_t file_id = 0;
    size_t list_index = 0;
  };
  std::queue<QueuedFile> file_send_queue_;
  std::mutex file_queue_mutex_;

  enum class FileTransferStatus { Queued, Sending, Completed, Failed, Receiving, Cancelling, Cancelled };

  struct FileTransferInfo {
    std::string file_name;
    std::string remote_id;
    std::filesystem::path file_path;
    uint64_t file_size = 0;
    FileTransferStatus status = FileTransferStatus::Queued;
    uint64_t sent_bytes = 0;
    uint32_t file_id = 0;
    uint32_t rate_bps = 0;
    bool receiving = false;
    uint32_t wire_file_id = 0;
  };
  std::vector<FileTransferInfo> file_transfer_list_;
  // 任务记录只追加；索引在列表锁下使用，避免每次泵送扫描历史和排队记录。
  std::vector<size_t> active_send_rows_;
  std::mutex file_transfer_list_mutex_;
};

struct DisplayStreamSlot {
  // 同一把锁保护帧和渲染器绑定，切屏后旧解码回调不能再向已解绑的窗口提交。
  std::mutex video_frame_mutex_;
  std::shared_ptr<VideoRenderer> renderer;
  std::shared_ptr<std::vector<unsigned char>> front_frame_;
  std::shared_ptr<std::vector<unsigned char>> back_frame_;
  std::vector<unsigned char> native_cpu_fallback_;
  int video_width_ = 0;
  int video_height_ = 0;
  uint64_t video_frame_sequence_ = 0;
  VideoLatencyFrame video_frame_timing_;
  std::shared_ptr<VideoLatencyStats> video_latency_ =
      std::make_shared<VideoLatencyStats>();
  std::atomic<bool> frame_dirty_{true};
  int fps_ = 0;
  int frame_count_ = 0;
  std::chrono::steady_clock::time_point fps_sample_start_{};
  // 仅在网络统计面板打开时由界面线程刷新快照。
  std::chrono::steady_clock::time_point last_latency_refresh_{};
  std::optional<VideoLatencyStats::Snapshot> video_latency_snapshot_;
  ReceivedVideoStats received_video_stats_;

  void UpdatePresentationFps(bool connected,
                             std::chrono::steady_clock::time_point now) {
    if (!connected) {
      fps_ = 0;
      frame_count_ = 0;
      fps_sample_start_ = {};
      return;
    }
    if (fps_sample_start_ == std::chrono::steady_clock::time_point{}) {
      fps_sample_start_ = now;
      frame_count_ = 0;
      return;
    }
    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        now - fps_sample_start_).count();
    if (elapsed >= 1000) {
      fps_ = static_cast<int>(std::lround(frame_count_ * 1000.0 / elapsed));
      frame_count_ = 0;
      fps_sample_start_ = now;
    }
  }
};

// Runtime state for one connected or connecting remote endpoint. It groups the
// connection, media, input, window and transfer data that share one lifetime.
struct RemoteSession {
  // 由界面线程推进；一个重连周期最多 15 秒、启动四次。
  struct AutoReconnect {
    using Clock = std::chrono::steady_clock;
    Clock::time_point deadline{};
    Clock::time_point next_attempt{};
    int attempts = 0;

    bool Active() const { return deadline != Clock::time_point{}; }
    void Start(Clock::time_point now) {
      deadline = now + std::chrono::seconds(15);
      next_attempt = now + std::chrono::seconds(1);
      attempts = 0;
    }
    bool Due(Clock::time_point now) const {
      return Active() && now < deadline && now >= next_attempt && attempts < 4;
    }
    void Attempt(Clock::time_point now) {
      ++attempts;
      next_attempt = now + std::chrono::seconds(attempts == 1 ? 3 : 4);
    }
  } auto_reconnect_;

  bool CanAutoReconnect() const {
    return was_connected_ && stream_window_open_ &&
           !file_only_ && !closing_ && !remote_close_pending_;
  }

  std::shared_ptr<Thumbnail> history_store_;
  uint64_t history_generation_ = 0;
  // Wall membership, stream-window visibility and input ownership are separate.
  std::atomic<bool> wall_managed_{false};
  bool UsesWallPreview() const { return wall_managed_ && !stream_window_open_; }
  bool wall_preview_audio_ = false;
  int wall_preview_display_ = 0;
  std::atomic<bool> preview_subscription_supported_{false};
  std::atomic<bool> preview_resolution_supported_{false};
  std::atomic<bool> high_frame_rate_supported_{false};
  std::atomic<bool> preview_fps15_supported_{false};
  std::atomic<bool> preview_bandwidth_supported_{false};
  std::atomic<bool> remote_gamepad_supported_{false};
  std::atomic<bool> remote_yuv444_supported_{false};
  std::atomic<bool> remote_power_actions_supported_{false};
  std::atomic<bool> preview_needs_sync_{true};
  uint32_t preview_request_ = 0;
  PreviewSubscription preview_requested_;
  gallery::PreviewResolutionDebouncer preview_resolution_;
  std::chrono::steady_clock::time_point preview_request_at_{};
  std::atomic<bool> clipboard_allowed_{false};
  std::atomic<uint64_t> input_generation_{0};
  std::atomic<bool> audio_allowed_{false};
  std::atomic<int> gallery_preview_width_{0};
  std::mutex gallery_frame_mutex_;
  std::shared_ptr<std::vector<unsigned char>> gallery_rgba_;
  int gallery_width_ = 0, gallery_height_ = 0;
  uint64_t gallery_sequence_ = 0;
  std::chrono::steady_clock::time_point gallery_frame_at_{};
  VideoLatencyFrame gallery_frame_timing_;
  // Keep preview submission estimates separate from stream presentation times.
  std::shared_ptr<VideoLatencyStats> gallery_video_latency_ =
      std::make_shared<VideoLatencyStats>();
  // Decoder-thread scratch memory, never shared with the UI.
  std::mutex gallery_conversion_mutex_;
  std::vector<unsigned char> gallery_nv12_, gallery_scaled_, gallery_scratch_;
  std::shared_ptr<lan::Session> lan_session_;
  MiniRtcParams params_;
  MiniRtcPeerPtr* peer_ = nullptr;
  std::shared_ptr<PeerEventHandler> peer_events_;
  std::atomic<bool> closing_{false};
  // Transport callbacks request window closure; only the UI thread destroys it.
  std::atomic<bool> remote_close_pending_{false};
  std::string audio_label_ = kAudioStream;
  std::string data_label_ = kDataStream;
  std::string mouse_label_ = kMouseStream;
  std::string keyboard_label_ = kKeyboardStream;
  std::string file_label_ = kFileStream;
  std::string control_data_label_ = kControlStream;
  std::string file_feedback_label_ = kFileFeedbackStream;
  std::string clipboard_label_ = kClipboardStream;
  std::string local_id_;
  std::string remote_id_;
  // LAN uses a separate transport key for each connection to the same endpoint.
  std::string lan_record_id_;
  const std::string& DeviceRecordId() const {
    return lan_record_id_.empty() ? remote_id_ : lan_record_id_;
  }
  // Stable device/server identity; LAN's remote_id_ is a temporary session key.
  std::string device_preference_key_;
  ScrollAccumulator scroll_;  // UI thread, one fractional remainder per axis and session.
  bool exit_ = false;
  bool signal_connected_ = false;
  MiniRtcSignalStatus signal_status_ = MiniRtcSignalStatus::MiniRtcSignalClosed;
  std::atomic<bool> connection_established_{false};
  std::atomic<bool> was_connected_{false};
  // Transport callbacks publish changes; the UI thread persists history.
  std::atomic<bool> recent_connection_dirty_{false};
  bool rejoin_ = false;
  bool net_traffic_stats_button_pressed_ = false;
  bool enable_mouse_control_ = true;
  bool mouse_controller_is_started_ = false;
  std::atomic<bool> audio_capture_button_pressed_{true};
  bool control_mouse_ = true;
  bool stream_preferences_loaded_ = false;
  std::atomic<bool> clipboard_sync_enabled_{true};
  bool stream_gamepad_enabled_ = true;
  int stream_bitrate_mbps_ = 0;
  int preferred_stream_display_ = -1;
  bool p2p_mode_ = true;
  bool remember_password_ = false;
  char remote_password_[7] = "";
  ConnectionAuthState connection_auth_;
  std::mutex thumbnail_mutex_;
  std::shared_ptr<std::vector<unsigned char>> thumbnail_frame_;
  int thumbnail_width_ = 0;
  int thumbnail_height_ = 0;
  std::atomic<int> selected_display_{0};
  std::atomic<int> legacy_stream_display_{0};
  std::atomic<int> legacy_received_display_{-1};
  std::atomic<bool> legacy_stream_paused_{false};
  std::atomic<bool> remote_multi_display_stream_supported_{false};
  // 窗口和订阅请求只在界面线程维护。
  std::set<int> detached_displays_;
  std::vector<int> last_requested_display_streams_;
  int last_legacy_display_request_ = -1;
  std::atomic<bool> last_focused_stream_{false};
  std::atomic<bool> stream_window_open_{true};
  std::atomic<bool> file_only_{false};
  std::atomic<bool> file_only_open_pending_{false};
  std::atomic<bool> file_only_browser_opened_{false};
  // 连接和界面轮询只在 UI 线程记录此时间。
  std::chrono::steady_clock::time_point file_only_connected_at_{};
  std::string remote_host_name_;
  // Host metadata and dismissal state belong to this connection and are
  // protected by remote_version_mutex_.
  std::mutex remote_version_mutex_;
  MacosModifierSwap modifier_swap_;  // Protected by remote_version_mutex_.
  bool remote_host_info_received_ = false;
  std::atomic<bool> remote_relative_mouse_supported_{false};
#ifdef _WIN32
  std::atomic<bool> remote_cursor_capture_supported_{false};
  std::atomic<bool> remote_cursor_capture_requested_{false};
#endif
  std::string remote_app_version_;
  std::string remote_mac_address_;
  std::string remote_wol_broadcast_ip_;
  HostPlatform remote_platform_ = HostPlatform::Unknown;
  // Retain history metadata after disconnect resets the live capabilities.
  HostPlatform recent_platform_ = HostPlatform::Unknown;
  bool remote_update_dismissed_ = false;
  bool remote_service_status_received_ = false;
  std::mutex video_settings_mutex_;
  ConfirmedVideoFrameRate confirmed_frame_rate_;
  // Requested and confirmed settings for this remote session only.
  VideoSettings video_settings_{2, 60, 1, 0, false, false};
  VideoSettings preferred_video_settings_{2, 60, 1, 0, false, false};
  bool stream_video_settings_need_sync_ = false;
  bool stream_video_safe_fallback_ = false;
  bool video_settings_supported_ = false;
  VideoSettings applied_video_settings_{2, 60, 1, 0, false, false};
  bool video_settings_pending_ = false;
  bool video_settings_failed_ = false;
  uint64_t video_settings_request_tick_ = 0;
  std::mutex privacy_status_mutex_;
  PrivacyStatus privacy_status_{};
  bool privacy_status_received_ = false;
  bool privacy_unlock_notice_ = false;
  bool privacy_desktop_available_ = true;
  bool privacy_command_pending_ = false;
  uint64_t privacy_command_tick_ = 0;
  uint32_t privacy_request_revision_ = 0;
  uint64_t privacy_status_tick_ = 0;
  bool remote_service_available_ = false;
  std::string remote_interactive_stage_;
  std::vector<DisplayInfo> display_info_list_;
  std::mutex display_resolution_mutex_;
  DisplayResolutionState display_resolution_;
  // Cursor snapshots arrive on the transport callback thread and are applied
  // by the Slint UI thread. Keep the snapshot atomic as a unit so visibility
  // and shape cannot briefly come from different protocol messages.
  std::mutex remote_cursor_state_mutex_;
  CursorState remote_cursor_state_{};
  bool remote_cursor_state_received_ = false;
  CursorPresentation cursor_presentation_;
  // Shared by minirtc callbacks, Slint rendering and SDL audio callbacks.
  std::atomic<MiniRtcConnectionStatus> connection_status_ = MiniRtcConnectionStatus::MiniRtcConnectionClosed;
  std::atomic<MiniRtcTraversalMode> traversal_mode_{MiniRtcTraversalMode::MiniRtcTraversalUnknown};
  NetTrafficStatsCache net_traffic_stats_;

  using QueuedFile = FileTransferState::QueuedFile;
  using FileTransferStatus = FileTransferState::FileTransferStatus;
  using FileTransferInfo = FileTransferState::FileTransferInfo;
  FileTransferState file_transfer_;

  std::shared_ptr<DisplayStreamSlot> GetOrCreateDisplaySlot(int display) {
    std::lock_guard lock(display_slots_mutex_);
    auto& slot = display_slots_[display];
    if (!slot) slot = std::make_shared<DisplayStreamSlot>();
    return slot;
  }

  std::shared_ptr<DisplayStreamSlot> FindDisplaySlot(int display) const {
    std::lock_guard lock(display_slots_mutex_);
    const auto it = display_slots_.find(display);
    return it == display_slots_.end() ? nullptr : it->second;
  }

  std::vector<std::shared_ptr<DisplayStreamSlot>> DisplaySlots() const {
    std::lock_guard lock(display_slots_mutex_);
    std::vector<std::shared_ptr<DisplayStreamSlot>> result;
    result.reserve(display_slots_.size());
    for (const auto& [id, slot] : display_slots_) result.push_back(slot);
    return result;
  }

  void SnapshotMainDisplay();
  void ResetDisplayFrames();

 private:
  mutable std::mutex display_slots_mutex_;
  std::unordered_map<int, std::shared_ptr<DisplayStreamSlot>> display_slots_;

};

using RemoteSessionPtr = std::shared_ptr<RemoteSession>;

}  // namespace crossdesk::gui_detail

#endif
