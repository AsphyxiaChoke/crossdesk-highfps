#include <iostream>

#include "video_decode_gate.h"

namespace {

using minirtc::VideoDecodeGate;

constexpr int kMaxBacklog = 2;

bool Expect(bool condition, const char* message) {
  if (!condition) {
    std::cerr << message << '\n';
  }
  return condition;
}

bool TestKeyFramePreemption() {
  VideoDecodeGate gate;
  bool ok = Expect(gate.Admit(true, 0, 0, kMaxBacklog, false),
                   "An initial keyframe should be admitted");
  const auto first_key = gate.OnFrameEnqueued(true);
  ok &= Expect(gate.Admit(false, 0, 0, kMaxBacklog, false),
               "The first delta should be admitted");
  const auto first_delta = gate.OnFrameEnqueued(false);
  ok &= Expect(gate.Admit(false, 1, 1, kMaxBacklog, false),
               "The second delta should be admitted");
  const auto second_delta = gate.OnFrameEnqueued(false);
  ok &= Expect(first_key == 1 && first_delta == first_key &&
                   second_delta == first_key &&
                   !gate.ShouldSkipBeforeDecode(first_key) &&
                   !gate.ShouldSkipBeforeDecode(first_delta) &&
                   !gate.ShouldSkipBeforeDecode(second_delta),
               "The initial keyframe and both deltas should share a valid generation");

  ok &= Expect(!gate.Admit(false, kMaxBacklog, 0, kMaxBacklog, false),
               "A full task queue should reject a delta");
  ok &= Expect(!gate.Admit(false, 0, 0, kMaxBacklog, false),
               "Draining the queue does not repair the reference chain");
  ok &= Expect(gate.Admit(true, kMaxBacklog, kMaxBacklog, kMaxBacklog, false),
               "A keyframe should be admitted through normal backpressure");
  ok &= Expect(!gate.Admit(false, 0, 0, kMaxBacklog, false),
               "Deltas should wait until the admitted keyframe is enqueued");

  const auto replacement = gate.OnFrameEnqueued(true);
  ok &= Expect(replacement == first_key + 1 &&
                   gate.ShouldSkipBeforeDecode(first_key) &&
                   gate.ShouldSkipBeforeDecode(first_delta) &&
                   gate.ShouldSkipBeforeDecode(second_delta) &&
                   !gate.ShouldSkipBeforeDecode(replacement),
               "The replacement should supersede all old tasks");
  for (int queued = 0; queued < kMaxBacklog; ++queued) {
    ok &= Expect(gate.Admit(false, queued, queued, kMaxBacklog, false),
                 "A delta should be admitted after the replacement");
    const auto new_delta = gate.OnFrameEnqueued(false);
    ok &= Expect(new_delta == replacement &&
                     !gate.ShouldSkipBeforeDecode(new_delta),
                 "A new delta should share the valid replacement generation");
  }
  return ok;
}

bool TestRecoveryLimits() {
  VideoDecodeGate gate;
  const int hard_limit = kMaxBacklog + 2;
  bool ok = Expect(!gate.Admit(false, 0, kMaxBacklog, kMaxBacklog, false) &&
                       !gate.Admit(false, 0, 0, kMaxBacklog, false),
                   "The pending decode limit should also break the delta chain");
  ok &= Expect(gate.Admit(true, hard_limit - 1, hard_limit - 1, kMaxBacklog,
                         false),
               "A keyframe just below both limits should be admitted");
  ok &= Expect(!gate.Admit(true, hard_limit, 0, kMaxBacklog, false) &&
                   !gate.Admit(true, hard_limit, 0, kMaxBacklog, true),
               "The queued task limit should also apply to timeout recovery");
  ok &= Expect(!gate.Admit(true, 0, hard_limit, kMaxBacklog, false) &&
                   gate.Admit(true, 0, hard_limit, kMaxBacklog, true),
               "Only timeout recovery should allow a keyframe at the pending decode limit");
  return ok;
}

bool TestDecodeFailure() {
  VideoDecodeGate gate;
  const auto first_key = gate.OnFrameEnqueued(true);
  gate.MarkAwaitingKeyFrame();
  bool ok = Expect(!gate.Admit(false, 0, 0, kMaxBacklog, false) &&
                       gate.Admit(true, 0, 0, kMaxBacklog, false),
                   "A request for sync should block deltas until a keyframe");
  const auto new_key = gate.OnFrameEnqueued(true);
  const auto queued_delta = gate.OnFrameEnqueued(false);
  ok &= Expect(!gate.MarkAwaitingKeyFrame(first_key) &&
                   gate.Admit(false, 0, 0, kMaxBacklog, false) &&
                   !gate.ShouldSkipBeforeDecode(queued_delta),
               "A late failure in the old generation should not cut the new chain");
  ok &= Expect(gate.MarkAwaitingKeyFrame(new_key) &&
                   !gate.Admit(false, 0, 0, kMaxBacklog, false) &&
                   gate.ShouldSkipBeforeDecode(queued_delta),
               "A current decode failure should block new deltas and skip queued ones");
  const auto recovered_key = gate.OnFrameEnqueued(true);
  ok &= Expect(gate.Admit(false, 0, 0, kMaxBacklog, false) &&
                   !gate.ShouldSkipBeforeDecode(recovered_key),
               "A new keyframe should recover from a current decode failure");

  gate.Reset();
  const auto reset_generation = gate.OnFrameEnqueued(false);
  ok &= Expect(reset_generation == 0 &&
                   gate.Admit(false, 0, 0, kMaxBacklog, false) &&
                   !gate.ShouldSkipBeforeDecode(reset_generation),
               "Reset should restore the initial admission state");
  return ok;
}

}  // namespace

int main() {
  bool ok = TestKeyFramePreemption();
  ok &= TestRecoveryLimits();
  ok &= TestDecodeFailure();
  return ok ? 0 : 1;
}
