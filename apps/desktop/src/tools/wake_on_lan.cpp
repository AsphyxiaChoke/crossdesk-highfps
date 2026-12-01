#include "wake_on_lan.h"

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstdint>
#include <cstring>
#include <set>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <iphlpapi.h>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#else
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace crossdesk {
namespace {

int HexValue(char value) {
  if (value >= '0' && value <= '9') return value - '0';
  if (value >= 'A' && value <= 'F') return value - 'A' + 10;
  if (value >= 'a' && value <= 'f') return value - 'a' + 10;
  return -1;
}

bool ParseHexPair(char high, char low, uint8_t& output) {
  const int high_value = HexValue(high);
  const int low_value = HexValue(low);
  if (high_value < 0 || low_value < 0) return false;
  output = static_cast<uint8_t>((high_value << 4) | low_value);
  return true;
}

#ifdef _WIN32
bool IsExcludedNetwork(uint32_t host_address) {
  const uint32_t first = ntohl(host_address);
  return (first & 0xffc00000u) == 0x64400000u ||
         (first & 0xff000000u) == 0x7f000000u;
}

void AppendInterfaceBroadcasts(std::vector<uint32_t>& addresses) {
  ULONG size = 16 * 1024;
  std::vector<uint8_t> buffer(size);
  auto* adapters =
      reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data());
  ULONG status = GetAdaptersAddresses(AF_INET, GAA_FLAG_INCLUDE_PREFIX, nullptr,
                                      adapters, &size);
  if (status == ERROR_BUFFER_OVERFLOW) {
    buffer.resize(size);
    adapters = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data());
    status = GetAdaptersAddresses(AF_INET, GAA_FLAG_INCLUDE_PREFIX, nullptr,
                                  adapters, &size);
  }
  if (status != NO_ERROR) return;

  for (auto* adapter = adapters; adapter; adapter = adapter->Next) {
    if (adapter->OperStatus != IfOperStatusUp ||
        adapter->IfType == IF_TYPE_SOFTWARE_LOOPBACK ||
        adapter->IfType == IF_TYPE_TUNNEL ||
        adapter->PhysicalAddressLength != 6) {
      continue;
    }
    for (auto* unicast = adapter->FirstUnicastAddress; unicast;
         unicast = unicast->Next) {
      if (!unicast->Address.lpSockaddr ||
          unicast->Address.lpSockaddr->sa_family != AF_INET ||
          unicast->OnLinkPrefixLength > 32) {
        continue;
      }
      const auto* address =
          reinterpret_cast<const sockaddr_in*>(unicast->Address.lpSockaddr);
      if (IsExcludedNetwork(address->sin_addr.s_addr)) continue;
      const uint32_t host_address = ntohl(address->sin_addr.s_addr);
      const uint32_t mask =
          unicast->OnLinkPrefixLength == 0
              ? 0u
              : 0xffffffffu << (32 - unicast->OnLinkPrefixLength);
      const uint32_t broadcast = htonl(host_address | ~mask);
      addresses.push_back(broadcast);
    }
  }
}
#else
void AppendInterfaceBroadcasts(std::vector<uint32_t>& addresses) {
  struct ifaddrs* list = nullptr;
  if (getifaddrs(&list) != 0) return;
  for (auto* item = list; item; item = item->ifa_next) {
    if (!item->ifa_addr || !(item->ifa_flags & IFF_UP) ||
        (item->ifa_flags & IFF_LOOPBACK) ||
        item->ifa_addr->sa_family != AF_INET) {
      continue;
    }
    const auto* address =
        reinterpret_cast<const sockaddr_in*>(item->ifa_addr);
    const auto* netmask =
        reinterpret_cast<const sockaddr_in*>(item->ifa_netmask);
    if (!netmask) continue;
    addresses.push_back(address->sin_addr.s_addr | ~netmask->sin_addr.s_addr);
  }
  freeifaddrs(list);
}
#endif

}  // namespace

bool ParseMacAddress(std::string_view text, std::array<uint8_t, 6>& out) {
  std::array<uint8_t, 6> parsed{};
  if (text.size() == 17) {
    const char separator = text[2];
    if (separator != ':' && separator != '-') return false;
    for (std::size_t index = 0; index < 6; ++index) {
      const std::size_t offset = index * 3;
      if (index != 0 && text[offset - 1] != separator) {
        return false;
      }
      if (!ParseHexPair(text[offset], text[offset + 1], parsed[index]))
        return false;
    }
  } else if (text.size() == 12) {
    for (std::size_t index = 0; index < 6; ++index) {
      if (!ParseHexPair(text[index * 2], text[index * 2 + 1], parsed[index]))
        return false;
    }
  } else {
    return false;
  }
  out = parsed;
  return true;
}

std::array<uint8_t, 102> BuildWolMagicPacket(
    const std::array<uint8_t, 6>& mac) {
  std::array<uint8_t, 102> packet{};
  packet.fill(0xff);
  for (std::size_t repeat = 0; repeat < 16; ++repeat) {
    std::copy(mac.begin(), mac.end(), packet.begin() + 6 + repeat * 6);
  }
  return packet;
}

WakeOnLanResult SendWakeOnLan(std::string_view mac_text,
                              std::string_view broadcast_ip) {
  std::array<uint8_t, 6> mac{};
  if (!ParseMacAddress(mac_text, mac)) {
    return {false, "invalid MAC address"};
  }

#ifdef _WIN32
  WSADATA wsa_data{};
  if (WSAStartup(MAKEWORD(2, 2), &wsa_data) != 0) {
    return {false, "WSAStartup failed"};
  }
#endif

  const auto cleanup = [&] {
#ifdef _WIN32
    WSACleanup();
#endif
  };

  const auto packet = BuildWolMagicPacket(mac);
#ifdef _WIN32
  const SOCKET socket_handle = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (socket_handle == INVALID_SOCKET) {
    cleanup();
    return {false, "socket failed"};
  }
#else
  const int socket_handle = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (socket_handle < 0) {
    cleanup();
    return {false, std::strerror(errno)};
  }
#endif

  int enabled = 1;
  if (setsockopt(socket_handle, SOL_SOCKET, SO_BROADCAST,
                 reinterpret_cast<const char*>(&enabled),
                 sizeof(enabled)) != 0) {
#ifdef _WIN32
    closesocket(socket_handle);
#else
    close(socket_handle);
#endif
    cleanup();
    return {false, "SO_BROADCAST failed"};
  }

  std::vector<uint32_t> targets;
  targets.push_back(INADDR_BROADCAST);
  AppendInterfaceBroadcasts(targets);
  if (!broadcast_ip.empty()) {
    in_addr explicit_address{};
    const std::string target_text(broadcast_ip);
    if (inet_pton(AF_INET, target_text.c_str(), &explicit_address) != 1) {
#ifdef _WIN32
      closesocket(socket_handle);
#else
      close(socket_handle);
#endif
      cleanup();
      return {false, "invalid broadcast IPv4 address"};
    }
    targets.push_back(explicit_address.s_addr);
  }

  std::set<std::pair<uint32_t, uint16_t>> sent_targets;
  std::string last_error;
  bool sent = false;
  for (const uint32_t target : targets) {
    if (target == 0) continue;
    for (const uint16_t port : {uint16_t(9), uint16_t(7)}) {
      if (!sent_targets.insert({target, port}).second) continue;
      sockaddr_in destination{};
      destination.sin_family = AF_INET;
      destination.sin_addr.s_addr = target;
      destination.sin_port = htons(port);
      const int result = sendto(
          socket_handle, reinterpret_cast<const char*>(packet.data()),
          static_cast<int>(packet.size()), 0,
          reinterpret_cast<const sockaddr*>(&destination),
          sizeof(destination));
      if (result == static_cast<int>(packet.size())) {
        sent = true;
      } else {
#ifdef _WIN32
        last_error = "sendto failed: " + std::to_string(WSAGetLastError());
#else
        last_error = std::strerror(errno);
#endif
      }
    }
  }
#ifdef _WIN32
  closesocket(socket_handle);
#else
  close(socket_handle);
#endif
  cleanup();
  return sent ? WakeOnLanResult{true, {}} :
                WakeOnLanResult{false, last_error.empty() ? "send failed"
                                                          : last_error};
}

}  // namespace crossdesk
