#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <mutex>
#include <type_traits>

namespace crossdesk {

// 每个管道端独立编号。断开时立即撤销当前代次，重连不复用旧编号。
class LocalHostAttachment {
 public:
  void Attach() {
    // 保留原生端点和数据分流共用的全进程唯一代次。
    static std::atomic<uint64_t> next{
        static_cast<uint64_t>(std::chrono::system_clock::now().time_since_epoch().count())};
    current_ = ++next;
  }
  void Detach() { current_ = 0; }
  uint64_t Current() const { return current_.load(); }

  static bool Matches(uint64_t expected, uint64_t actual) {
    return expected != 0 && expected == actual;
  }

  // 在收件和附着共用的锁内提交，防止排空批次后遗漏新消息或断开。
  template <typename Inbox, typename Commit, typename Drained = std::true_type>
  bool CommitIfDrained(uint64_t expected, std::mutex& mutex, const Inbox& incoming,
                       Commit commit, Drained drained = {}) const {
    std::lock_guard lock(mutex);
    if (!Matches(expected, Current()) || !incoming.empty() || !drained()) return false;
    commit();
    return true;
  }

 private:
  std::atomic<uint64_t> current_{0};
};

}  // namespace crossdesk
