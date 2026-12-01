#include "gamepad_controller.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdint>
#include <vector>

#include "gamepad_mapping.h"

namespace crossdesk {
namespace {

int16_t AxisValue(SDL_Gamepad* gamepad, SDL_GamepadAxis axis) {
  return static_cast<int16_t>(SDL_GetGamepadAxis(gamepad, axis));
}

uint8_t TriggerValue(SDL_Gamepad* gamepad, SDL_GamepadAxis axis) {
  const int value = std::clamp(static_cast<int>(SDL_GetGamepadAxis(gamepad, axis)),
                               0, 32767);
  return static_cast<uint8_t>((value * 255 + 16383) / 32767);
}

void AddButton(SDL_Gamepad* gamepad, SDL_GamepadButton button, uint16_t mask,
               uint16_t* result) {
  if (SDL_GetGamepadButton(gamepad, button)) *result |= mask;
}

GamepadState ReadState(uint8_t index, SDL_Gamepad* gamepad) {
  GamepadSample sample{};
  sample.connected = true;
  AddButton(gamepad, SDL_GAMEPAD_BUTTON_DPAD_UP, kGamepadButtonDpadUp,
            &sample.buttons);
  AddButton(gamepad, SDL_GAMEPAD_BUTTON_DPAD_DOWN, kGamepadButtonDpadDown,
            &sample.buttons);
  AddButton(gamepad, SDL_GAMEPAD_BUTTON_DPAD_LEFT, kGamepadButtonDpadLeft,
            &sample.buttons);
  AddButton(gamepad, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, kGamepadButtonDpadRight,
            &sample.buttons);
  AddButton(gamepad, SDL_GAMEPAD_BUTTON_START, kGamepadButtonStart,
            &sample.buttons);
  AddButton(gamepad, SDL_GAMEPAD_BUTTON_BACK, kGamepadButtonBack,
            &sample.buttons);
  AddButton(gamepad, SDL_GAMEPAD_BUTTON_LEFT_STICK, kGamepadButtonLeftThumb,
            &sample.buttons);
  AddButton(gamepad, SDL_GAMEPAD_BUTTON_RIGHT_STICK, kGamepadButtonRightThumb,
            &sample.buttons);
  AddButton(gamepad, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,
            kGamepadButtonLeftShoulder, &sample.buttons);
  AddButton(gamepad, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER,
            kGamepadButtonRightShoulder, &sample.buttons);
  AddButton(gamepad, SDL_GAMEPAD_BUTTON_GUIDE, kGamepadButtonGuide,
            &sample.buttons);
  AddButton(gamepad, SDL_GAMEPAD_BUTTON_SOUTH, kGamepadButtonA,
            &sample.buttons);
  AddButton(gamepad, SDL_GAMEPAD_BUTTON_EAST, kGamepadButtonB,
            &sample.buttons);
  AddButton(gamepad, SDL_GAMEPAD_BUTTON_WEST, kGamepadButtonX,
            &sample.buttons);
  AddButton(gamepad, SDL_GAMEPAD_BUTTON_NORTH, kGamepadButtonY,
            &sample.buttons);
  sample.left_trigger = TriggerValue(gamepad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER);
  sample.right_trigger = TriggerValue(gamepad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER);
  sample.left_x = AxisValue(gamepad, SDL_GAMEPAD_AXIS_LEFTX);
  sample.left_y = AxisValue(gamepad, SDL_GAMEPAD_AXIS_LEFTY);
  sample.right_x = AxisValue(gamepad, SDL_GAMEPAD_AXIS_RIGHTX);
  sample.right_y = AxisValue(gamepad, SDL_GAMEPAD_AXIS_RIGHTY);
  return MapGamepadSample(index, sample);
}

bool SameState(const GamepadState& left, const GamepadState& right) {
  return left.index == right.index && left.connected == right.connected &&
         left.buttons == right.buttons &&
         left.left_trigger == right.left_trigger &&
         left.right_trigger == right.right_trigger && left.left_x == right.left_x &&
         left.left_y == right.left_y && left.right_x == right.right_x &&
         left.right_y == right.right_y;
}

}  // namespace

GamepadController::GamepadController() = default;

GamepadController::~GamepadController() { Release({}); }

void GamepadController::SetAvailable(bool available) {
  if (available_ == available) return;
  if (!available) Release({});
  available_ = available;
}

void GamepadController::Release(const Send& send) {
  for (std::size_t index = 0; index < slots_.size(); ++index) {
    auto& slot = slots_[index];
    if (slot.has_state && slot.last_state.connected && send) {
      send(MakeDisconnectedGamepadState(static_cast<uint8_t>(index)));
    }
    if (slot.handle) {
      SDL_CloseGamepad(static_cast<SDL_Gamepad*>(slot.handle));
    }
    slot = {};
  }
  connected_count_ = 0;
}

void GamepadController::Tick(bool enabled, bool focused, bool remote_supported,
                             const Send& send) {
  if (!available_ || !enabled || !focused || !remote_supported || !send) {
    Release(send);
    return;
  }

  SDL_UpdateGamepads();
  int count = 0;
  SDL_JoystickID* ids = SDL_GetGamepads(&count);
  std::vector<SDL_JoystickID> gamepads;
  if (ids && count > 0) {
    gamepads.assign(ids, ids + count);
  }
  SDL_free(ids);

  for (auto& slot : slots_) {
    if (!slot.handle) continue;
    const auto found = std::find(gamepads.begin(), gamepads.end(),
                                 static_cast<SDL_JoystickID>(slot.instance_id));
    if (found != gamepads.end()) continue;
    if (slot.has_state && slot.last_state.connected)
      send(MakeDisconnectedGamepadState(
          static_cast<uint8_t>(&slot - slots_.data())));
    SDL_CloseGamepad(static_cast<SDL_Gamepad*>(slot.handle));
    slot = {};
  }

  connected_count_ = 0;
  for (auto& slot : slots_)
    if (slot.handle) ++connected_count_;

  for (const auto id : gamepads) {
    auto existing = std::find_if(
        slots_.begin(), slots_.end(), [id](const Slot& slot) {
          return slot.handle && slot.instance_id == static_cast<int32_t>(id);
        });
    if (existing == slots_.end()) {
      auto free_slot = std::find_if(slots_.begin(), slots_.end(),
                                    [](const Slot& slot) { return !slot.handle; });
      if (free_slot == slots_.end()) continue;
      auto* gamepad = SDL_OpenGamepad(id);
      if (!gamepad) continue;
      free_slot->handle = gamepad;
      free_slot->instance_id = static_cast<int32_t>(id);
      free_slot->has_state = false;
      existing = free_slot;
      ++connected_count_;
    }

    const auto slot_index = static_cast<uint8_t>(existing - slots_.begin());
    const auto state = ReadState(slot_index,
                                 static_cast<SDL_Gamepad*>(existing->handle));
    const uint64_t now = SDL_GetTicks();
    if (existing->has_state && SameState(existing->last_state, state)) continue;
    if (existing->has_state && now - existing->last_send_tick < 4) continue;
    send(state);
    existing->last_state = state;
    existing->has_state = true;
    existing->last_send_tick = now;
  }
}

}  // namespace crossdesk
