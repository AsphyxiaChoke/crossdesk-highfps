#ifndef CROSSDESK_VIGEM_GAMEPAD_INJECTOR_H_
#define CROSSDESK_VIGEM_GAMEPAD_INJECTOR_H_

#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <utility>

#include <remote_action.h>

namespace crossdesk {

class VigemGamepadInjector {
 public:
  VigemGamepadInjector();
  ~VigemGamepadInjector();

  bool IsDriverAvailable();
  bool Submit(uint64_t controller_id, uint8_t gamepad_index,
              const GamepadState& state);
  void UnplugController(uint64_t controller_id);
  void UnplugAll();

 private:
  bool EnsureBus();
  bool Plug(uint8_t serial);
  void Unplug(uint8_t serial);

  std::mutex mutex_;
  using SlotKey = std::pair<uint64_t, uint8_t>;
  std::map<SlotKey, uint8_t> slots_;
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace crossdesk

#endif
