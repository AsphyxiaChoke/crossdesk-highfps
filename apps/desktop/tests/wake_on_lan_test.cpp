#include "tools/wake_on_lan.h"

#include <array>
#include <cstdint>
#include <iostream>
#include <string>

namespace {

bool Expect(bool condition, const char* message) {
  if (!condition) std::cerr << message << "\n";
  return condition;
}

}  // namespace

int main() {
  bool ok = true;
  std::array<uint8_t, 6> mac{};
  ok &= Expect(crossdesk::ParseMacAddress("AA:BB:CC:DD:EE:FF", mac),
               "colon MAC should parse");
  ok &= Expect(mac[0] == 0xaa && mac[5] == 0xff,
               "colon MAC bytes mismatch");
  ok &= Expect(crossdesk::ParseMacAddress("aa-bb-cc-dd-ee-ff", mac),
               "dash MAC should parse");
  ok &= Expect(crossdesk::ParseMacAddress("AABBCCDDEEFF", mac),
               "compact MAC should parse");
  ok &= Expect(!crossdesk::ParseMacAddress("AA:BB:CC:DD:EE", mac),
               "short MAC should be rejected");
  ok &= Expect(!crossdesk::ParseMacAddress("AA:BB:CC:DD:EE:GG", mac),
               "non-hex MAC should be rejected");

  const auto packet = crossdesk::BuildWolMagicPacket({0, 1, 2, 3, 4, 5});
  ok &= Expect(packet.size() == 102, "magic packet size mismatch");
  for (std::size_t index = 0; index < 6; ++index) {
    ok &= Expect(packet[index] == 0xff, "magic packet prefix mismatch");
  }
  for (std::size_t repeat = 0; repeat < 16; ++repeat) {
    for (std::size_t index = 0; index < 6; ++index) {
      ok &= Expect(packet[6 + repeat * 6 + index] == index,
                   "magic packet MAC repetition mismatch");
    }
  }
  return ok ? 0 : 1;
}
