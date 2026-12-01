#include "gamepad_mapping.h"

namespace crossdesk {
namespace {

int16_t InvertAxis(int16_t value) {
  if (value == INT16_MIN) return INT16_MAX;
  return static_cast<int16_t>(-value);
}

}  // namespace

GamepadState MapGamepadSample(uint8_t index, const GamepadSample& sample) {
  GamepadState state{};
  state.index = index;
  state.connected = sample.connected;
  state.buttons = sample.buttons;
  state.left_trigger = sample.left_trigger;
  state.right_trigger = sample.right_trigger;
  state.left_x = sample.left_x;
  state.left_y = InvertAxis(sample.left_y);
  state.right_x = sample.right_x;
  state.right_y = InvertAxis(sample.right_y);
  return state;
}

GamepadState MakeDisconnectedGamepadState(uint8_t index) {
  return MapGamepadSample(index, GamepadSample{});
}

}  // namespace crossdesk
