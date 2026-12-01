#ifndef CROSSDESK_WAKE_ON_LAN_H_
#define CROSSDESK_WAKE_ON_LAN_H_

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace crossdesk {

struct WakeOnLanResult {
  bool sent = false;
  std::string error;

  operator bool() const { return sent; }
};

bool ParseMacAddress(std::string_view text, std::array<uint8_t, 6>& out);
std::array<uint8_t, 102> BuildWolMagicPacket(
    const std::array<uint8_t, 6>& mac);
WakeOnLanResult SendWakeOnLan(std::string_view mac_text,
                              std::string_view broadcast_ip = {});

}  // namespace crossdesk

#endif
