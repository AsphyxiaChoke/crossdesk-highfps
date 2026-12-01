#ifndef CROSSDESK_GAMEPAD_MAPPING_H_
#define CROSSDESK_GAMEPAD_MAPPING_H_

#include <cstdint>

#include <remote_action.h>

namespace crossdesk {

struct GamepadSample {
  bool connected = false;
  uint16_t buttons = 0;
  uint8_t left_trigger = 0;
  uint8_t right_trigger = 0;
  int16_t left_x = 0;
  int16_t left_y = 0;
  int16_t right_x = 0;
  int16_t right_y = 0;
};

// XInput/XUSB 标准按钮位掩码。
inline constexpr uint16_t kGamepadButtonDpadUp = 0x0001;
inline constexpr uint16_t kGamepadButtonDpadDown = 0x0002;
inline constexpr uint16_t kGamepadButtonDpadLeft = 0x0004;
inline constexpr uint16_t kGamepadButtonDpadRight = 0x0008;
inline constexpr uint16_t kGamepadButtonStart = 0x0010;
inline constexpr uint16_t kGamepadButtonBack = 0x0020;
inline constexpr uint16_t kGamepadButtonLeftThumb = 0x0040;
inline constexpr uint16_t kGamepadButtonRightThumb = 0x0080;
inline constexpr uint16_t kGamepadButtonLeftShoulder = 0x0100;
inline constexpr uint16_t kGamepadButtonRightShoulder = 0x0200;
inline constexpr uint16_t kGamepadButtonGuide = 0x0400;
inline constexpr uint16_t kGamepadButtonA = 0x1000;
inline constexpr uint16_t kGamepadButtonB = 0x2000;
inline constexpr uint16_t kGamepadButtonX = 0x4000;
inline constexpr uint16_t kGamepadButtonY = 0x8000;

GamepadState MapGamepadSample(uint8_t index, const GamepadSample& sample);
GamepadState MakeDisconnectedGamepadState(uint8_t index);

}  // namespace crossdesk

#endif
