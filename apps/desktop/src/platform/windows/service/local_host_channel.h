/*
 * @Author: DI JUNKUN
 * @Date: 2026-11-09
 * Copyright (c) 2026 by DI JUNKUN, All Rights Reserved.
 */

#ifndef _LOCAL_HOST_CHANNEL_H_
#define _LOCAL_HOST_CHANNEL_H_

#include <windows.h>
#include <nlohmann/json.hpp>

#include "local_host_attachment.h"

#include <atomic>
#include <condition_variable>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <thread>
#include <string>
#include <vector>

namespace crossdesk {

// 只有空缓冲区正在等待下一次异步读取时才公布句柄，受通道收件锁保护。
struct LocalHostControlRead {
  HANDLE pipe = nullptr;
  HANDLE completion = nullptr;
  OVERLAPPED* pending = nullptr;

  bool operator()() const {
    if (!pipe || !completion) return false;
    if (pending) {
      // 写入可直接交给挂起的读，早于完成事件置位。只有撤读胜出才能判空；
      // 若读已取得数据，交给管道线程解包，下次再裁决。收件锁阻止它重挂读。
      DWORD count = 0;
      if (!CancelIoEx(pipe, pending) || GetOverlappedResult(pipe, pending, &count, TRUE) ||
          GetLastError() != ERROR_OPERATION_ABORTED) return false;
    } else if (WaitForSingleObject(completion, 0) != WAIT_TIMEOUT) {
      return false;
    }
    DWORD available = 0;
    return PeekNamedPipe(pipe, nullptr, 0, nullptr, &available, nullptr) && !available;
  }
};

// Authenticated, local-only link between the persistent SYSTEM host and the
// console user's GUI. Service-owned RTC sessions survive frontend detachment.
// Application messages are consumed on the application's main thread.
class LocalHostChannel {
 public:
  explicit LocalHostChannel(bool server);
  ~LocalHostChannel();
  bool Connected() const { return Attachment() != 0; }
  uint64_t Attachment() const { return attachment_.Current(); }
  uint64_t Generation() const { return Attachment(); }
  bool Send(const nlohmann::json& message, uint64_t expected_generation = 0);
  void EnableDataPipe(uint64_t attachment);
  void OpenDataPipe(uint64_t attachment);
  void ReportPayload(const std::string& id, uint64_t epoch, const char* owner);
  // Fail pending user-session operations and reconnect without closing RTC.
  void Reconnect(uint64_t expected_generation = 0);
  std::vector<nlohmann::json> Receive(uint64_t* generation = nullptr);
  bool HasPendingInput();
  // 只在同代控制收件箱排空时提交本地状态，音频和文件另走数据管道。
  template <typename Commit>
  bool WithDrainedInput(uint64_t expected_attachment, Commit commit) {
    return attachment_.CommitIfDrained(expected_attachment, mutex_, incoming_, commit, std::cref(control_read_));
  }

 private:
  void Start();
  void Run();
  bool Authenticate(HANDLE pipe, std::string& reason) const;
  struct Packet {
    std::vector<uint8_t> bytes;
    std::string session;
    size_t audio = 0, file = 0;
    uint64_t epoch = 0;
  };
  struct Totals { uint64_t audio_tx = 0, audio_rx = 0, file_tx = 0, file_rx = 0; };
  LocalHostChannel(bool server, uint64_t data_key, ULONG owner_pid);
  bool Queue(Packet packet, uint64_t expected_generation);
  static Packet Describe(const nlohmann::json& message);
  void Pump(HANDLE pipe);
  std::shared_ptr<LocalHostChannel> StartDataLocked();
  bool QueueIncoming(nlohmann::json message, size_t size);
  void SetConnected(bool connected);
  const bool server_;
  DWORD session_ = 0;
  const uint64_t lane_key_;
  const ULONG owner_pid_;
  ULONG peer_pid_ = 0;
  uint64_t data_key_ = 0;
  std::shared_ptr<LocalHostChannel> data_pipe_;
  HANDLE stop_ = nullptr, wake_ = nullptr;
  std::thread worker_;
  LocalHostAttachment attachment_;
  LocalHostControlRead control_read_;
  std::mutex mutex_;
  bool read_paused_ = false, send_audio_next_ = false, retired_ = false;
  std::condition_variable space_;
  std::deque<Packet> outgoing_, audio_;
  std::map<std::pair<std::string, uint64_t>, Totals> totals_;
  std::vector<nlohmann::json> incoming_;
  size_t outgoing_bytes_ = 0, incoming_bytes_ = 0;
};

}  // namespace crossdesk

#endif