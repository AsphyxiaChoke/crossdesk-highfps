#include <initializer_list>
#include <iostream>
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
  std::cout << "Windows cursor probe policy passed\n";
  return 0;
}
