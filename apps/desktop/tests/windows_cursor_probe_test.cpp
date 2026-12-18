#include <initializer_list>
#include "../src/platform/windows/screen_capturer/cursor_return_policy.h"

int main() {
  using namespace crossdesk;
  CursorGuardReview review;
  if (!review.Wait(0, false, false) || !review.Wait(499, false, false) ||
      review.Wait(500, false, false)) return 1;
  review = {};
  if (!review.Wait(0, false, true) || !review.Wait(16, false, true) ||
      review.Wait(32, false, true)) return 2;
  review = {};
  if (!review.Wait(0, false, true) || review.Wait(50, false, true) ||
      review.Wait(0, true, false)) return 3;
  CursorPlaneProof proof{100};
  for (int t = 101; t <= 104; ++t) proof.Observe(99, true, t, true);
  if (proof.Ready()) return 4;
  proof.Observe(105, true, 0, true);
  proof.Observe(0, false, 106, true);
  proof.Observe(0, false, 106, true);
  proof.Observe(0, false, 107, true);
  if (proof.Ready()) return 5;
  proof.Observe(0, false, 108, false);
  proof.Observe(0, false, 109, true);
  proof.Observe(0, false, 110, true);
  if (proof.Ready()) return 6;
  proof.Observe(0, false, 111, true);
  if (!proof.Ready()) return 7;
  proof.Observe(112, false, 0, true);
  if (proof.Ready()) return 8;
  CursorProbeSchedule schedule;
  for (auto due : {10000u, 30000u, 60000u}) {
    schedule.Cooldown(0);
    if (schedule.Start(due - 1) || !schedule.Start(due) || schedule.expires != due + 1000) return 9;
  }
  schedule.Cooldown(0);
  return schedule.Start(1000000) ? 10 : 0;
}
