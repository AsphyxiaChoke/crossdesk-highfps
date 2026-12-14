#include <display_stream_id.h>

#include <algorithm>
#include <chrono>
#include <cstring>
#include <memory>
#include <mutex>
#include <string_view>
#include <string>
#include <vector>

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
    const int selected = props->selected_display_.load();
    const auto source = src_id ? std::string_view(src_id, src_id_size) : std::string_view{};
    if (!props->display_windows_.Deliver(source, selected, *video_frame)) return;
    const auto timing_now = VideoLatencyFrame::Clock::now();
    const auto local_now_us = MiniRtcGetSystemTimeMicros(
        handler->BoundPeer(props->peer_));
    const auto* received_native = GetNativeVideoFrame(video_frame);
    const auto width = received_native ? received_native->width : video_frame->width;
    const auto height = received_native ? received_native->height : video_frame->height;
    if (props->received_display_ != selected && width > 0 && height > 0 &&
        (received_native || (video_frame->data && video_frame->size)) &&
        (source == MakeDisplayStreamId(selected) ||
         (!props->display_windows_.RoutesByDisplay() && !source.starts_with("Display"))))
      props->received_display_ = selected;
    props->received_video_stats_.Record(width, height, timing_now);
    const auto timing = props->video_latency_->Frame(
        video_frame->captured_timestamp, local_now_us, timing_now);
    auto native_renderer = props->GetVideoRenderer();
    if (native_renderer && native_renderer->IsActive()) {
      VideoRenderer::SubmitResult submit_result =
          VideoRenderer::SubmitResult::failed;
      if (const auto* native = GetNativeVideoFrame(video_frame)) {
        submit_result =
            native_renderer->SubmitNativeFrame(remote_id, *native, timing);
        // A CPU NV12 native frame is valid MiniRTC input, but the macOS Metal
        // fast path only accepts CVPixelBuffer. Materialize it when that path
        // rejects a software decoder's descriptor. This also supports peers
        // using CPU decoding when their platform hardware decoder is unavailable.
        if (submit_result == VideoRenderer::SubmitResult::failed &&
            native->type == MiniRtcNativeVideoFrameCpuNv12) {
          const size_t frame_size =
              static_cast<size_t>(native->width) * native->height * 3U / 2U;
          // Different display decoders may overlap while switching screens.
          thread_local std::vector<uint8_t> fallback;
          if (fallback.size() != frame_size) fallback.resize(frame_size);
          if (native->copy_to_nv12(native->owner, fallback.data(),
                                   fallback.size()) == 0) {
            submit_result = native_renderer->SubmitNv12(
                remote_id, fallback.data(), fallback.size(),
                static_cast<int>(native->width),
                static_cast<int>(native->height), timing);
          }
        }
      } else
      {
        submit_result = native_renderer->SubmitNv12(
            remote_id, reinterpret_cast<const uint8_t*>(video_frame->data),
            video_frame->size, video_frame->width, video_frame->height, timing);
      }
      if (submit_result == VideoRenderer::SubmitResult::submitted) {
        std::lock_guard<std::mutex> lock(props->video_frame_mutex_);
        const bool size_changed = (props->video_width_ != video_frame->width) ||
                                  (props->video_height_ != video_frame->height);
        if (size_changed) {
          props->render_rect_dirty_ = true;
        }
        props->video_width_ = video_frame->width;
        props->video_height_ = video_frame->height;
        props->video_size_ = video_frame->size;
        props->front_frame_.reset();
        props->back_frame_.reset();
        ++props->video_frame_sequence_;
        props->streaming_ = true;
        runtime->NotifyVideoFrameReady(*props);
        return;
      }
      if (submit_result == VideoRenderer::SubmitResult::dropped ||
          (submit_result == VideoRenderer::SubmitResult::failed &&
           native_renderer->IsActive())) {
        // Keep presenting the last native frame. A later decoded frame can
        // reuse an active renderer. If rendering disabled it concurrently,
        // continue below to materialize this frame for the CPU fallback.
        props->streaming_ = true;
        return;
      }
      if (submit_result == VideoRenderer::SubmitResult::not_selected) {
        props->streaming_ = true;
        return;
      }
    }
    {
      std::lock_guard<std::mutex> lock(props->video_frame_mutex_);
      size_t frame_size = video_frame->size;
      const MiniRtcNativeVideoFrame* native_frame =
          GetNativeVideoFrame(video_frame);
      if (native_frame) {
        frame_size = static_cast<size_t>(native_frame->width) *
                     native_frame->height * 3U / 2U;
      }
      if (frame_size == 0) {
        return;
      }

      // Allocate a third buffer only while the UI still owns the old snapshot.
      if (!props->back_frame_ || props->back_frame_.use_count() != 1) {
        props->back_frame_ =
            std::make_shared<std::vector<unsigned char>>(frame_size);
      }
      if (props->back_frame_->size() != frame_size) {
        props->back_frame_->resize(frame_size);
      }

      if (native_frame) {
        if (native_frame->copy_to_nv12(
                native_frame->owner, props->back_frame_->data(),
                props->back_frame_->size()) != 0) {
          return;
        }
      } else
      {
        if (!video_frame->data || video_frame->size < frame_size) {
          return;
        }
        std::memcpy(props->back_frame_->data(), video_frame->data, frame_size);
      }

      const bool size_changed = (props->video_width_ != video_frame->width) ||
                                (props->video_height_ != video_frame->height);
      if (size_changed) {
        props->render_rect_dirty_ = true;
      }

      props->video_width_ = video_frame->width;
      props->video_height_ = video_frame->height;
      props->video_size_ = frame_size;

      props->front_frame_.swap(props->back_frame_);
      props->video_frame_timing_ = timing;
      ++props->video_frame_sequence_;
    }

    props->streaming_ = true;
    runtime->NotifyVideoFrameReady(*props);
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
  if (src_id && std::string_view(src_id, src_id_size) == kMicrophoneStream) {
#ifdef _WIN32
    runtime->CountEndpointPayload(handler->ConnectionKey(user_id, user_id_size), handler->endpoint_epoch_, false, true, size);
#endif
    runtime->ReceiveMicrophoneAudio(handler->ConnectionKey(user_id, user_id_size),
                                    handler, data, size);
    return;
  }
  if (runtime->unattended_host_) {
    return;
  }

  std::lock_guard delivery_lock(runtime->audio_delivery_mutex_);
  const auto session =
      runtime->FindRemoteSession(handler->ConnectionKey(user_id, user_id_size));
  if (!session || session->closing_ || !session->audio_allowed_.load()) return;

  runtime->devices_.PushAudio(session->remote_id_, data, size);
}

}  // namespace crossdesk
