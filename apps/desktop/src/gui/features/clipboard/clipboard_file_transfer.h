/*
 * @Author: DI JUNKUN
 * @Date: 2026-11-16
 * Copyright (c) 2026 by DI JUNKUN, All Rights Reserved.
 */

#ifndef _CLIPBOARD_FILE_TRANSFER_H_
#define _CLIPBOARD_FILE_TRANSFER_H_

#include <file_transfer_core.h>
#include "clipboard_file_promise.h"
#include <condition_variable>
#include <deque>
#include <memory>
#include <thread>
#include <vector>

namespace crossdesk {

// One negotiated desktop connection. Disk IO and transfer pumping never run
// on the SDL or transport callback threads. Paths are never accepted from peers.
class ClipboardFileTransfer {
 public:
  using Files = ClipboardFilePromise::Files;
  using Send = std::function<bool(const std::string&)>;
  using Begin = std::function<std::optional<uint64_t>()>;
  using Offer = std::function<void(std::shared_ptr<ClipboardFilePromise>, uint64_t, uint32_t)>;
  using Progress = std::function<void(uint32_t, const std::string&, uint64_t, uint64_t,
                                     file_transfer::Status)>;
  struct ReceiveProgress {
    uint32_t token = 0;
    size_t files = 0, completed_files = 0;
    uint64_t total = 0, received = 0;
    std::string name;
    file_transfer::ReceiveStatus status = file_transfer::ReceiveStatus::Receiving;
  };
  using OnReceiveProgress = std::function<void(const ReceiveProgress&)>;
  using CanPaste = std::function<bool()>;
  ClipboardFileTransfer(Send send, Begin begin, Offer offer, Progress progress = {},
                        OnReceiveProgress receive_progress = {}, CanPaste can_paste = {});
  ~ClipboardFileTransfer();
  void Copy(std::vector<std::string> paths);
  void Receive(const char* data, size_t size);
  bool Paste(uint32_t token);
  void SetSyncEnabled(bool enabled);
  void CancelReceive(uint32_t token);
  void Revoke(uint32_t token, ClipboardFilePromise& offer);
  bool Current(uint32_t token) const { return current_receive_token_.load() == token; }
  bool CanUseOffer(uint32_t token) const;
  void Stop();

 private:
  struct Item {
    uint32_t id;
    std::string path, name;
    uint64_t size;
    file_transfer::Status status = file_transfer::Status::Idle;
  };
  void Run();
  void StartCopy(const std::vector<std::string>& paths);
  void Handle(const std::string& packet, uint64_t generation);
  bool SendPacket(uint8_t type, uint32_t token, const char* data = nullptr, size_t size = 0);
  bool CanSubmitLocked() const;
  void ResetIncoming();
  void ResetOutgoing(file_transfer::Status status = file_transfer::Status::Cancelled);
  void ReportOutgoing();
  void StartNext();
  void StartReceive(uint32_t token);
  void FinishApplied();
  void FinishReceive(file_transfer::ReceiveStatus status);
  Send send_;
  Begin begin_;
  Offer offer_;
  Progress progress_;
  OnReceiveProgress receive_progress_;
  CanPaste can_paste_;
  // 关闭和撤回等待已经进入提交区间的发包；提交锁先于队列锁。
  mutable std::mutex submission_mutex_;
  std::mutex mutex_, stop_mutex_;
  std::condition_variable wake_;
  bool stopping_ = false;
  // 修改开关和代数时同时持有两把锁。旧工作不能在重新开启后提交。
  bool sync_enabled_ = true;
  uint64_t generation_ = 0;
  bool revoke_files_ = false;
  std::weak_ptr<ClipboardFilePromise> current_offer_;
  size_t queued_bytes_ = 0;
  struct QueuedPacket {
    std::string bytes;
    uint64_t generation;
  };
  std::deque<QueuedPacket> packets_;
  std::deque<uint32_t> cancellations_;
  std::optional<std::vector<std::string>> copy_;
  uint32_t paste_ = 0;
  std::thread worker_;
  std::atomic<uint32_t> current_receive_token_{0};
  // Worker thread only below.
  uint64_t work_generation_ = 0;
  std::unique_ptr<file_transfer::Session> outgoing_, incoming_;
  std::vector<Item> items_;
  size_t next_ = 0;
  uint32_t send_token_ = 0, receive_token_ = 0, offered_send_token_ = 0;
  uint32_t latest_receive_token_ = 0, offered_token_ = 0;
  bool ready_ = false;
  bool applied_ = false;
  std::map<uint32_t, uint64_t> expected_;
  std::map<uint32_t, std::string> received_;
  std::map<uint32_t, uint64_t> received_bytes_;
  std::optional<ReceiveProgress> receiving_;
  std::vector<uint32_t> order_;
  uint32_t completed_id_ = 0;
  std::shared_ptr<Files> files_;
  std::shared_ptr<ClipboardFilePromise> offered_;
  std::chrono::steady_clock::time_point send_activity_, receive_activity_;
};

}  // namespace crossdesk

#endif
