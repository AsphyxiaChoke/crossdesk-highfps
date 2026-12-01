#ifndef CROSSDESK_GAMEPAD_CONTROLLER_H_
#define CROSSDESK_GAMEPAD_CONTROLLER_H_

#include <array>
#include <cstdint>
#include <functional>

#include <remote_action.h>

namespace crossdesk {

class GamepadController {
 public:
  using Send = std::function<void(const GamepadState&)>;

  GamepadController();
  ~GamepadController();

  void SetAvailable(bool available);
  void Tick(bool enabled, bool focused, bool remote_supported, const Send& send);
  void Release(const Send& send);
  int ConnectedCount() const { return connected_count_; }

 private:
  struct Slot {
    void* handle = nullptr;
    int32_t instance_id = 0;
    GamepadState last_state{};
    bool has_state = false;
    uint64_t last_send_tick = 0;
  };

  std::array<Slot, 4> slots_{};
  bool available_ = false;
  int connected_count_ = 0;
};

}  // namespace crossdesk

#endif
