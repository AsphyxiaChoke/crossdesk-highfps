#include "features/file_transfer/file_transfer_manager.h"

#include <algorithm>
#include <charconv>
#include <limits>
#include <random>
#include <thread>

#include "filesystem_utf8.h"
#include "rd_log.h"
#include "runtime/gui_runtime.h"

namespace crossdesk {
namespace {
constexpr size_t kMaxConcurrentFileSends = 6;
constexpr auto kSendRateSampleInterval = std::chrono::milliseconds(500);
using SendStatus = gui_detail::FileTransferState::FileTransferStatus;

// 调用方持有列表锁。最新收到确认的活跃文件优先，否则沿用仍在发送的文件。
void RefreshSendSummary(gui_detail::FileTransferState& state,
                        const gui_detail::FileTransferState::FileTransferInfo& updated,
                        bool prefer_updated) {
  const auto current_id = state.current_file_id_.load();
  const gui_detail::FileTransferState::FileTransferInfo* current = nullptr;
  const gui_detail::FileTransferState::FileTransferInfo* newest = nullptr;
  uint64_t rate = 0;
  for (const auto index : state.active_send_rows_) {
    const auto& info = state.file_transfer_list_[index];
    if (info.status != SendStatus::Sending) continue;
    rate += info.rate_bps;
    newest = &info;
    if (info.file_id == current_id) current = &info;
  }
  if (prefer_updated && updated.status == SendStatus::Sending) current = &updated;
  if (!current) current = newest;
  if (!current && updated.status == SendStatus::Completed) current = &updated;
  state.file_send_rate_bps_ = static_cast<uint32_t>((std::min)(
      rate, static_cast<uint64_t>((std::numeric_limits<uint32_t>::max)())));
  state.file_sent_bytes_ = current ? current->sent_bytes : 0;
  state.file_total_bytes_ = current ? current->file_size : 0;
  state.current_file_id_ = current ? current->file_id : 0;
}
}  // namespace

FileTransferManager::FileTransferManager(GuiRuntime& owner)
    : owner_(owner), browser_(
        [this](const auto& remote, const auto& message) { return SendBrowser(remote, message); },
        {},
        [this](const auto& remote, uint32_t id, const auto& directory) {
          if (!BrowserConnected(remote)) return false;
          std::shared_ptr<PeerEventHandler> events;
          {
            std::lock_guard lock(browser_mutex_);
            const auto found = browser_peers_.find(remote);
            if (found == browser_peers_.end()) return false;
            events = found->second;
          }
          const auto receiver = ReceiverFor(events.get(), remote);
          return receiver && receiver->ReserveDirectory(id, directory, kMaxTransferFiles);
        },
        [this](const auto& remote, uint32_t id) {
          if (!BrowserConnected(remote)) return false;
          for (const auto& info : BrowserTransfers(remote))
            if (!info.receiving && info.file_id == id) return CancelSend(id);
          return false;
        },
        [this](const auto& remote, const auto& path, uint32_t id,
               const std::string& transfer_id, bool requested_by_peer) {
          if (!BrowserConnected(remote)) return false;
          const auto props = owner_.FindRemoteSession(remote);
          const auto& label = props ? props->file_label_ : owner_.file_label_;
          if (ProcessSelectedFile(path, props, label, remote, id, transfer_id, requested_by_peer))
            return true;
          if (!requested_by_peer || transfer_id.empty()) {
            const auto cancel = EncodeFileCancel(id, 0);
            SendBrowserFrame(remote, cancel.data(), cancel.size(), label);
          }
          return false;
        },
        [this](const auto& remote, const auto& message) { ObserveTransfer(remote, message); }) {}
FileTransferManager::~FileTransferManager() { Shutdown(); }

void FileTransferManager::Shutdown() {
  browser_.Stop();
  std::vector<std::future<void>> workers;
  {
    std::lock_guard lock(workers_mutex_);
    stopping_ = true;
    workers.swap(workers_);
  }
  {
    std::lock_guard lock(sessions_mutex_);
    for (auto& [id, sender] : senders_) sender.session->Cancel();
    for (auto& [handler, peers] : receivers_)
      for (auto& [id, receiver] : peers) receiver.session->Cancel();
    receivers_.clear();
  }
  wake_.notify_all();
  for (auto& worker : workers) worker.wait();
}

FileTransferManager::FileTransferState& FileTransferManager::global_state() { return global_state_; }
FileTransferManager::FileTransferState& FileTransferManager::received_state() { return received_state_; }
FileTransferManager::FileTransferState& FileTransferManager::state_for(const std::shared_ptr<RemoteSession>& props) {
  return props ? props->file_transfer_ : global_state_;
}

bool FileTransferManager::ProcessSelectedFile(const std::string& path,
    const std::shared_ptr<RemoteSession>& props, const std::string& file_label,
    const std::string& remote_id, uint32_t file_id, const std::string& transfer_id,
    bool requested_by_peer) {
  if (path.empty() || stopping_ || (props && props->closing_)) return false;
  const auto file_path = PathFromUtf8(path);
  std::error_code ec;
  if (!std::filesystem::is_regular_file(file_path, ec)) return false;
  const auto size = std::filesystem::file_size(file_path, ec);
  if (ec) return false;
  auto& state = state_for(props);
  // Allocate once at enqueue time so queued and active notifications keep the
  // same identity, including repeated sends of the same path.
  const auto id = file_id ? file_id : file_transfer::Session::NextFileId();
  uint32_t parent_id = 0;
  if (!requested_by_peer && !transfer_id.empty()) {
    std::lock_guard lock(received_state_.file_transfer_list_mutex_);
    const auto batch = batches_.find(transfer_id);
    if (batch != batches_.end() && !batch->second.receiving && batch->second.remote_id == remote_id)
      parent_id = batch->second.file_id;
  }
  {
    std::lock_guard queue_lock(state.file_queue_mutex_);
    std::lock_guard list_lock(state.file_transfer_list_mutex_);
    FileTransferState::FileTransferInfo info;
    const auto name = file_path.filename().u8string();
    info.file_name.assign(name.begin(), name.end());
    info.remote_id = props ? props->remote_id_ : remote_id;
    info.file_path = file_path; info.file_size = size;
    info.file_id = id;
    info.parent_id = parent_id;
    info.notify_locally = !requested_by_peer;
    info.status = SendStatus::Queued;
    const auto index = state.file_transfer_list_.size();
    state.file_transfer_list_.push_back(std::move(info));
    state.file_send_queue_.push({file_path, file_label, props ? props->remote_id_ : remote_id, id, index,
                                 requested_by_peer ? transfer_id : std::string{}});
    state.file_transfer_window_visible_ = true;
  }
  ProcessQueue(props);
  return true;
}

void FileTransferManager::ProcessQueue(const std::shared_ptr<RemoteSession>& props) {
  std::lock_guard workers_lock(workers_mutex_);
  auto& state = state_for(props);
  std::lock_guard queue_lock(state.file_queue_mutex_);
  if (stopping_ || state.file_send_queue_.empty() ||
      state.active_send_count_.load() >= kMaxConcurrentFileSends) return;
  std::erase_if(workers_, [](auto& worker) {
    return worker.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
  });
  while (!state.file_send_queue_.empty() &&
         state.active_send_count_.load() < kMaxConcurrentFileSends) {
    auto file = std::move(state.file_send_queue_.front());
    state.file_send_queue_.pop();
    ++state.active_send_count_;
    state.file_sending_ = true;
    workers_.push_back(std::async(std::launch::async,
        [this, props, file = std::move(file)] { SendQueuedFile(props, file); }));
  }
}

void FileTransferManager::SendQueuedFile(const std::shared_ptr<RemoteSession>& props,
                                        const FileTransferState::QueuedFile& file) {
  auto& state = state_for(props);
  const auto id = file.file_id;
  const auto index = file.list_index;
  MiniRtcPeerPtr* peer;
  std::shared_ptr<PeerEventHandler> events;
  {
    std::shared_lock lock(owner_.remote_sessions_mutex_);
    peer = props ? props->peer_ : owner_.peer_;
    events = props ? props->peer_events_ : owner_.peer_events_;
  }
  if (!props && file.remote_id.rfind("lan/", 0) == 0) {
    events = owner_.ControllerEvents(file.remote_id);
    peer = events ? events->DirectPeer() : nullptr;
  }
  const auto send = [this, peer, events, props, &state, remote = file.remote_id,
                     label = file.file_label](const char*, const char* data, size_t size) {
    if (!peer || !events || (props && props->closing_) ||
        (!props && !owner_.IsAuthorizedController(remote))) return -1;
    auto callback = events->EnterCallback();
    if (!callback || !events->DataAllowed()) return -1;
    const auto wire_id = events->WireId(remote);
    // 同一连接只串行交给传输层；各文件独立读取、等待确认和填充窗口。
    std::lock_guard wire_lock(state.file_send_wire_mutex_);
    return PeerSendReliableDataFrameToPeer(peer, data, size, label.c_str(),
                                         wire_id.data(), wire_id.size());
  };
  auto session = std::make_shared<file_transfer::Session>(send, file_transfer::Session::Progress{});
  bool cancelled;
  {
    std::lock_guard lock(state.file_transfer_list_mutex_);
    auto& info = state.file_transfer_list_[index];
    cancelled = info.status == SendStatus::Cancelled;
    if (!cancelled) {
      info.status = SendStatus::Sending;
      state.active_send_rows_.push_back(index);
      RefreshSendSummary(state, info, true);
    }
  }
  const auto name = file.file_path.filename().u8string();
  bool started = false;
  {
    std::lock_guard lock(sessions_mutex_);
    const auto closed = disconnected_.find(events.get());
    const bool disconnected = closed != disconnected_.end() &&
        (closed->second.count("") || closed->second.count(file.remote_id));
    if (!cancelled && !stopping_ && peer && events && events->IsActive() && !disconnected &&
        (!props || !props->closing_) && !file.remote_id.empty()) {
      started = session->Start(file.file_path, std::string(name.begin(), name.end()),
                               file_transfer::Session::Clock::now(), id);
      if (started) senders_.emplace(id, Sender{session, events, file.remote_id});
    }
  }
  auto progress = file_transfer::SendState{id, 0, 0,
      cancelled ? file_transfer::Status::Cancelled : file_transfer::Status::Failed};
  if (!started && (cancelled || file.requested_transfer.empty())) {
    // 即使没发首块，也要撤销接收端已预留的目录。
    const auto packet = EncodeFileCancel(id, 0);
    send(kFileStream, packet.data(), packet.size());
  }
  if (started) {
    auto last_rate_time = std::chrono::steady_clock::now();
    uint64_t last_rate_bytes = 0;
    uint64_t previous = UINT64_MAX;
    uint32_t local_rate_bps = 0;
    for (;;) {
      {
        std::lock_guard lock(state.file_transfer_list_mutex_);
        cancelled = state.file_transfer_list_[index].status == SendStatus::Cancelling;
      }
      if (cancelled) session->CancelSend();
      else if (stopping_ || !events->IsActive() || (props && props->closing_)) session->Cancel();
      const auto pumped = session->PumpBurst(16);
      progress = session->Snapshot();
      if (progress.status != file_transfer::Status::Sending) break;
      const auto now = std::chrono::steady_clock::now();
      const auto elapsed = now - last_rate_time;
      const bool rate_due = elapsed >= kSendRateSampleInterval;
      if (rate_due) {
        const auto bytes = progress.acknowledged - last_rate_bytes;
        const double seconds = std::chrono::duration<double>(elapsed).count();
        const auto rate = static_cast<double>(bytes) * 8.0 / seconds;
        local_rate_bps = static_cast<uint32_t>((std::min)(rate,
            static_cast<double>((std::numeric_limits<uint32_t>::max)())));
        last_rate_bytes = progress.acknowledged;
        last_rate_time = now;
      }
      if (progress.acknowledged != previous || rate_due) {
        std::lock_guard lock(state.file_transfer_list_mutex_);
        auto& info = state.file_transfer_list_[index];
        info.sent_bytes = progress.acknowledged;
        info.file_size = progress.total;
        if (info.status == SendStatus::Sending) info.rate_bps = local_rate_bps;
        RefreshSendSummary(state, info, progress.acknowledged != previous);
        previous = progress.acknowledged;
      }
      if (!pumped) {
        std::unique_lock lock(wake_mutex_);
        wake_.wait_for(lock, std::chrono::milliseconds(5));
      }
    }
    std::lock_guard lock(sessions_mutex_);
    senders_.erase(id);
  }
  {
    std::lock_guard lock(state.file_transfer_list_mutex_);
    auto& info = state.file_transfer_list_[index];
    if (started) {
      info.file_size = progress.total;
      info.sent_bytes = progress.acknowledged;
    }
    if (progress.status == file_transfer::Status::Completed) info.status = SendStatus::Completed;
    else if (progress.status == file_transfer::Status::Cancelled ||
             info.status == SendStatus::Cancelled || info.status == SendStatus::Cancelling)
      info.status = SendStatus::Cancelled;
    else info.status = SendStatus::Failed;
    info.rate_bps = 0;
    std::erase(state.active_send_rows_, index);
    RefreshSendSummary(state, info, false);
  }
  if (progress.status != file_transfer::Status::Completed &&
      !file.requested_transfer.empty() && events && events->IsActive()) {
    SendBrowser(file.remote_id, {{"type", "file_browser"}, {"version", 1}, {"op", "file_result"},
        {"id", id}, {"file_id", id}, {"transfer_id", file.requested_transfer},
        {"status", cancelled || progress.status == file_transfer::Status::Cancelled ? "cancelled" : "failed"}},
        events.get());
  }
  {
    std::lock_guard lock(state.file_queue_mutex_);
    if (--state.active_send_count_ == 0 && state.file_send_queue_.empty()) {
      state.file_sending_ = false;
      state.file_transfer_window_visible_ = progress.status == file_transfer::Status::Completed;
    }
  }
  ProcessQueue(props);
}

bool FileTransferManager::CancelSend(uint32_t file_id) {
  using Status = FileTransferState::FileTransferStatus;
  const auto cancel = [file_id](FileTransferState& state) {
    std::lock_guard lock(state.file_transfer_list_mutex_);
    for (auto& info : state.file_transfer_list_) {
      if (info.file_id != file_id || info.receiving) continue;
      if (info.status != Status::Queued && info.status != Status::Sending) return false;
      const bool sending = info.status == Status::Sending;
      info.status = sending ? Status::Cancelling : Status::Cancelled;
      info.rate_bps = 0;
      if (sending) RefreshSendSummary(state, info, false);
      return true;
    }
    return false;
  };
  bool cancelled = cancel(global_state_);
  if (!cancelled) {
    std::shared_lock lock(owner_.remote_sessions_mutex_);
    for (const auto& [_, props] : owner_.remote_sessions_) {
      if (props && cancel(props->file_transfer_)) { cancelled = true; break; }
    }
  }
  if (cancelled) wake_.notify_all();
  return cancelled;
}

void FileTransferManager::HandleAck(const char* data, size_t size,
    PeerEventHandler* handler, const std::string& remote) {
  FileTransferAck ack{};
  if (!DecodeFileTransferAck(data, size, &ack)) return;
  std::shared_ptr<file_transfer::Session> session;
  {
    std::lock_guard lock(sessions_mutex_);
    const auto it = senders_.find(ack.file_id);
    if (it == senders_.end() || it->second.handler.get() != handler || it->second.remote != remote) return;
    session = it->second.session;
  }
  session->Ack(data, size);
  wake_.notify_all();
}

void FileTransferManager::UpdateReceiveProgress(
    const file_transfer::ReceiveState& progress,
    std::unordered_map<uint32_t, size_t>& notifications,
    const std::string& remote_id) {
  using Status = FileTransferState::FileTransferStatus;
  std::lock_guard lock(received_state_.file_transfer_list_mutex_);
  auto& files = received_state_.file_transfer_list_;
  auto found = notifications.find(progress.id);
  if (found == notifications.end()) {
    const auto reservation = reserved_rows_.find({remote_id, progress.id});
    if (reservation != reserved_rows_.end()) {
      found = notifications.emplace(progress.id, reservation->second).first;
      reserved_rows_.erase(reservation);
    }
  }
  if (found == notifications.end()) {
    FileTransferState::FileTransferInfo info;
    // Wire IDs can collide between peers or with outgoing transfers. Give each
    // reception a local notification identity from the same allocator as sends.
    info.file_id = file_transfer::Session::NextFileId();
    info.remote_id = remote_id;
    info.receiving = true;
    info.notify_locally = legacy_downloads_.erase({remote_id, progress.id}) != 0;
    info.wire_file_id = progress.id;
    found = notifications.emplace(progress.id, files.size()).first;
    files.push_back(std::move(info));
  }
  auto& info = files[found->second];
  receive_rate_samples_.try_emplace(info.file_id,
      ReceiveRateSample{std::chrono::steady_clock::now(), 0});
  if (!progress.name.empty()) info.file_name = progress.name;
  if (progress.total || !info.file_size) info.file_size = progress.total;
  info.sent_bytes = progress.received;
  switch (progress.status) {
    case file_transfer::ReceiveStatus::Receiving: info.status = Status::Receiving; break;
    case file_transfer::ReceiveStatus::Completed: info.status = Status::Completed; break;
    case file_transfer::ReceiveStatus::Failed: info.status = Status::Failed; break;
    case file_transfer::ReceiveStatus::Cancelled: info.status = Status::Cancelled; break;
  }
  if (info.status != Status::Receiving) {
    info.rate_bps = 0;
    receive_rate_samples_.erase(info.file_id);
    notifications.erase(found);
  }
}

std::shared_ptr<FileReceiver> FileTransferManager::ReceiverFor(
    PeerEventHandler* handler, const std::string& remote) {
  const auto props = owner_.FindRemoteSession(remote);
  MiniRtcPeerPtr* peer;
  std::shared_ptr<PeerEventHandler> events;
  {
    std::shared_lock lock(owner_.remote_sessions_mutex_);
    peer = props ? props->peer_ : owner_.peer_;
    events = props ? props->peer_events_ : owner_.peer_events_;
  }
  if (!props && remote.rfind("lan/", 0) == 0) {
    events = owner_.ControllerEvents(remote);
    peer = events ? events->DirectPeer() : nullptr;
  }
  if (!peer || !events || events.get() != handler || (props && props->closing_)) return {};
  std::shared_ptr<FileReceiver> receiver;
  std::filesystem::path default_directory;
  {
    std::lock_guard lock(sessions_mutex_);
    const auto closed = disconnected_.find(handler);
    if (stopping_ || (closed != disconnected_.end() &&
        (closed->second.count("") || closed->second.count(remote)))) return {};
    auto& entry = receivers_[handler][remote];
    if (!entry.session) {
      entry.session = std::make_shared<FileReceiver>(); entry.handler = events;
      entry.default_directory = entry.session->OutputDir();
      // The transfer engine serializes progress callbacks for this receiver.
      entry.session->SetOnReceiveProgress(
          [this, remote, notifications = std::unordered_map<uint32_t, size_t>{}]
          (const file_transfer::ReceiveState& progress) mutable {
            UpdateReceiveProgress(progress, notifications, remote);
          });
      entry.session->SetOnSendAck([this, peer, events, remote, props](const FileTransferAck& ack) {
        if (!props && !owner_.IsAuthorizedController(remote)) return -1;
        auto callback = events->EnterCallback();
        if (!callback || !events->DataAllowed()) return -1;
        const auto bytes = EncodeFileTransferAck(ack);
        const auto wire_id = events->WireId(remote);
        return PeerSendReliableDataFrameToPeer(
            peer, bytes.data(), bytes.size(), kFileFeedbackStream,
            wire_id.data(), wire_id.size());
      });
    }
    receiver = entry.session;
    default_directory = entry.default_directory;
  }
  const auto configured = owner_.config_center_->GetFileTransferSavePath();
  receiver->SetOutputDir(configured.empty() ? default_directory : PathFromUtf8(configured));
  return receiver;
}

void FileTransferManager::Receive(const char* data, size_t size,
    PeerEventHandler* handler, const std::string& remote) {
  if (auto receiver = ReceiverFor(handler, remote)) receiver->OnData(data, size);
}

void FileTransferManager::Connected(PeerEventHandler* handler, const std::string& remote) {
  std::lock_guard lock(sessions_mutex_);
  if (remote.empty()) disconnected_.erase(handler);
  else if (const auto it = disconnected_.find(handler); it != disconnected_.end()) {
    it->second.erase(remote);
    if (it->second.empty()) disconnected_.erase(it);
  }
}

void FileTransferManager::Cancel(PeerEventHandler* handler, const std::string& remote) {
  {
    std::lock_guard lock(browser_mutex_);
    for (auto it = browser_peers_.begin(); it != browser_peers_.end();) {
      if (it->second.get() == handler && (remote.empty() || it->first == remote)) {
        DisconnectBrowser(it->first);
        it = browser_peers_.erase(it);
      } else ++it;
    }
  }
  std::lock_guard lock(sessions_mutex_);
  disconnected_[handler].insert(remote);
  for (auto& [id, sender] : senders_)
    if (sender.handler.get() == handler && (remote.empty() || sender.remote == remote)) sender.session->Cancel();
  const auto it = receivers_.find(handler);
  if (it != receivers_.end()) {
    for (auto entry = it->second.begin(); entry != it->second.end();) {
      if (remote.empty() || entry->first == remote) {
        entry->second.session->Cancel(); entry = it->second.erase(entry);
      } else ++entry;
    }
    if (it->second.empty()) receivers_.erase(it);
  }
  wake_.notify_all();
}

void FileTransferManager::ArchiveSession(const std::shared_ptr<RemoteSession>& session) {
  using Status = FileTransferState::FileTransferStatus;
  auto& state = session->file_transfer_;
  std::scoped_lock lock(state.file_transfer_list_mutex_, received_state_.file_transfer_list_mutex_);
  for (const auto& file : state.file_transfer_list_) {
    if (!file.parent_id) continue;
    auto& saved = archived_uploads_[file.file_id];
    saved = file;
    if (saved.status != Status::Completed && saved.status != Status::Cancelled) saved.status = Status::Failed;
    saved.rate_bps = 0;
  }
}

void FileTransferManager::Poll() {
  std::vector<std::shared_ptr<FileReceiver>> receivers;
  {
    std::lock_guard lock(sessions_mutex_);
    for (const auto& [handler, peers] : receivers_)
      for (const auto& [remote, receiver] : peers) receivers.push_back(receiver.session);
  }
  for (const auto& receiver : receivers) receiver->Poll();
  const auto now = std::chrono::steady_clock::now();
  std::lock_guard lock(received_state_.file_transfer_list_mutex_);
  for (auto& info : received_state_.file_transfer_list_) {
    const auto sample = receive_rate_samples_.find(info.file_id);
    if (sample == receive_rate_samples_.end()) continue;
    const auto elapsed = now - sample->second.updated;
    if (elapsed < std::chrono::seconds(1)) continue;
    const double seconds = std::chrono::duration<double>(elapsed).count();
    const auto bytes = info.sent_bytes >= sample->second.bytes
        ? info.sent_bytes - sample->second.bytes : 0;
    info.rate_bps = static_cast<uint32_t>((std::min)(bytes * 8.0 / seconds,
        static_cast<double>((std::numeric_limits<uint32_t>::max)())));
    sample->second = {now, info.sent_bytes};
  }
}

// Called with browser_mutex_ held, before the peer binding is removed or replaced.
void FileTransferManager::DisconnectBrowser(const std::string& remote) {
  browser_.Disconnect(remote);
  browser_opened_.erase(remote);
  browser_supported_.erase(remote);
  std::lock_guard lock(received_state_.file_transfer_list_mutex_);
  for (auto& [_, task] : batches_) {
    if (task.remote_id != remote) continue;
    task.batch->disconnected = true;
    if (!task.batch->queued) {
      task.batch->queued = true;
      task.batch->error = "disconnected";
    }
  }
  std::erase_if(legacy_downloads_, [&](const auto& file) { return file.first == remote; });
  std::erase_if(reserved_rows_, [&](const auto& entry) {
    if (entry.first.first != remote) return false;
    auto& info = received_state_.file_transfer_list_[entry.second];
    if (info.status == FileTransferState::FileTransferStatus::Queued)
      info.status = FileTransferState::FileTransferStatus::Failed;
    return true;
  });
}

void FileTransferManager::SetBrowserSupport(PeerEventHandler* handler,
    const std::string& remote, bool supported) {
  const auto props = owner_.FindRemoteSession(remote);
  const auto events = props ? props->peer_events_ : owner_.ControllerEvents(remote);
  if (!events || events.get() != handler || !events->DataAllowed()) return;
  std::lock_guard lock(browser_mutex_);
  if (const auto previous = browser_peers_.find(remote);
      previous != browser_peers_.end() && previous->second != events) {
    DisconnectBrowser(remote);
  }
  browser_peers_[remote] = events;
  if (supported) browser_supported_.insert(remote);
  else browser_supported_.erase(remote);
}

bool FileTransferManager::BrowserSupported(const std::string& remote) {
  std::lock_guard lock(browser_mutex_);
  return browser_supported_.count(remote) != 0;
}

bool FileTransferManager::OpenBrowser(const std::string& remote) {
  auto props = owner_.FindRemoteSession(remote);
  auto events = props ? props->peer_events_ : owner_.ControllerEvents(remote);
  if (!events || !events->DataAllowed() || owner_.unattended_host_ ||
      (props ? props->closing_ || !props->connection_established_
             : !owner_.IsAuthorizedController(remote))) return false;
  std::lock_guard lock(browser_mutex_);
  if (const auto previous = browser_peers_.find(remote);
      previous != browser_peers_.end() && previous->second != events) {
    DisconnectBrowser(remote);
  }
  browser_peers_[remote] = events;
  // Opening the legacy file picker authorizes a send, not disk browsing.
  if (browser_supported_.count(remote)) browser_opened_.insert(remote);
  return true;
}

std::string FileTransferManager::BeginBatch(const std::string& remote,
    const std::vector<std::string>& paths, bool download) {
  FileTransferState::FileTransferInfo task;
  task.remote_id = remote;
  task.receiving = download;
  task.file_id = file_transfer::Session::NextFileId();
  task.batch.emplace();
  if (!paths.empty()) {
    const auto& path = paths.front();
    const bool windows = path.starts_with("\\\\") || (path.size() > 1 && path[1] == ':');
    const auto slash = path.find_last_of(windows ? "/\\" : "/");
    task.file_name = path.substr(slash == std::string::npos ? 0 : slash + 1);
    if (paths.size() > 1) task.file_name += " +" + std::to_string(paths.size() - 1);
  }
  // Both peers can start their first copy simultaneously with the same local file ID.
  static const auto prefix = [] {
    std::random_device random;
    return std::to_string(random()) + "-" + std::to_string(random()) + "-";
  }();
  const auto key = prefix + std::to_string(task.file_id);
  std::lock_guard lock(received_state_.file_transfer_list_mutex_);
  batches_.emplace(key, std::move(task));
  return key;
}

bool FileTransferManager::Copy(const std::string& remote, const std::vector<std::string>& paths,
    const std::string& destination, bool download) {
  if (paths.empty()) return false;
  const auto key = BeginBatch(remote, paths, download);
  if (browser_.Copy(remote, paths, destination, download, key)) return true;
  ObserveTransfer(remote, {{"transfer_id", key}, {"ok", false}, {"error", "busy"}});
  return false;
}



void FileTransferManager::ObserveTransfer(const std::string& remote, const FileBrowser::Json& message) {
  const auto key = message.find("transfer_id");
  if (key == message.end() || !key->is_string()) return;
  const auto& token = key->get_ref<const std::string&>();
  const auto slash = token.find('/');
  const auto op = message.value("op", FileBrowser::Json{});
  std::lock_guard lock(received_state_.file_transfer_list_mutex_);
  auto batch = batches_.find(token.substr(0, slash));
  if (batch == batches_.end() || batch->second.remote_id != remote) return;
  auto& task = batch->second;
  auto& summary = *task.batch;
  if (summary.disconnected) return;

  if (op == "batches") {
    const size_t count = message.at("count").get<size_t>();
    if (task.receiving && count > 1 && count <= kMaxTransferTopLevelPaths)
      summary.expected_batches = count;
    return;
  }

  size_t sub_index = 0;
  if (slash != std::string::npos) {
    if (!task.receiving) return;
    const char* first = token.data() + slash + 1;
    const char* last = token.data() + token.size();
    const auto result = std::from_chars(first, last, sub_index);
    if (result.ec != std::errc{} || result.ptr != last || sub_index >= summary.expected_batches ||
        (last - first > 1 && *first == '0')) return;
  }

  if (op == "notice" && !task.receiving) return;
  if (op == "prepare" && task.receiving && !message.contains("file_count")) {
    // 对端回显编号但未发送清单时，按实际收到的单个文件展示。
    summary.legacy = true;
    for (const auto& item : message.at("items")) {
      if (const auto wire = item.at("file_id").get<uint32_t>()) legacy_downloads_.emplace(remote, wire);
    }
    return;
  }
  if (op == "legacy" || summary.legacy) {
    batches_.erase(batch);
    return;
  }

  if (op == "plan" || op == "prepare") {
    if ((op == "prepare") != task.receiving) return;
    const auto count = message.find("file_count");
    const auto total = message.find("total_bytes");
    if (count == message.end() || !count->is_number_unsigned() || *count > kMaxTransferFiles ||
        total == message.end() || !total->is_number_unsigned()) return;
    summary.scanned = true;
    summary.sub_batch_totals.insert_or_assign(token,
        std::pair{count->get<size_t>(), total->get<uint64_t>()});
    summary.files = 0;
    task.file_size = 0;
    for (const auto& [_, totals] : summary.sub_batch_totals) {
      summary.files += totals.first;
      task.file_size += totals.second;
    }
    if (op == "plan") return;

    auto& files = received_state_.file_transfer_list_;
    for (const auto& item : message.at("items")) {
      const auto wire = item.at("file_id").get<uint32_t>();
      if (!wire || !batch_receive_rows_.try_emplace({token, wire}, files.size()).second) continue;
      FileTransferState::FileTransferInfo info;
      info.receiving = true;
      info.notify_locally = false;
      info.remote_id = remote;
      info.parent_id = task.file_id;
      info.file_id = file_transfer::Session::NextFileId();
      info.wire_file_id = wire;
      if (const auto name = item.find("name"); name != item.end() && name->is_string())
        info.file_name = name->get<std::string>();
      if (const auto size = item.find("size"); size != item.end() && size->is_number_unsigned())
        info.file_size = size->get<uint64_t>();
      reserved_rows_[{remote, wire}] = files.size();
      files.push_back(std::move(info));
    }
    return;
  }

  if (op == "enqueue_failed" && !task.receiving) {
    const auto id = message.at("file_id").get<uint32_t>();
    auto& file = archived_uploads_[id];
    file.file_id = id;
    file.file_name = message.at("name").get<std::string>();
    file.file_size = message.at("size").get<uint64_t>();
    file.remote_id = remote;
    file.parent_id = task.file_id;
    file.status = FileTransferState::FileTransferStatus::Failed;
    return;
  }

  const bool failed = message.value("ok", FileBrowser::Json{}) == false;
  if (failed && summary.error.empty()) {
    const auto error = message.find("error");
    summary.error = error != message.end() && error->is_string()
        ? error->get<std::string>() : "unknown";
  }
  if (!failed && message.value("message", FileBrowser::Json{}) != "queued") return;
  if (slash != std::string::npos) {
    // 仅本地请求失败才会停止提交后续分片，前面已受理的分片仍等待自己的通知。
    if (op == "request_failed") summary.expected_batches = sub_index + 1;
    summary.queued_sub_batches.insert(token);
    summary.queued_batches = summary.queued_sub_batches.size();
    summary.queued = summary.queued_batches >= summary.expected_batches;
  } else if (summary.expected_batches == 1) {
    summary.queued = true;
  }
}

std::vector<FileTransferManager::FileTransferState::FileTransferInfo>
FileTransferManager::TransferTasks(const std::string& remote) {
  using Status = FileTransferState::FileTransferStatus;
  auto files = BrowserTransfers(remote);
  std::set<uint32_t> present;
  for (const auto& file : files) if (file.parent_id && !file.receiving) present.insert(file.file_id);
  std::map<uint32_t, FileTransferState::FileTransferInfo> groups;
  {
    std::lock_guard lock(received_state_.file_transfer_list_mutex_);
    for (const auto& [id, file] : archived_uploads_)
      if ((remote.empty() || file.remote_id == remote) && !present.count(id)) files.push_back(file);
    for (const auto& [_, batch] : batches_)
      if (!batch.batch->legacy && (remote.empty() || batch.remote_id == remote))
        groups.emplace(batch.file_id, batch);
  }
  std::map<uint32_t, size_t> observed;
  for (const auto& file : files) {
    const auto found = groups.find(file.parent_id);
    if (found == groups.end()) continue;
    auto& group = found->second;
    auto& progress = *group.batch;
    ++observed[file.parent_id];
    if (!progress.scanned) group.file_size += file.file_size;
    group.sent_bytes += file.sent_bytes;
    group.rate_bps = static_cast<uint32_t>(std::min<uint64_t>(UINT32_MAX,
        uint64_t(group.rate_bps) + file.rate_bps));
    progress.completed += file.status == Status::Completed;
    progress.failed += file.status == Status::Failed;
    progress.cancelled += file.status == Status::Cancelled;
  }
  for (auto& [id, group] : groups) {
    auto& progress = *group.batch;
    const auto count = observed[id];
    progress.files = std::max(progress.files, count);
    const auto finished = progress.completed + progress.failed + progress.cancelled;
    if (progress.disconnected && count < progress.files && progress.error.empty())
      progress.error = "disconnected";
    if (progress.queued && finished == count &&
        (finished == progress.files || !progress.error.empty())) {
      progress.failed += progress.files - count;
      group.status = !progress.error.empty() || progress.failed ? Status::Failed
          : progress.cancelled ? Status::Cancelled : Status::Completed;
    } else if (progress.scanned || count) group.status = group.receiving ? Status::Receiving : Status::Sending;
    files.push_back(std::move(group));
  }
  return files;
}

void FileTransferManager::CancelBrowserTransfer(const std::string& remote, uint32_t file_id) {
  for (const auto& info : BrowserTransfers(remote)) {
    if (info.file_id != file_id) continue;
    if (info.receiving) browser_.CancelTransfer(remote, info.wire_file_id);
    else CancelSend(file_id);
    return;
  }
}

bool FileTransferManager::BrowserConnected(const std::string& remote) {
  auto props = owner_.FindRemoteSession(remote);
  auto events = props ? props->peer_events_ : owner_.ControllerEvents(remote);
  if (!events || !events->DataAllowed() || owner_.unattended_host_ ||
      (props ? props->closing_ || !props->connection_established_
             : !owner_.IsAuthorizedController(remote))) return false;
  std::lock_guard lock(browser_mutex_);
  const auto it = browser_peers_.find(remote);
  return it != browser_peers_.end() && it->second == events;
}

bool FileTransferManager::SendBrowser(const std::string& remote, const FileBrowser::Json& message,
    PeerEventHandler* expected) {
  const auto data = message.dump(-1, ' ', false, FileBrowser::Json::error_handler_t::replace);
  return data.size() <= 60000 && SendBrowserFrame(remote, data.data(), data.size(),
      owner_.control_data_label_, expected);
}

bool FileTransferManager::SendBrowserFrame(const std::string& remote, const char* data, size_t size,
    const std::string& label, PeerEventHandler* expected) {
  if (!BrowserConnected(remote)) return false;
  auto props = owner_.FindRemoteSession(remote);
  std::shared_ptr<PeerEventHandler> events;
  {
    std::lock_guard lock(browser_mutex_);
    const auto found = browser_peers_.find(remote);
    if (found == browser_peers_.end()) return false;
    events = found->second;
  }
  if (!events || (expected && expected != events.get())) return false;
  auto callback = events->EnterCallback();
  if (!callback || !events->DataAllowed()) return false;
  MiniRtcPeerPtr* peer = events->IsDirect() ? events->DirectPeer() : props ? props->peer_ : owner_.peer_;
  if (!peer) return false;
  const auto wire_id = events->WireId(remote);
  return PeerSendReliableDataFrameToPeer(peer, data, size, label.c_str(), wire_id.data(), wire_id.size()) == 0;
}

void FileTransferManager::FinishRemoteFile(PeerEventHandler* handler, const std::string& remote,
    const FileBrowser::Json& message) {
  using Status = FileTransferState::FileTransferStatus;
  const auto key = message.find("transfer_id");
  const auto wire = message.find("file_id");
  const auto status = message.value("status", FileBrowser::Json{});
  if (key == message.end() || !key->is_string() || wire == message.end() ||
      !wire->is_number_unsigned() || *wire > UINT32_MAX || *wire == 0 ||
      (status != "failed" && status != "cancelled")) return;
  const auto id = wire->get<uint32_t>();
  size_t row;
  {
    std::lock_guard lock(received_state_.file_transfer_list_mutex_);
    const auto& token = key->get_ref<const std::string&>();
    const auto batch = batches_.find(token.substr(0, token.find('/')));
    if (batch == batches_.end() || !batch->second.receiving || batch->second.remote_id != remote) return;
    const auto found = batch_receive_rows_.find({token, id});
    if (found == batch_receive_rows_.end()) return;
    row = found->second;
    const auto current = received_state_.file_transfer_list_[row].status;
    if (current == Status::Completed || current == Status::Failed || current == Status::Cancelled) return;
  }
  // Cancelling the reserved receiver also removes any partially written file.
  // Its synchronous progress callback acquires the receive list lock.
  if (auto receiver = ReceiverFor(handler, remote)) receiver->CancelReceive(id);
  std::lock_guard lock(received_state_.file_transfer_list_mutex_);
  auto& file = received_state_.file_transfer_list_[row];
  if (file.status != Status::Completed) {
    file.status = status == "cancelled" ? Status::Cancelled : Status::Failed;
    file.rate_bps = 0;
  }
}

bool FileTransferManager::HandleBrowser(const char* data, size_t size,
    PeerEventHandler* handler, const std::string& remote) {
  if (!data || size > 60000 || std::string_view(data, size).find("file_browser") == std::string_view::npos)
    return false;
  auto message = FileBrowser::Json::parse(data, data + size, nullptr, false);
  if (!message.is_object() || message.value("type", FileBrowser::Json{}) != "file_browser") return false;
  auto props = owner_.FindRemoteSession(remote);
  auto events = props ? props->peer_events_ : owner_.ControllerEvents(remote);
  if (owner_.unattended_host_ || !events || events.get() != handler || !events->DataAllowed() ||
      (props ? props->closing_ || !props->connection_established_
             : !owner_.IsAuthorizedController(remote))) return true;
  bool opened;
  {
    std::lock_guard lock(browser_mutex_);
    const auto previous = browser_peers_.find(remote);
    if (previous != browser_peers_.end() && previous->second != events) DisconnectBrowser(remote);
    browser_peers_[remote] = events;
    if (message.value("op", FileBrowser::Json{}) == "presentation") {
      // Older browser builds synchronized window visibility. Ignore that
      // optional event: progress now belongs exclusively to the local sender.
      return true;
    }
    opened = browser_opened_.count(remote);
  }
  // A controlled computer cannot browse the controller's disk until that
  // controller explicitly opens this peer's file manager in this connection.
  const auto op = message.value("op", FileBrowser::Json{});
  if (props && !opened && op != "reply") {
    if (message.contains("id")) SendBrowser(remote,
        {{"op", "reply"}, {"id", message["id"]}, {"type", "file_browser"},
         {"version", 1}, {"ok", false}, {"error", "browser_not_open"}});
    return true;
  }
  if (op == "file_result") FinishRemoteFile(handler, remote, message);
  else browser_.Handle(remote, std::move(message));
  return true;
}

std::vector<FileTransferManager::FileTransferState::FileTransferInfo>
FileTransferManager::BrowserTransfers(const std::string& remote) {
  std::vector<FileTransferState::FileTransferInfo> result;
  const auto collect = [&](auto& state) {
    std::lock_guard lock(state.file_transfer_list_mutex_);
    for (const auto& info : state.file_transfer_list_)
      if (remote.empty() || info.remote_id == remote) result.push_back(info);
  };
  collect(global_state_); collect(received_state_);
  if (remote.empty()) {
    std::shared_lock lock(owner_.remote_sessions_mutex_);
    for (const auto& [_, props] : owner_.remote_sessions_)
      if (props) collect(props->file_transfer_);
  } else if (auto props = owner_.FindRemoteSession(remote)) {
    collect(props->file_transfer_);
  }
  return result;
}

bool FileTransferManager::HasActiveTransfersForPeer(const std::string& remote) {
  if (browser_.HasCopyPreparation(remote)) return true;
  {
    std::lock_guard lock(received_state_.file_transfer_list_mutex_);
    for (const auto& [_, group] : batches_)
      if (group.remote_id == remote && !group.batch->disconnected && !group.batch->queued)
        return true;
  }
  using Status = FileTransferState::FileTransferStatus;
  const auto has_active = [&](FileTransferState& state) {
    std::lock_guard lock(state.file_transfer_list_mutex_);
    return std::any_of(state.file_transfer_list_.rbegin(), state.file_transfer_list_.rend(),
        [&](const auto& info) {
          return info.remote_id == remote &&
              (info.status == Status::Queued || info.status == Status::Sending ||
               info.status == Status::Receiving || info.status == Status::Cancelling);
        });
  };
  const auto props = owner_.FindRemoteSession(remote);
  if (props) {
    auto& state = props->file_transfer_;
    std::lock_guard lock(state.file_queue_mutex_);
    // 列表的取消状态可能先于取消包送达，仍需保留连接直到队列和工作线程收尾。
    if (state.active_send_count_.load() || !state.file_send_queue_.empty()) return true;
  }
  if (has_active(global_state_) || has_active(received_state_)) return true;
  const auto events = props ? props->peer_events_ : owner_.ControllerEvents(remote);
  if (!events) return false;
  std::shared_ptr<FileReceiver> receiver;
  {
    std::lock_guard lock(sessions_mutex_);
    const auto peers = receivers_.find(events.get());
    if (peers == receivers_.end()) return false;
    const auto found = peers->second.find(remote);
    if (found == peers->second.end()) return false;
    receiver = found->second.session;
  }
  return receiver && receiver->HasPendingReceive();
}

}  // namespace crossdesk
