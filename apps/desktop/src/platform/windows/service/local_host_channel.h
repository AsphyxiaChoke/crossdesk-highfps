/*
 * @Author: DI JUNKUN
 * @Date: 2026-11-09
 * Copyright (c) 2026 by DI JUNKUN, All Rights Reserved.
 */

#ifndef _LOCAL_HOST_CHANNEL_H_
#define _LOCAL_HOST_CHANNEL_H_

#include <windows.h>
#include <nlohmann/json.hpp>

#include <deque>
#include <mutex>
#include <thread>
#include <string>
#include <vector>

#include "local_host_attachment.h"

namespace crossdesk {

// Authenticated, local-only link between the persistent SYSTEM host and the
// console user's GUI. Losing this link never tears down a remote RTC session.
// Application messages are consumed on the application's main thread.
class LocalHostChannel {
 public:
  explicit LocalHostChannel(bool server);
  ~LocalHostChannel();
  struct ReceivedMessage {
    uint64_t attachment;
    nlohmann::json payload;
  };

  uint64_t Attachment() const { return attachment_.Current(); }
  bool Connected() const { return Attachment() != 0; }
  bool Send(const nlohmann::json& message);
  bool Send(const nlohmann::json& message, uint64_t attachment);
  // Fail pending user-session operations and reconnect without closing RTC.
  void Reconnect();
  void Reconnect(uint64_t attachment);
  std::vector<ReceivedMessage> Receive();
  bool HasPendingInput();
  // 裁决回调只提交本地状态，不探测桌面，也不再访问管道。
  template <typename Commit>
  bool WithDrainedInput(uint64_t expected_attachment, Commit commit) {
    return attachment_.CommitIfDrained(expected_attachment, mutex_, incoming_, commit);
  }

 private:
  void Run();
  bool Authenticate(HANDLE pipe, std::string& reason) const;
  bool Read(HANDLE pipe, HANDLE event, void* bytes, DWORD size);
  bool QueueIncoming(nlohmann::json message, size_t size);
  void SetConnected(bool connected);
  const bool server_;
  DWORD session_ = 0;
  HANDLE stop_ = nullptr;
  std::thread worker_;
  LocalHostAttachment attachment_;
  std::mutex mutex_;
  std::deque<std::vector<uint8_t>> outgoing_;
  std::vector<ReceivedMessage> incoming_;
  size_t outgoing_bytes_ = 0, incoming_bytes_ = 0;
};

}  // namespace crossdesk

#endif
