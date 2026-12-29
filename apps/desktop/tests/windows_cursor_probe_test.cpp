#include <chrono>
#include <cstdint>
#include <future>
#include <initializer_list>
#include <iostream>
#include <thread>
#include "../src/platform/windows/screen_capturer/cursor_return_policy.h"

int main() {
  using namespace crossdesk;
  // 未知平面保留 500 ms 宽限；软件光标立即退回；已知平面最多 3 帧或 50 ms。
  CursorGuardReview review;
  if (!review.Wait(0, false, false) || !review.Wait(499, false, false) ||
      review.Wait(500, false, false)) return 1;
  review = {};
  if (!review.Wait(0, false, true) || !review.Wait(16, false, true) ||
      review.Wait(32, false, true)) return 2;
  review = {};
  if (!review.Wait(0, false, true) || review.Wait(50, false, true) ||
      review.Wait(0, true, false)) return 3;
  // 未知中途转为已知矛盾时，截止时间收紧到 50 ms 且第 3 次前结束。
  review = {};
  if (!review.Wait(100, false, false) || review.deadline != 600) return 11;
  if (!review.Wait(110, false, true) || review.deadline != 160) return 12;
  if (review.Wait(160, false, true)) return 13;

  // 独立指针平面证明：要求新鲜鼠标更新（mouse > start）与连续 3 帧新鲜干净桌面呈现。
  CursorPlaneProof proof{100};
  for (int t = 101; t <= 104; ++t) proof.Observe(99, true, t, true);
  if (proof.Ready()) return 4;
  proof.Observe(105, true, 0, true);
  proof.Observe(0, false, 106, true);
  proof.Observe(0, false, 106, true);  // 重复呈现不计数
  proof.Observe(0, false, 107, true);
  if (proof.Ready()) return 5;
  proof.Observe(0, false, 108, false);  // 非干净/嵌入帧清零连击
  proof.Observe(0, false, 109, true);
  proof.Observe(0, false, 110, true);
  if (proof.Ready()) return 6;
  proof.Observe(0, false, 111, true);
  if (!proof.Ready()) return 7;
  proof.Observe(112, false, 0, true);  // 指针平面消失立即作废
  if (proof.Ready()) return 8;

  // 10 s / 30 s / 60 s 冷却调度，最多 3 次，每次窗口 1000 ms。
  CursorProbeSchedule schedule;
  for (auto due : {10000u, 30000u, 60000u}) {
    schedule.Cooldown(0);
    if (schedule.Start(due - 1) || !schedule.Start(due) || schedule.expires != due + 1000) return 9;
  }
  schedule.Cooldown(0);
  if (schedule.Start(1000000)) return 10;

  // M03: 一致性快照在第三帧后发生 HDR 切换、输出丢失或显示器切换时必须作废，且旧代次不可提交。
  CursorProbeSnapshot snapshot;
  void* const monitor_a = reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x1001));
  void* const monitor_b = reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x2002));
  snapshot.Arm();
  const uint64_t armed_gen = snapshot.generation;
  if (!snapshot.Publish(0, monitor_a, false, false, false) || snapshot.IsReadyForCommit())
    return 14;
  if (!snapshot.Publish(0, monitor_a, false, false, true) ||
      !snapshot.IsReadyForCommit(armed_gen))
    return 15;
  // 模拟第三帧就绪后瞬间切换 HDR：必须失效并递增代次，且不能被后续发布复活。
  if (snapshot.Publish(0, monitor_a, false, true, true) ||
      snapshot.IsReadyForCommit() || snapshot.IsReadyForCommit(armed_gen))
    return 16;
  if (snapshot.Publish(0, monitor_a, false, false, true) || snapshot.IsReadyForCommit())
    return 17;
  // 重新 Arm 后模拟拔屏/切换输出句柄：同样必须作废。
  snapshot.Arm();
  if (!snapshot.Publish(0, monitor_a, false, false, true) || !snapshot.IsReadyForCommit())
    return 18;
  if (snapshot.Publish(0, monitor_b, false, false, true) || snapshot.IsReadyForCommit())
    return 19;
  // 模拟输出丢失（ReleaseDuplication -> Invalidate）：旧代次提交必须拒绝。
  snapshot.Arm();
  const uint64_t gen2 = snapshot.generation;
  if (!snapshot.Publish(0, monitor_a, false, false, true) ||
      !snapshot.IsReadyForCommit(gen2))
    return 20;
  snapshot.Invalidate(true);
  if (snapshot.IsReadyForCommit() || snapshot.IsReadyForCommit(gen2) ||
      snapshot.generation == gen2)
    return 21;

  // M04: 模拟卡住的旧 DXGI 异步退出期间不阻塞调度线程，且未退完前不消耗探测次数。
  std::promise<void> unblock_hung_dxgi;
  auto gate_future = unblock_hung_dxgi.get_future().share();
  std::packaged_task<void()> retire_task([gate_future] { gate_future.wait(); });
  auto retiring = retire_task.get_future();
  const auto retire_start = std::chrono::steady_clock::now();
  std::thread(std::move(retire_task)).detach();
  if (std::chrono::steady_clock::now() - retire_start > std::chrono::milliseconds(100))
    return 22;
  CursorProbeSchedule gated_schedule;
  gated_schedule.Cooldown(0);
  const auto is_retiring = [&] {
    if (!retiring.valid()) return false;
    if (retiring.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
      retiring.get();
      return false;
    }
    return true;
  };
  if (!is_retiring() || gated_schedule.attempts != 0) return 23;
  unblock_hung_dxgi.set_value();
  if (retiring.wait_for(std::chrono::seconds(2)) != std::future_status::ready) return 24;
  if (is_retiring() || !gated_schedule.Start(10000) || gated_schedule.attempts != 1) return 25;

  std::cout << "Windows cursor probe policy passed\n";
  return 0;
}
