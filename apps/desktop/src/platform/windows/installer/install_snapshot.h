#pragma once

#include <windows.h>
#include <array>
#include <vector>

namespace {
// 只在已停服的替换窗口内保存注册命令实际会改变的 SCM 字段。
struct ServiceSnapshot {
  SC_HANDLE manager = nullptr;
  bool existed = false;
  alignas(QUERY_SERVICE_CONFIGW) BYTE config[8192]{};
  alignas(SERVICE_FAILURE_ACTIONSW) BYTE recovery[8192]{};
  alignas(SECURITY_DESCRIPTOR) BYTE acl[8192]{};
  SERVICE_DELAYED_AUTO_START_INFO delayed{};
  ~ServiceSnapshot() { if (manager) CloseServiceHandle(manager); }

  bool Save() {
    manager = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
    if (!manager) return false;
    auto service = OpenServiceW(manager, L"CrossDeskService", SERVICE_QUERY_CONFIG | SERVICE_QUERY_STATUS | READ_CONTROL);
    if (!service) return GetLastError() == ERROR_SERVICE_DOES_NOT_EXIST;
    DWORD size = 0;
    SERVICE_STATUS status{};
    existed = true;
    const bool ok = QueryServiceStatus(service, &status) && status.dwCurrentState == SERVICE_STOPPED &&
        QueryServiceConfigW(service, reinterpret_cast<QUERY_SERVICE_CONFIGW*>(config), sizeof(config), &size) &&
        QueryServiceConfig2W(service, SERVICE_CONFIG_FAILURE_ACTIONS, recovery, sizeof(recovery), &size) &&
        QueryServiceConfig2W(service, SERVICE_CONFIG_DELAYED_AUTO_START_INFO,
                             reinterpret_cast<BYTE*>(&delayed), sizeof(delayed), &size) &&
        QueryServiceObjectSecurity(service, DACL_SECURITY_INFORMATION, acl, sizeof(acl), &size);
    CloseServiceHandle(service);
    return ok;
  }

  bool StopAndRestore() {
    auto service = OpenServiceW(manager, L"CrossDeskService", SERVICE_QUERY_STATUS | SERVICE_STOP |
        (existed ? SERVICE_CHANGE_CONFIG | SERVICE_START | WRITE_DAC : DELETE));
    if (!service) return !existed && GetLastError() == ERROR_SERVICE_DOES_NOT_EXIST;
    SERVICE_STATUS status{};
    const auto limit = GetTickCount64() + 15000;
    bool stopped = false;
    while (QueryServiceStatus(service, &status)) {
      if (status.dwCurrentState == SERVICE_STOPPED) { stopped = true; break; }
      if (GetTickCount64() >= limit) break;
      if (status.dwCurrentState != SERVICE_STOP_PENDING) ControlService(service, SERVICE_CONTROL_STOP, &status);
      Sleep(100);
    }
    bool ok = stopped;
    if (stopped && !existed) ok = DeleteService(service);
    if (stopped && existed) {
      auto* original = reinterpret_cast<QUERY_SERVICE_CONFIGW*>(config);
      auto* actions = reinterpret_cast<SERVICE_FAILURE_ACTIONSW*>(recovery);
      SC_ACTION none{};
      if (!actions->cActions) actions->lpsaActions = &none;
      ok = ChangeServiceConfigW(service, SERVICE_NO_CHANGE, original->dwStartType, SERVICE_NO_CHANGE,
                                original->lpBinaryPathName, nullptr, nullptr, nullptr, nullptr, nullptr,
                                original->lpDisplayName);
      if (original->dwStartType == SERVICE_AUTO_START &&
          !ChangeServiceConfig2W(service, SERVICE_CONFIG_DELAYED_AUTO_START_INFO, &delayed)) ok = false;
      if (!ChangeServiceConfig2W(service, SERVICE_CONFIG_FAILURE_ACTIONS, actions)) ok = false;
      if (!SetServiceObjectSecurity(service, DACL_SECURITY_INFORMATION, acl)) ok = false;
    }
    CloseServiceHandle(service);
    return ok;
  }
};

// NSIS 仅修改下面列出的值。保存类型和原始字节，不能覆盖键下的其他设置。
struct RegistryValue {
  HKEY root;
  const wchar_t* path;
  REGSAM view;
  const wchar_t* name;
  bool existed = false;
  DWORD type = 0;
  std::vector<BYTE> bytes;

  bool Save() {
    HKEY key{};
    auto code = RegOpenKeyExW(root, path, 0, KEY_QUERY_VALUE | view, &key);
    if (code != ERROR_SUCCESS) return code == ERROR_FILE_NOT_FOUND;
    DWORD size = 0;
    code = RegQueryValueExW(key, name, nullptr, &type, nullptr, &size);
    if (code == ERROR_SUCCESS) {
      existed = true;
      bytes.resize(size);
      code = RegQueryValueExW(key, name, nullptr, &type, bytes.data(), &size);
    }
    RegCloseKey(key);
    return code == ERROR_SUCCESS || (!existed && code == ERROR_FILE_NOT_FOUND);
  }
  bool Restore() const {
    HKEY key{};
    auto code = RegOpenKeyExW(root, path, 0, KEY_SET_VALUE | view, &key);
    if (code != ERROR_SUCCESS) return !existed && code == ERROR_FILE_NOT_FOUND;
    code = existed ? RegSetValueExW(key, name, 0, type, bytes.data(), static_cast<DWORD>(bytes.size()))
                   : RegDeleteValueW(key, name);
    RegCloseKey(key);
    return code == ERROR_SUCCESS || (!existed && code == ERROR_FILE_NOT_FOUND);
  }
};

struct InstallSnapshot {
  ServiceSnapshot service;
  std::vector<RegistryValue> values;
  bool Save() {
    if (!service.Save()) return false;
    constexpr auto com = LR"(Software\Classes\CLSID\{FBEC31A3-7425-4EB0-9A95-C0F61B79CF3A}\InprocServer32)";
    constexpr auto provider = LR"(Software\Microsoft\Windows\CurrentVersion\Authentication\Credential Providers\{FBEC31A3-7425-4EB0-9A95-C0F61B79CF3A})";
    constexpr auto uninstall = LR"(Software\Microsoft\Windows\CurrentVersion\Uninstall\CrossDesk)";
    values = {{HKEY_LOCAL_MACHINE, com, 0, L""}, {HKEY_LOCAL_MACHINE, com, 0, L"ThreadingModel"},
              {HKEY_LOCAL_MACHINE, provider, 0, L""}, {HKEY_CURRENT_USER, L"Software\\CrossDesk", 0, L"InstallDir"}};
    for (auto name : {L"DisplayName", L"UninstallString", L"DisplayVersion", L"InstallLocation", L"Publisher",
                      L"URLInfoAbout", L"URLUpdateInfo", L"HelpLink", L"DisplayIcon", L"NoModify", L"NoRepair"})
      values.push_back({HKEY_LOCAL_MACHINE, uninstall, KEY_WOW64_32KEY, name});
    for (auto& value : values) if (!value.Save()) return false;
    return true;
  }
  bool Rollback() {
    bool ok = service.StopAndRestore();
    for (auto it = values.rbegin(); it != values.rend(); ++it)
      if (!it->Restore()) ok = false;
    return ok;
  }
};

bool SameDesktopUser() {
  DWORD pid = 0;
  if (!GetWindowThreadProcessId(GetShellWindow(), &pid)) return false;
  HANDLE shell = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
  if (!shell) return false;
  const auto get_user = [](HANDLE process, BYTE* user) {
    HANDLE token = nullptr;
    DWORD size = 0;
    if (!OpenProcessToken(process, TOKEN_QUERY, &token)) return false;
    const bool valid = GetTokenInformation(token, TokenUser, user, 512, &size);
    CloseHandle(token);
    return valid;
  };
  alignas(TOKEN_USER) BYTE a[512]{}, b[512]{};
  const bool same = get_user(GetCurrentProcess(), a) && get_user(shell, b) &&
      EqualSid(reinterpret_cast<TOKEN_USER*>(a)->User.Sid, reinterpret_cast<TOKEN_USER*>(b)->User.Sid);
  CloseHandle(shell);
  return same;
}
}  // namespace
