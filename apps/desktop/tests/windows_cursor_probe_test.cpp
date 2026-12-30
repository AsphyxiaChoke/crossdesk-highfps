#include <chrono>
#include <cstdint>
#include <future>
#include <initializer_list>
#include <iostream>
#include <thread>
#include <utility>
#include "../src/platform/windows/screen_capturer/cursor_return_policy.h"
#include "../src/platform/windows/screen_capturer/dxgi_capture_schedule.h"

int main() {
  using namespace crossdesk;
  // 未知平面保留 500 ms 宽限；软件光标立即退回；
  // 已知平面需持续至少 150 ms 且不少于 6 个冲突呈现（兜底上限 200 ms），
  // 避免 120/144 Hz 下 3 帧 / 50 ms 瞬态抖动误切 WGC。
  CursorGuardReview review;
  if (!review.Wait(0, false, false) || !review.Wait(499, false, false) ||
      review.Wait(500, false, false)) return 1;
  // 120 Hz 瞬态冲突：3 帧（16 ms）、7 帧（50 ms）与 149 ms 均不得触发 WGC 切流。
  review = {};
  if (!review.Wait(0, false, true) || !review.Wait(8, false, true) ||
      !review.Wait(16, false, true)) return 2;
  if (!review.Wait(25, false, true) || !review.Wait(33, false, true) ||
      !review.Wait(42, false, true) || !review.Wait(50, false, true)) return 41;
  if (!review.Wait(100, false, true) || !review.Wait(149, false, true)) return 42;
  if (review.Wait(150, false, true)) return 43;
  // 软件光标在未知/已知平面下均立即退回。
  review = {};
  if (review.Wait(0, true, false) || review.Wait(0, true, true)) return 3;
  // 低帧率持续冲突：150 ms 时不足 6 帧继续等待，第 6 帧且 >= 150 ms 触发切流。
  review = {};
  if (!review.Wait(0, false, true) || !review.Wait(40, false, true) ||
      !review.Wait(80, false, true) || !review.Wait(120, false, true) ||
      !review.Wait(160, false, true)) return 44;
  if (review.Wait(180, false, true)) return 45;
  // 极低帧率或静止场景：200 ms 兜底上限保证真实嵌入光标仍能及时切 WGC。
  review = {};
  if (!review.Wait(0, false, true) || review.deadline != 200 ||
      !review.Wait(199, false, true) || review.Wait(200, false, true)) return 46;
  // 未知中途转为已知矛盾时，截止时间收紧到 200 ms，且满 6 帧且 150 ms 才触发。
  review = {};
  if (!review.Wait(100, false, false) || review.deadline != 600) return 11;
  if (!review.Wait(110, false, true) || review.deadline != 310) return 12;
  if (!review.Wait(126, false, true) || !review.Wait(142, false, true) ||
      !review.Wait(158, false, true) || !review.Wait(174, false, true) ||
      !review.Wait(259, false, true) || review.Wait(260, false, true)) return 13;
  // 接近原 500 ms 未知截止时转已知矛盾，不得延长原 deadline。
  review = {};
  if (!review.Wait(100, false, false) || review.deadline != 600 ||
      !review.Wait(550, false, true) || review.deadline != 600 ||
      review.Wait(600, false, true)) return 47;

  // Major 回归：C6 200 ms 截止时间不得被 DXGI kFullFrame / kMinInterval 限帧等待越过。
  // 反例：60 Hz 屏幕、30 fps 采集，已知冲突在 0 ms 和 188 ms 出现，此后静止。
  {
    using Clock = std::chrono::steady_clock;
    const auto epoch = Clock::now();
    const auto at_ms = [epoch](int64_t ms) {
      return epoch + std::chrono::milliseconds(ms);
    };

    // 1) kFullFrame（60 Hz / 30 fps，帧间隔 ~33.33 ms）：188 ms 时仅剩 12 ms，
    //    必须截断到 200 ms 醒来并在 200 ms 立即以 0 ms 超时进入取帧超时判定（绝不拖到 221 ms）。
    CursorGuardReview r;
    if (r.RemainingMs(0).has_value()) return 48;
    if (!r.Wait(0, false, true) || r.deadline != 200) return 49;
    if (!r.Wait(188, false, true) || r.RemainingMs(188) != std::optional<uint64_t>{12})
      return 50;
    const auto full_plan = ComputeDxgiPacePlan(DxgiAcquireOutcome::kPresented, 30, 60);
    if (full_plan.mode != DxgiPaceMode::kFullFrame) return 51;
    Clock::time_point pacer_deadline{};
    const auto full_target = ComputeDxgiPaceWaitTarget(
        full_plan, at_ms(188), 30, at_ms(188), pacer_deadline, r.RemainingMs(188));
    if (full_target != at_ms(200) || pacer_deadline != at_ms(200)) return 52;
    // 200 ms 醒来后剩余为 0：取帧超时截断为 0 ms，且若再进入限帧不再睡眠。
    if (r.RemainingMs(200) != std::optional<uint64_t>{0}) return 53;
    if (ClampDxgiAcquireTimeoutMs(16, r.RemainingMs(200)) != 0) return 54;
    if (ComputeDxgiPaceWaitTarget(full_plan, at_ms(188), 30, at_ms(200),
                                  pacer_deadline, r.RemainingMs(200)) !=
        Clock::time_point{})
      return 55;

    // 2) kMinInterval（60 Hz / 60 fps，85% 间隔 ~14.17 ms；及 kCursorOnly 4 ms）：
    //    同样严格截断到 200 ms 截止点，到期后不睡眠。
    const auto min_plan = ComputeDxgiPacePlan(DxgiAcquireOutcome::kPresented, 60, 60);
    if (min_plan.mode != DxgiPaceMode::kMinInterval) return 56;
    Clock::time_point min_deadline = at_ms(100);
    const auto min_target = ComputeDxgiPaceWaitTarget(
        min_plan, at_ms(188), 60, at_ms(188), min_deadline, r.RemainingMs(188));
    if (min_target != at_ms(200) || min_deadline != Clock::time_point{}) return 57;
    if (ComputeDxgiPaceWaitTarget(min_plan, at_ms(188), 60, at_ms(200),
                                  min_deadline, r.RemainingMs(200)) !=
        Clock::time_point{})
      return 58;
    const auto cursor_plan = ComputeDxgiPacePlan(DxgiAcquireOutcome::kCursorOnly, 30, 60);
    if (cursor_plan.mode != DxgiPaceMode::kMinInterval) return 59;
    if (ComputeDxgiPaceWaitTarget(cursor_plan, at_ms(198), 30, at_ms(198),
                                  min_deadline, r.RemainingMs(198)) != at_ms(200))
      return 60;

    // 3) 无复核（RemainingMs == nullopt）时保持原 30/60 fps 正常限帧节奏不受影响。
    Clock::time_point normal_deadline{};
    const auto expected_full =
        at_ms(188) + std::chrono::nanoseconds(1000000000LL / 30);
    if (ComputeDxgiPaceWaitTarget(full_plan, at_ms(188), 30, at_ms(188),
                                  normal_deadline, std::nullopt) != expected_full)
      return 61;
    const auto expected_min = at_ms(188) + min_plan.min_interval;
    if (ComputeDxgiPaceWaitTarget(min_plan, at_ms(188), 60, at_ms(188),
                                  normal_deadline, std::nullopt) != expected_min)
      return 62;
    if (ClampDxgiAcquireTimeoutMs(16, std::nullopt) != 16) return 63;
  }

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

  // M04 同轮到期相撞（8s 隐藏光标 -> 10s 影子探测与 2s 快速重试同轮到期）
  // 以及影子退出卡住场景：同一输出同一时刻仅允许启动一次 DXGI，保留重试次数，
  // 且回收未完成前仍可非阻塞切屏与退出。
  {
    CursorProbeSchedule collision_schedule;
    CursorFastRetryPolicy fast_retry;
    collision_schedule.Cooldown(0);
    bool shadow_active = false;
    int active_dxgi_count = 0;
    int max_concurrent_dxgi = 0;
    int dxgi_starts = 0;
    int current_monitor = 0;
    uint64_t capture_epoch = 1;
    std::future<void> retiring_shadow;
    std::promise<void> unblock_shadow_retire;
    auto shadow_gate = unblock_shadow_retire.get_future().share();

    const auto is_shadow_retiring = [&] {
      if (!retiring_shadow.valid()) return false;
      if (retiring_shadow.wait_for(std::chrono::seconds(0)) ==
          std::future_status::ready) {
        retiring_shadow.get();
        --active_dxgi_count;
        return false;
      }
      return true;
    };
    const auto has_busy_dxgi = [&] {
      return shadow_active || is_shadow_retiring();
    };
    const auto cancel_shadow_async = [&] {
      if (!shadow_active) {
        collision_schedule.due = collision_schedule.expires = 0;
        return;
      }
      shadow_active = false;
      collision_schedule.due = collision_schedule.expires = 0;
      std::packaged_task<void()> retire([shadow_gate] { shadow_gate.wait(); });
      retiring_shadow = retire.get_future();
      std::thread(std::move(retire)).detach();
    };
    const auto try_prepare_normal_dxgi = [&] {
      if (shadow_active) {
        cancel_shadow_async();
        return false;
      }
      if (is_shadow_retiring()) return false;
      ++dxgi_starts;
      ++active_dxgi_count;
      if (active_dxgi_count > max_concurrent_dxgi)
        max_concurrent_dxgi = active_dxgi_count;
      return true;
    };
    const auto run_tick = [&](uint64_t now, bool cursor_safe) {
      // 模拟 CheckCaptureProgress：先执行 CheckCursorProbe，再评估快速重试。
      if (collision_schedule.due || shadow_active) {
        if (!shadow_active && !is_shadow_retiring() &&
            collision_schedule.Start(now)) {
          shadow_active = true;
          ++dxgi_starts;
          ++active_dxgi_count;
          if (active_dxgi_count > max_concurrent_dxgi)
            max_concurrent_dxgi = active_dxgi_count;
        } else if (shadow_active && now >= collision_schedule.expires) {
          cancel_shadow_async();
          collision_schedule.Cooldown(now);
        }
      }
      const auto decision =
          fast_retry.Evaluate(now, true, cursor_safe, has_busy_dxgi());
      if (decision == CursorFastRetryDecision::RetryNow) {
        (void)try_prepare_normal_dxgi();
      }
      return decision;
    };

    // t=8000：光标隐藏，影子探测尚未到期，快速重试开始计时。
    if (run_tick(8000, true) != CursorFastRetryDecision::Waiting ||
        shadow_active || dxgi_starts != 0 || fast_retry.retry_used)
      return 26;

    // t=10000：影子探测与 2s 快速重试同轮到期；仅启动一次影子 DXGI，
    // 快速重试推迟且保留唯一一次重试机会。
    if (run_tick(10000, true) != CursorFastRetryDecision::DeferredBusy ||
        !shadow_active || dxgi_starts != 1 || max_concurrent_dxgi != 1 ||
        fast_retry.retry_used)
      return 27;

    // t=11000：影子探测超时并卡在后台回收中；取消必须非阻塞，快速重试继续
    // 推迟并保留 retry_used，期间不可并发启动第二个 DXGI。
    const auto cancel_begin = std::chrono::steady_clock::now();
    const auto t11_decision = run_tick(11000, true);
    if (std::chrono::steady_clock::now() - cancel_begin >
            std::chrono::milliseconds(500) ||
        t11_decision != CursorFastRetryDecision::DeferredBusy ||
        shadow_active || !is_shadow_retiring() || dxgi_starts != 1 ||
        fast_retry.retry_used)
      return 28;

    // t=41000：即使下一轮影子冷却也已到期，只要影子退出仍卡住，两路入口都不得
    // 启动第二个 DXGI，且探测次数与快速重试次数都必须保留。
    if (run_tick(41000, true) != CursorFastRetryDecision::DeferredBusy ||
        shadow_active || !is_shadow_retiring() || dxgi_starts != 1 ||
        collision_schedule.attempts != 1 || fast_retry.retry_used)
      return 29;

    // 影子退出卡住期间：普通 DXGI 启动被拒，但切屏与退出流程必须非阻塞。
    const auto switch_begin = std::chrono::steady_clock::now();
    if (try_prepare_normal_dxgi() || dxgi_starts != 1) return 30;
    ++capture_epoch;
    current_monitor = 1;
    // 模拟退出前 CancelCursorProbe（无活跃影子，不等待 retiring_shadow）。
    cancel_shadow_async();
    if (std::chrono::steady_clock::now() - switch_begin >
            std::chrono::milliseconds(500) ||
        current_monitor != 1 || capture_epoch != 2 || !is_shadow_retiring())
      return 31;

    // 释放卡住的影子 DXGI 回收后，t=42500 快速重试正式触发且仅消费一次。
    unblock_shadow_retire.set_value();
    if (retiring_shadow.wait_for(std::chrono::seconds(2)) !=
        std::future_status::ready)
      return 32;
    if (run_tick(42500, true) != CursorFastRetryDecision::RetryNow ||
        dxgi_starts != 2 || max_concurrent_dxgi != 1 || !fast_retry.retry_used)
      return 33;
    if (run_tick(45000, true) != CursorFastRetryDecision::Idle ||
        dxgi_starts != 2)
      return 34;
  }

  // 验证另一路普通 DXGI 启动遇到活跃影子时：先异步取消影子并拒绝抢先并发启动。
  {
    bool shadow_active = true;
    int concurrent_dxgi = 1;
    std::promise<void> release_shadow;
    auto gate = release_shadow.get_future().share();
    std::future<void> retiring_shadow;
    const auto try_prepare_dxgi = [&] {
      if (shadow_active) {
        shadow_active = false;
        std::packaged_task<void()> retire([gate] { gate.wait(); });
        retiring_shadow = retire.get_future();
        std::thread(std::move(retire)).detach();
        return false;
      }
      if (retiring_shadow.valid()) {
        if (retiring_shadow.wait_for(std::chrono::seconds(0)) ==
            std::future_status::ready) {
          retiring_shadow.get();
          --concurrent_dxgi;
        } else {
          return false;
        }
      }
      ++concurrent_dxgi;
      return true;
    };
    const auto t0 = std::chrono::steady_clock::now();
    if (try_prepare_dxgi() || shadow_active || concurrent_dxgi != 1 ||
        std::chrono::steady_clock::now() - t0 > std::chrono::milliseconds(500))
      return 35;
    if (try_prepare_dxgi() || concurrent_dxgi != 1) return 36;
    release_shadow.set_value();
    if (retiring_shadow.wait_for(std::chrono::seconds(2)) !=
        std::future_status::ready)
      return 37;
    if (!try_prepare_dxgi() || concurrent_dxgi != 1) return 38;
  }

  // 验证 t=0 起点与忙碌期间光标重新可见后的安全计时重置语义。
  {
    CursorFastRetryPolicy retry;
    if (retry.Evaluate(0, true, true, false) !=
            CursorFastRetryDecision::Waiting ||
        retry.Evaluate(1999, true, true, false) !=
            CursorFastRetryDecision::Waiting ||
        retry.Evaluate(2000, true, true, true) !=
            CursorFastRetryDecision::DeferredBusy ||
        retry.retry_used)
      return 39;
    // 光标重新可见必须清零计时；再次隐藏后须重新满足 2s。
    if (retry.Evaluate(2100, true, false, true) !=
            CursorFastRetryDecision::Idle ||
        retry.Evaluate(2200, true, true, false) !=
            CursorFastRetryDecision::Waiting ||
        retry.Evaluate(4199, true, true, false) !=
            CursorFastRetryDecision::Waiting ||
        retry.Evaluate(4200, true, true, false) !=
            CursorFastRetryDecision::RetryNow ||
        !retry.retry_used)
      return 40;
  }

  std::cout << "Windows cursor probe policy passed\n";
  return 0;
}
