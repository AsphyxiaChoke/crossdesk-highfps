#include "gui/features/input/gamepad_mapping.h"

#include <cstdint>
#include <iostream>

namespace {

bool Expect(bool condition, const char* message) {
  if (!condition) std::cerr << message << "\n";
  return condition;
}

}  // namespace

int main() {
  bool ok = true;
  crossdesk::GamepadSample sample{};
  sample.connected = true;
  sample.buttons = 0x8123;
  sample.left_trigger = 255;
  sample.right_trigger = 128;
  sample.left_x = 1234;
  sample.left_y = 2345;
  sample.right_x = -1234;
  sample.right_y = INT16_MIN;
  const auto state = crossdesk::MapGamepadSample(2, sample);
  ok &= Expect(state.index == 2 && state.connected, "state identity mismatch");
  ok &= Expect(state.buttons == sample.buttons &&
                   state.left_trigger == 255 && state.right_trigger == 128,
               "button/trigger mapping mismatch");
  ok &= Expect(state.left_x == 1234 && state.left_y == -2345 &&
                   state.right_x == -1234 && state.right_y == INT16_MAX,
               "axis mapping mismatch");
  const auto released = crossdesk::MakeDisconnectedGamepadState(2);
  ok &= Expect(!released.connected && released.buttons == 0 &&
                   released.left_trigger == 0 && released.left_x == 0 &&
                   released.left_y == 0,
               "disconnect state must release controls");
  return ok ? 0 : 1;
}
