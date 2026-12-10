#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>

namespace crossdesk {

// 每个管道端独立编号。断开时立即撤销当前代次，重连不复用旧编号。
class LocalHostAttachment {
 public:
  void Attach() { current_ = ++next_; }
  void Detach() { current_ = 0; }
  uint64_t Current() const { return current_.load(); }

  static bool Matches(uint64_t expected, uint64_t actual) {
    return expected != 0 && expected == actual;
  }

  // 在收件和附着共用的锁内提交，防止排空批次后遗漏新消息或断开。
  template <typename Inbox, typename Commit>
  bool CommitIfDrained(uint64_t expected, std::mutex& mutex, const Inbox& incoming,
                       Commit commit) const {
    std::lock_guard lock(mutex);
    if (!Matches(expected, Current()) || !incoming.empty()) return false;
    commit();
    return true;
  }

 private:
  uint64_t next_ = 0;  // 仅在管道队列互斥锁内更新。
  std::atomic<uint64_t> current_{0};
};

}  // namespace crossdesk
