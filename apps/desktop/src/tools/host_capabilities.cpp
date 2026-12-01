#include "host_capabilities.h"

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <windows.h>
#include <iphlpapi.h>
#endif

namespace crossdesk {
namespace {

#ifdef _WIN32
struct MacCandidate {
  std::string value;
  int score = -1;
};

std::string FormatMac(const BYTE* bytes, ULONG size) {
  if (!bytes || size != 6 || (bytes[0] & 1) != 0 ||
      std::all_of(bytes, bytes + size, [](BYTE b) { return b == 0; })) return {};
  char value[18] = {};
  std::snprintf(value, sizeof(value), "%02X:%02X:%02X:%02X:%02X:%02X",
                static_cast<unsigned>(bytes[0]), static_cast<unsigned>(bytes[1]),
                static_cast<unsigned>(bytes[2]), static_cast<unsigned>(bytes[3]),
                static_cast<unsigned>(bytes[4]), static_cast<unsigned>(bytes[5]));
  return value;
}

bool HasCarrierGradeAddress(const IP_ADAPTER_ADDRESSES& adapter) {
  for (auto* u = adapter.FirstUnicastAddress; u; u = u->Next) {
    if (!u->Address.lpSockaddr || u->Address.lpSockaddr->sa_family != AF_INET) continue;
    const auto* addr = reinterpret_cast<const sockaddr_in*>(u->Address.lpSockaddr);
    if ((ntohl(addr->sin_addr.s_addr) & 0xffc00000u) == 0x64400000u) return true;
  }
  return false;
}
#endif

}  // namespace

std::string GetHostMacAddress() {
#ifdef _WIN32
  ULONG size = 16 * 1024;
  std::vector<BYTE> buffer(size);
  auto* adapters = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data());
  ULONG status = GetAdaptersAddresses(AF_UNSPEC, GAA_FLAG_INCLUDE_GATEWAYS,
                                      nullptr, adapters, &size);
  if (status == ERROR_BUFFER_OVERFLOW) {
    buffer.resize(size);
    adapters = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data());
    status = GetAdaptersAddresses(AF_UNSPEC, GAA_FLAG_INCLUDE_GATEWAYS,
                                  nullptr, adapters, &size);
  }
  if (status != NO_ERROR) return {};

  MacCandidate best;
  for (auto* adapter = adapters; adapter; adapter = adapter->Next) {
    if (adapter->OperStatus != IfOperStatusUp ||
        (adapter->IfType != IF_TYPE_ETHERNET_CSMACD && adapter->IfType != IF_TYPE_IEEE80211) ||
        adapter->PhysicalAddressLength != 6) {
      continue;
    }
    int score = adapter->FirstGatewayAddress ? 1 : 0;
    if (!HasCarrierGradeAddress(*adapter)) score += 2;
    const std::string mac = FormatMac(adapter->PhysicalAddress,
                                       adapter->PhysicalAddressLength);
    if (mac.empty()) continue;
    if (best.value.empty() || score > best.score) best = {mac, score};
  }
  return best.value;
#else
  return {};
#endif
}

bool SupportsPowerActions() {
#ifdef _WIN32
  HANDLE token = nullptr;
  if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY | TOKEN_ADJUST_PRIVILEGES, &token)) return false;
  LUID luid{};
  DWORD size = 0;
  GetTokenInformation(token, TokenPrivileges, nullptr, 0, &size);
  std::vector<BYTE> buffer(size);
  bool found = false;
  if (size && LookupPrivilegeValueW(nullptr, L"SeShutdownPrivilege", &luid) &&
      GetTokenInformation(token, TokenPrivileges, buffer.data(), size, &size)) {
    const auto* privs = reinterpret_cast<const TOKEN_PRIVILEGES*>(buffer.data());
    for (DWORD i = 0; i < privs->PrivilegeCount; ++i) {
      const auto& priv = privs->Privileges[i];
      if (priv.Luid.LowPart == luid.LowPart && priv.Luid.HighPart == luid.HighPart &&
          !(priv.Attributes & SE_PRIVILEGE_REMOVED)) { found = true; break; }
    }
  }
  CloseHandle(token);
  return found;
#else
  return false;
#endif
}

unsigned long RequestHostPowerAction(bool restart) {
#ifdef _WIN32
  HANDLE token = nullptr;
  if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY | TOKEN_ADJUST_PRIVILEGES, &token))
    return GetLastError();
  TOKEN_PRIVILEGES requested{}, previous{};
  requested.PrivilegeCount = 1;
  requested.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
  DWORD size = sizeof(previous);
  DWORD error = ERROR_SUCCESS;
  if (!LookupPrivilegeValueW(nullptr, L"SeShutdownPrivilege", &requested.Privileges[0].Luid)) {
    error = GetLastError();
  } else {
    SetLastError(ERROR_SUCCESS);
    const BOOL adjusted = AdjustTokenPrivileges(token, FALSE, &requested, sizeof(previous), &previous, &size);
    error = GetLastError();
    if (adjusted && error == ERROR_SUCCESS) {
      if (!InitiateSystemShutdownExW(nullptr, nullptr, 3, TRUE, restart ? TRUE : FALSE,
              SHTDN_REASON_MAJOR_APPLICATION | SHTDN_REASON_FLAG_PLANNED)) error = GetLastError();
      AdjustTokenPrivileges(token, FALSE, &previous, 0, nullptr, nullptr);
    }
  }
  CloseHandle(token);
  return error;
#else
  (void)restart;
  return 1;
#endif
}

bool SupportsYuv444Encoding() {
  // NVENC capability probing is performed by the encoder. Keep the advertised
  // bit conservative until a CUDA/NVENC context confirms the capability.
  return false;
}

}  // namespace crossdesk
