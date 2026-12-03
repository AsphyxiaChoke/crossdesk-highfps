#include "clipboard_controller.h"
#include "clipboard_image_wire.h"

#include <SDL3/SDL_clipboard.h>
#include <SDL3/SDL_events.h>
#include <shared_mutex>

#include "clipboard.h"
#include "rd_log.h"
#include "runtime/gui_runtime.h"

namespace crossdesk {
namespace {

bool ImageViewerSelected(const std::shared_ptr<gui_detail::RemoteSession>& viewer) {
  return viewer && !viewer->closing_ && viewer->connection_established_ &&
      viewer->stream_window_open_ && viewer->last_focused_stream_ && viewer->control_mouse_;
}

}  // namespace

struct ClipboardController::FileSession {
  std::weak_ptr<PeerEventHandler> events;
  std::weak_ptr<gui_detail::RemoteSession> viewer;
  bool controlling = false;
  std::unique_ptr<ClipboardFileTransfer> transfer;
  std::mutex image_mutex;
  clipboard_image::Assembler image;

  bool SyncEnabled() const {
    if (!controlling) return true;
    const auto session = viewer.lock();
    return session && !session->closing_ && session->clipboard_sync_enabled_;
  }
};

bool ClipboardController::FileSessionActive(const std::string& remote,
                                            const std::shared_ptr<FileSession>& session) {
  if (!session || !events_enabled_.load() || owner_.unattended_host_) return false;
  const auto events = session->events.lock();
  if (!events || !events->DataAllowed()) return false;
  if (session->controlling) {
    const auto viewer = session->viewer.lock();
    if (!viewer || viewer->closing_) return false;
    std::shared_lock lock(owner_.remote_sessions_mutex_);
    const auto found = owner_.remote_sessions_.find(remote);
    if (found == owner_.remote_sessions_.end() || found->second != viewer ||
        viewer->peer_events_ != events) return false;
  } else if (!owner_.IsAuthorizedController(remote) || owner_.ControllerEvents(remote) != events) {
    return false;
  }
  std::lock_guard lock(file_sessions_mutex_);
  const auto found = file_sessions_.find(remote);
  return found != file_sessions_.end() && found->second == session;
}

bool ClipboardController::SendFileChannelPacket(
    const std::string& remote, const std::shared_ptr<FileSession>& session,
    std::string_view packet) {
  if (!FileSessionActive(remote, session)) return false;
  const auto events = session->events.lock();
  if (!events) return false;
  auto callback = events->EnterCallback();
  if (!callback || !events->DataAllowed()) return false;
  if (!session->controlling)
    return owner_.SendControllerData(remote, packet.data(), packet.size(),
                                     kClipboardFilesStream) == 0;
  const auto viewer = session->viewer.lock();
  std::shared_lock lock(owner_.remote_sessions_mutex_);
  return viewer && !viewer->closing_ && viewer->peer_events_ == events && viewer->peer_ &&
      MiniRtcSendReliableDataFrame(viewer->peer_, packet.data(), packet.size(),
                                   kClipboardFilesStream) == 0;
}

void ClipboardController::SetFileSupport(const std::string& remote, PeerEventHandler* source,
                                         bool supported) {
#ifndef __OHOS__
  if (!events_enabled_.load() || owner_.unattended_host_) return;
  const auto viewer = owner_.FindRemoteSession(remote);
  const auto events = viewer ? viewer->peer_events_ : owner_.ControllerEvents(remote);
  if (!events || events.get() != source || !events->DataAllowed()) return;
  std::shared_ptr<FileSession> previous;
  {
    std::lock_guard lock(file_sessions_mutex_);
    if (!events_enabled_.load()) return;
    auto& slot = file_sessions_[remote];
    if (supported && slot && slot->events.lock() == events) return;
    previous = std::move(slot);
    if (!supported) file_sessions_.erase(remote);
    else {
      auto session = std::make_shared<FileSession>();
      session->events = events; session->viewer = viewer; session->controlling = bool(viewer);
      const std::weak_ptr<FileSession> weak = session;
      session->transfer = std::make_unique<ClipboardFileTransfer>(
          [this, remote, weak](const std::string& packet) {
            return SendFileChannelPacket(remote, weak.lock(), packet);
          }, [this, remote, weak]() -> std::optional<uint64_t> {
            const auto session = weak.lock();
            if (!FileSessionActive(remote, session) || !session->SyncEnabled()) return {};
            if (session->controlling) {
              const auto viewer = session->viewer.lock();
              if (!viewer || !viewer->clipboard_allowed_.load()) return {};
            }
            std::lock_guard lock(pending_mutex_);
            return clipboard_revision_.load();
          }, [this, remote, weak](std::shared_ptr<ClipboardFilePromise> offer,
                                  uint64_t revision, uint32_t token) {
            const auto session = weak.lock();
            if (!FileSessionActive(remote, session)) { offer->Cancel(); return; }
            const std::weak_ptr<ClipboardFilePromise> pending_offer = offer;
            offer->SetRequest([weak, pending_offer, token] {
              const auto session = weak.lock();
              if (session && session->transfer->Paste(token)) return;
              if (const auto offer = pending_offer.lock()) offer->Cancel();
            });
            std::optional<PendingFiles> previous;
            {
              std::lock_guard lock(pending_mutex_);
              if (events_enabled_.load() && session->SyncEnabled()) {
                previous.swap(pending_files_);
                pending_files_ = PendingFiles{remote, weak, std::move(offer), revision, token};
              }
            }
            if (offer) session->transfer->Revoke(token, *offer);
            if (previous) if (const auto old = previous->session.lock())
              old->transfer->Revoke(previous->token, *previous->offer);
          }, ClipboardFileTransfer::Progress{},
          [this, weak, token = uint32_t{}, id = uint64_t{}]
              (const ClipboardFileTransfer::ReceiveProgress& progress) mutable {
            if (token != progress.token) {
              token = progress.token; id = ++next_file_progress_id_;
            }
            std::lock_guard lock(file_progress_mutex_);
            if (id <= dismissed_file_progress_id_ || (file_progress_ && file_progress_->id > id)) return;
            const auto now = std::chrono::steady_clock::now();
            if (!file_progress_ || file_progress_->id != id)
              file_progress_ = FileReceiveProgress{id, progress, now, now};
            else {
              if (file_progress_->transfer.status != progress.status) file_progress_->updated = now;
              file_progress_->transfer = progress;
            }
            file_progress_session_ = weak;
          }, [weak] {
            const auto session = weak.lock();
            // 文件可以粘贴到其他本地窗口，离开焦点不等同于关闭同步。
            return session && session->SyncEnabled();
          });
      slot = std::move(session);
    }
  }
  if (previous) previous->transfer->Stop();
#endif
}

void ClipboardController::ReceiveFiles(const char* data, size_t size, const std::string& remote,
                                       PeerEventHandler* source) {
  std::shared_ptr<FileSession> session;
  {
    std::lock_guard lock(file_sessions_mutex_);
    const auto found = file_sessions_.find(remote);
    if (found != file_sessions_.end()) session = found->second;
  }
  if (!FileSessionActive(remote, session) || session->events.lock().get() != source) return;
  if (!clipboard_image::IsFrame(data, size)) {
    session->transfer->Receive(data, size);
    return;
  }
  if (session->controlling) {
    const auto viewer = session->viewer.lock();
    if (!viewer || !viewer->clipboard_allowed_.load()) return;
  }
  std::optional<clipboard_image::Image> image;
  {
    std::lock_guard lock(session->image_mutex);
    image = session->image.Receive(data, size, clipboard_revision_.load());
  }
  if (!image) return;
  {
    std::lock_guard lock(pending_mutex_);
    if (!events_enabled_.load()) return;
    pending_image_ = PendingImage{remote, session, std::move(image->png), image->revision};
  }
  SDL_Event event{};
  event.type = event_type_;
  if (event_type_) (void)SDL_PushEvent(&event);
}

void ClipboardController::SendLocalImage(std::vector<uint8_t> png) {
  std::vector<std::pair<std::string, std::shared_ptr<FileSession>>> sessions;
  {
    std::lock_guard lock(file_sessions_mutex_);
    sessions.assign(file_sessions_.begin(), file_sessions_.end());
  }
  deferred_image_session_.reset();
  if (++next_image_token_ == 0) ++next_image_token_;
  for (const auto& [remote, session] : sessions) {
    if (!FileSessionActive(remote, session)) continue;
    if (session->controlling) {
      const auto viewer = session->viewer.lock();
      if (!ImageViewerSelected(viewer)) continue;
      if (!viewer->clipboard_allowed_.load()) {
        deferred_image_session_ = viewer;
        continue;
      }
    }
    if (!clipboard_image::SendPng(png, next_image_token_, [&](std::string_view packet) {
          return SendFileChannelPacket(remote, session, packet);
        })) LOG_DEBUG("Clipboard image send interrupted");
  }
  if (deferred_image_session_.expired()) deferred_image_.clear();
  else deferred_image_ = std::move(png);
}

void ClipboardController::SendDeferredLocalImage() {
  if (deferred_image_.empty()) return;
  const auto viewer = deferred_image_session_.lock();
  if (!ImageViewerSelected(viewer)) {
    deferred_image_.clear();
    deferred_image_session_.reset();
    return;
  }
  if (!viewer->clipboard_allowed_.load()) return;
  const auto& remote = viewer->remote_id_;
  std::shared_ptr<FileSession> session;
  {
    std::lock_guard lock(file_sessions_mutex_);
    const auto found = file_sessions_.find(remote);
    if (found != file_sessions_.end()) session = found->second;
  }
  if (session && session->viewer.lock() == viewer) {
    if (++next_image_token_ == 0) ++next_image_token_;
    if (!clipboard_image::SendPng(deferred_image_, next_image_token_,
        [&](std::string_view packet) { return SendFileChannelPacket(remote, session, packet); }))
      LOG_DEBUG("Deferred clipboard image send interrupted");
  }
  deferred_image_.clear();
  deferred_image_session_.reset();
}

void ClipboardController::ApplyPendingImage() {
#ifndef __OHOS__
  std::optional<PendingImage> pending;
  {
    std::lock_guard lock(pending_mutex_);
    pending.swap(pending_image_);
  }
  if (!pending) return;
  const auto session = pending->session.lock();
  if (!FileSessionActive(pending->remote, session)) return;
  if (session->controlling) {
    const auto viewer = session->viewer.lock();
    if (!ImageViewerSelected(viewer) || !viewer->clipboard_allowed_.load()) return;
  }
  // 传输途中有本地复制时，保留用户最近复制的内容。
  HandleLocalUpdate();
  if (pending->revision != clipboard_revision_.load() ||
      !FileSessionActive(pending->remote, session)) return;
  if (!Clipboard::SetImagePng(pending->png.data(), pending->png.size())) return;
  ClearFileOffer();
  ++clipboard_revision_;
  last_files_.clear();
  local_files_ = false;
  last_text_.clear();
  deferred_file_session_.reset();
  deferred_local_session_.reset();
  ResetLocalImage();
  last_image_hash_ = clipboard_image::Hash(pending->png);
  last_image_change_ = Clipboard::ChangeCount();
  SendLocalFiles(true);
#endif
}

void ClipboardController::SendLocalFiles(bool changed) {
  std::vector<std::pair<std::string, std::shared_ptr<FileSession>>> sessions;
  {
    std::lock_guard lock(file_sessions_mutex_);
    for (const auto& entry : file_sessions_) sessions.push_back(entry);
  }
  for (const auto& [remote, session] : sessions) {
    if (!FileSessionActive(remote, session)) {
      {
        std::lock_guard lock(file_sessions_mutex_);
        const auto found = file_sessions_.find(remote);
        if (found != file_sessions_.end() && found->second == session) file_sessions_.erase(found);
      }
      session->transfer->Stop();
      continue;
    }
    if (changed) session->transfer->Copy({});
    if (!local_files_ || last_files_.empty()) continue;
    if (session->controlling) {
      const auto viewer = session->viewer.lock();
      if (!viewer) continue;
      if (!viewer->stream_window_open_ || !viewer->last_focused_stream_ || !viewer->control_mouse_) {
        if (deferred_file_session_.lock() == viewer) deferred_file_session_.reset();
        continue;
      }
      if (!viewer->clipboard_allowed_.load()) {
        if (changed && viewer->stream_window_open_ && viewer->last_focused_stream_ && viewer->control_mouse_)
          deferred_file_session_ = viewer;
        continue;
      }
      if (!changed && deferred_file_session_.lock() != viewer) continue;
      session->transfer->Copy(last_files_);
      deferred_file_session_.reset();
    } else if (changed) session->transfer->Copy(last_files_);
  }
}

void ClipboardController::SetViewerFileSyncEnabled(
    const std::shared_ptr<gui_detail::RemoteSession>& viewer, bool enabled) {
  std::shared_ptr<FileSession> session;
  {
    std::lock_guard lock(file_sessions_mutex_);
    const auto found = file_sessions_.find(viewer->remote_id_);
    if (found != file_sessions_.end() && found->second->viewer.lock() == viewer)
      session = found->second;
  }
  if (session) session->transfer->SetSyncEnabled(enabled);
  if (enabled) return;
  if (deferred_file_session_.lock() == viewer) deferred_file_session_.reset();
  const auto belongs_to_viewer = [&](const PendingFiles& files) {
    const auto session = files.session.lock();
    return files.remote == viewer->remote_id_ &&
        (!session || session->viewer.lock() == viewer);
  };
  std::optional<PendingFiles> queued;
  {
    std::lock_guard lock(pending_mutex_);
    if (pending_files_ && belongs_to_viewer(*pending_files_)) queued.swap(pending_files_);
  }
  if (queued) {
    if (const auto queued_session = queued->session.lock())
      queued_session->transfer->Revoke(queued->token, *queued->offer);
    else
      queued->offer->Cancel();
  }
  if (file_offer_ && belongs_to_viewer(*file_offer_)) ClearFileOffer();
}

void ClipboardController::ApplyPendingFiles() {
#ifndef __OHOS__
  if (file_offer_) {
    const auto session = file_offer_->session.lock();
    if (!file_offer_->offer->valid() || !FileSessionActive(file_offer_->remote, session) ||
        !session->SyncEnabled()) ClearFileOffer();
  }
  std::optional<PendingFiles> pending;
  { std::lock_guard lock(pending_mutex_); pending.swap(pending_files_); }
  if (!pending) return;
  const auto session = pending->session.lock();
  const auto reject = [&] {
    if (session) session->transfer->Revoke(pending->token, *pending->offer);
    else pending->offer->Cancel();
  };
  // Observe a local copy even when SDL has not delivered its notification yet.
  HandleLocalUpdate();
  if (!FileSessionActive(pending->remote, session)) { reject(); return; }
  if (session->controlling) {
    const auto viewer = session->viewer.lock();
    if (!viewer || !viewer->stream_window_open_ || !viewer->last_focused_stream_ || !viewer->control_mouse_) {
      reject(); return;
    }
  }
  std::lock_guard commit_lock(pending_mutex_);
  if (pending->revision != clipboard_revision_.load() ||
      !session->transfer->CanUseOffer(pending->token)) { reject(); return; }
  ClearFileOffer();
  Clipboard::FileOfferError error = Clipboard::FileOfferError::PublishFailed;
  if (!Clipboard::SetFileOffer(pending->offer, &error)) {
    LOG_WARN("Failed to publish clipboard file offer");
    // Reject metadata without starting a download, but explain why this
    // receiver cannot paste instead of leaving its user with a silent failure.
    pending->offer->Cancel();
    {
      std::lock_guard lock(file_progress_mutex_);
      const auto now = std::chrono::steady_clock::now();
      FileReceiveProgress notice;
      notice.id = ++next_file_progress_id_;
      notice.transfer.token = pending->token;
      notice.transfer.status = file_transfer::ReceiveStatus::Failed;
      notice.started = notice.updated = now;
      notice.offer_error = error;
      file_progress_ = notice;
      file_progress_session_ = session;
    }
    session->transfer->CancelReceive(pending->token);
    return;
  }
  ++clipboard_revision_;
  last_files_.clear();
  last_text_.clear(); local_files_ = false;
  ResetLocalImage();
  deferred_file_session_.reset(); deferred_local_session_.reset();
  file_offer_ = std::move(pending);
#endif
}

void ClipboardController::ClearFileOffer() {
#ifndef __OHOS__
  if (!file_offer_) return;
  if (file_offer_->offer->failed()) {
    std::lock_guard lock(file_progress_mutex_);
    if (file_progress_ && file_progress_->transfer.token == file_offer_->token &&
        file_progress_session_.lock() == file_offer_->session.lock()) {
      file_progress_->transfer.status = file_transfer::ReceiveStatus::Failed;
      file_progress_->updated = std::chrono::steady_clock::now();
    }
  }
  if (const auto session = file_offer_->session.lock())
    session->transfer->Revoke(file_offer_->token, *file_offer_->offer);
  else
    file_offer_->offer->Cancel();
  Clipboard::ClearFileOffer();
  file_offer_.reset();
#endif
}

void ClipboardController::StopFiles() {
  ClearFileOffer();
  std::unordered_map<std::string, std::shared_ptr<FileSession>> sessions;
  { std::lock_guard lock(file_sessions_mutex_); sessions.swap(file_sessions_); }
  for (const auto& [_, session] : sessions) session->transfer->Stop();
  { std::lock_guard lock(pending_mutex_); pending_files_.reset(); pending_image_.reset(); }
  { std::lock_guard lock(file_progress_mutex_); file_progress_.reset(); file_progress_session_.reset(); }
}

std::optional<ClipboardController::FileReceiveProgress> ClipboardController::FileReceiveSnapshot() {
  std::lock_guard lock(file_progress_mutex_);
  return file_progress_;
}

void ClipboardController::CancelFileReceive(uint64_t id) {
  std::shared_ptr<FileSession> session;
  uint32_t token = 0;
  {
    std::lock_guard lock(file_progress_mutex_);
    if (!file_progress_ || file_progress_->id != id ||
        file_progress_->transfer.status != file_transfer::ReceiveStatus::Receiving) return;
    session = file_progress_session_.lock(); token = file_progress_->transfer.token;
  }
  if (file_offer_ && file_offer_->token == token && file_offer_->session.lock() == session)
    file_offer_->offer->Cancel();
  if (session) session->transfer->CancelReceive(token);
}

void ClipboardController::DismissFileReceive(uint64_t id) {
  std::lock_guard lock(file_progress_mutex_);
  if (!file_progress_ || file_progress_->id != id) return;
  dismissed_file_progress_id_ = id;
  file_progress_.reset(); file_progress_session_.reset();
}

}  // namespace crossdesk
