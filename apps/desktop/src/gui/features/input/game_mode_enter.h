#pragma once

#include <bitset>
#include <functional>
#include <mutex>

#include "keyboard_state.h"

namespace crossdesk {

// 主键盘和小键盘 Enter 分别消费，退出后仍要拦住连发和配对抬起。
inline bool HandleGameModeEnter(const KeyboardInput& input, std::bitset<2>& consumed,
                                const PressedKeys& pressed, std::mutex& mutex,
                                const std::function<bool()>& request_exit) {
  if (input.key_code != 0x0D || input.preserve_metadata) return false;
  const bool extended = input.extended;
  if (consumed[extended]) {
    if (!input.is_down) consumed[extended] = false;
    return true;
  }
  if (!input.is_down || !request_exit) return false;
  {
    std::lock_guard lock(mutex);
    const auto held = [&](int vk) { return pressed.count({vk, false}) != 0; };
    const bool ctrl = held(0x11) || held(0xA2) || held(0xA3);
    const bool alt = held(0x12) || held(0xA4) || held(0xA5);
    const bool shift = held(0x10) || held(0xA0) || held(0xA1);
    if (!ctrl || !alt || shift || held(0x5B) || held(0x5C) ||
        pressed.count({input.key_code, extended})) return false;
  }
  if (!request_exit()) return false;
  consumed[extended] = true;
  return true;
}

}  // namespace crossdesk
