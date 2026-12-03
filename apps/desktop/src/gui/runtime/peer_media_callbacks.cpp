#include <libyuv.h>
#include <display_stream_id.h>

#include <algorithm>
#include <chrono>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "nv12_scaler.h"
#include "platform/video_renderer.h"
#include "runtime/gui_runtime.h"
#include "runtime/peer_event_handler.h"

namespace crossdesk {
namespace {

const MiniRtcNativeVideoFrame* GetNativeVideoFrame(const MiniRtcVideoFrame* frame) {
  if (!frame || !frame->native_frame) {
    return nullptr;
  }
  const auto* native = frame->native_frame;
  return native->struct_size >=
                     static_cast<uint32_t>(sizeof(MiniRtcNativeVideoFrame)) &&
                 native->owner && native->copy_to_nv12
             ? native
             : nullptr;
}

}  // namespace

void PeerEventHandler::OnReceiveVideoBuffer(
    const MiniRtcVideoFrame* video_frame, const char* user_id, size_t user_id_size,
    const char* src_id, size_t src_id_size, void* user_data) {
  auto* handler = static_cast<PeerEventHandler*>(user_data);
  if (!handler) return;
  auto callback = handler->EnterCallback();
  if (!callback || !handler->DataAllowed()) return;
  GuiRuntime* runtime = &handler->owner_;
  if (!video_frame) {
    return;
  }

  std::string remote_id = handler->ConnectionKey(user_id, user_id_size);
  auto props = runtime->FindRemoteSession(remote_id);
  if (!props) return;

  if (props->connection_established_) {
    const int main_display = props->selected_display_.load();
    const bool multi = props->remote_multi_display_stream_supported_.load();
    const int fallback = multi ? main_display : props->legacy_stream_display_.load();
    const auto target = ResolveIncomingDisplay(
        src_id ? std::string_view(src_id, src_id_size) : std::string_view{},
        fallback, multi);
    if (!target) return;
    const int display = *target;
    auto slot = props->GetOrCreateDisplaySlot(display);
    const auto timing_now = VideoLatencyFrame::Clock::now();
    // Pair the clocks before preview conversion so its cost is included.
    const auto local_now_us = MiniRtcGetSystemTimeMicros(
        handler->IsDirect() ? handler->DirectPeer() : props->peer_);
    const auto* received_native = GetNativeVideoFrame(video_frame);
    slot->received_video_stats_.Record(
        received_native ? received_native->width : video_frame->width,
        received_native ? received_native->height : video_frame->height,
        timing_now);
    // Convert only visible thumbnails, off the UI thread. A session retains
    // one latest RGBA image, not an unbounded queue of frames.
    const int preview_width = props->gallery_preview_width_.load();
    // Multiple video streams may decode concurrently for the same session.
    // Serialize access to the shared conversion buffers. Visible previews
    // consume incoming frames at the negotiated interactive cadence.
    std::unique_lock conversion_lock(props->gallery_conversion_mutex_,
                                     std::defer_lock);
    if (preview_width > 0 && display == main_display) conversion_lock.lock();
    if (conversion_lock.owns_lock()) {
      const auto gallery_timing = props->gallery_video_latency_->Frame(
          video_frame->captured_timestamp, local_now_us, timing_now);
      const auto* native = GetNativeVideoFrame(video_frame);
      const int w = native ? native->width : video_frame->width;
      const int h = native ? native->height : video_frame->height;
      if (w > 0 && h > 0 && w <= 16384 && h <= 16384 && !(w % 2) && !(h % 2)) {
        const size_t bytes = static_cast<size_t>(w) * h * 3 / 2;
        const uint8_t* data =
            reinterpret_cast<const uint8_t*>(video_frame->data);
        if (native) {
          props->gallery_nv12_.resize(bytes);
          data = native->copy_to_nv12(native->owner,
                                      props->gallery_nv12_.data(), bytes) == 0
                     ? props->gallery_nv12_.data()
                     : nullptr;
        } else if (video_frame->size < bytes)
          data = nullptr;
        if (data) {
          const double scale = std::min(
              {1.0, double(preview_width) / w, double(preview_width) / h});
          const int dw = std::max(2, int(w * scale) & ~1);
          const int dh = std::max(2, int(h * scale) & ~1);
          auto& scaled = props->gallery_scaled_;
          scaled.resize(static_cast<size_t>(dw) * dh * 3 / 2);
          if (ScaleNv12ViaI420(data, w, data + w * h, w, w, h, scaled.data(),
                               dw, scaled.data() + dw * dh, dw, dw, dh,
                               libyuv::kFilterBilinear,
                               &props->gallery_scratch_) == 0) {
            auto rgba = std::make_shared<std::vector<unsigned char>>(
                static_cast<size_t>(dw) * dh * 4);
            if (libyuv::NV12ToABGR(scaled.data(), dw, scaled.data() + dw * dh,
                                   dw, rgba->data(), dw * 4, dw, dh) == 0) {
              std::lock_guard lock(props->gallery_frame_mutex_);
              props->gallery_rgba_ = std::move(rgba);
              props->gallery_width_ = dw;
              props->gallery_height_ = dh;
              props->gallery_frame_at_ = timing_now;
              props->gallery_frame_timing_ = gallery_timing;
              ++props->gallery_sequence_;
            }
          }
        }
      }
    }
    if (conversion_lock.owns_lock()) conversion_lock.unlock();
    // DeskHub 单独展示时不用再保存全尺寸画面。
    if ((props->wall_managed_ && !props->stream_window_open_) ||
        (!multi && props->legacy_stream_paused_)) return;
    const auto timing = slot->video_latency_->Frame(
        video_frame->captured_timestamp, local_now_us, timing_now);
    const int width = received_native ? received_native->width : video_frame->width;
    const int height = received_native ? received_native->height : video_frame->height;
    if (width <= 0 || height <= 0 || width > 16384 || height > 16384) return;
    {
      std::lock_guard lock(slot->video_frame_mutex_);
      if (!props->connection_established_ ||
          (!multi && (props->legacy_stream_paused_ ||
                     display != props->legacy_stream_display_))) return;
      const auto& renderer = slot->renderer;
      bool native_submitted = false;
      if (renderer && renderer->IsActive()) {
        auto result = VideoRenderer::SubmitResult::failed;
        if (received_native) {
          result = renderer->SubmitNativeFrame(remote_id, *received_native, timing);
          if (result == VideoRenderer::SubmitResult::failed &&
              received_native->type == MiniRtcNativeVideoFrameCpuNv12) {
            auto& fallback_frame = slot->native_cpu_fallback_;
            fallback_frame.resize(static_cast<size_t>(width) * height * 3 / 2);
            if (received_native->copy_to_nv12(received_native->owner,
                                              fallback_frame.data(), fallback_frame.size()) == 0)
              result = renderer->SubmitNv12(remote_id, fallback_frame.data(),
                                            fallback_frame.size(), width, height, timing);
          }
        } else {
          result = renderer->SubmitNv12(remote_id,
              reinterpret_cast<const uint8_t*>(video_frame->data),
              video_frame->size, width, height, timing);
        }
        if (result == VideoRenderer::SubmitResult::dropped ||
            (result == VideoRenderer::SubmitResult::failed && renderer->IsActive()))
          return;
        native_submitted = result == VideoRenderer::SubmitResult::submitted;
      }

      if (native_submitted) {
        slot->front_frame_.reset();
        slot->back_frame_.reset();
      } else {
        const size_t frame_size = received_native
            ? static_cast<size_t>(width) * height * 3 / 2 : video_frame->size;
        if (!frame_size) return;
        auto& back = slot->back_frame_;
        if (!back || back.use_count() != 1)
          back = std::make_shared<std::vector<unsigned char>>();
        back->resize(frame_size);
        if (received_native) {
          if (received_native->copy_to_nv12(received_native->owner, back->data(),
                                            back->size()) != 0)
            return;
        } else {
          if (!video_frame->data) return;
          std::memcpy(back->data(), video_frame->data, frame_size);
        }
        slot->front_frame_.swap(back);
        if (display == props->selected_display_.load()) {
          std::lock_guard thumbnail_lock(props->thumbnail_mutex_);
          props->thumbnail_frame_ = slot->front_frame_;
          props->thumbnail_width_ = width;
          props->thumbnail_height_ = height;
        }
      }
      slot->video_width_ = width;
      slot->video_height_ = height;
      slot->video_frame_timing_ = timing;
      ++slot->video_frame_sequence_;
      slot->frame_dirty_ = true;
      if (!multi && display == props->legacy_stream_display_)
        props->legacy_received_display_ = display;
    }
    runtime->NotifyVideoFrameReady();
  }
}

void PeerEventHandler::OnReceiveAudioBuffer(
    const char* data, size_t size, const char* user_id, size_t user_id_size,
    const char* src_id, size_t src_id_size, void* user_data) {
  auto* handler = static_cast<PeerEventHandler*>(user_data);
  if (!handler) return;
  auto callback = handler->EnterCallback();
  if (!callback || !handler->DataAllowed()) return;
  GuiRuntime* runtime = &handler->owner_;
  if (runtime->unattended_host_) {
    return;
  }

  std::lock_guard delivery_lock(runtime->audio_delivery_mutex_);
  const auto session =
      runtime->FindRemoteSession(handler->ConnectionKey(user_id, user_id_size));
  if (!session || session->closing_ || !session->audio_allowed_.load()) return;
  runtime->audio_buffer_fresh_ = true;

  runtime->devices_.PushAudio(session->remote_id_, data, size);
}

}  // namespace crossdesk
