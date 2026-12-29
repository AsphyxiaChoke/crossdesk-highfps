#include "gui/features/updater/personal_update_platform.h"
#include <openssl/x509v3.h>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <knownfolders.h>
#include <shellapi.h>
#include <sddl.h>
#include <shlobj.h>
#include <wincrypt.h>
#include <winhttp.h>

#include <chrono>
#include <condition_variable>
#include <mutex>

namespace crossdesk::personal_update {
namespace {

namespace fs = std::filesystem;

class InternetHandle {
 public:
  explicit InternetHandle(HINTERNET handle) : handle_(handle) {}
  ~InternetHandle() { if (handle_) WinHttpCloseHandle(handle_); }
  InternetHandle(const InternetHandle&) = delete;
  InternetHandle& operator=(const InternetHandle&) = delete;
  HINTERNET get() const { return handle_; }

 private:
  HINTERNET handle_;
};

class Request {
 public:
  explicit Request(HINTERNET handle) : handle_(handle) {}
  ~Request() {
    if (!handle_) return;
    WinHttpCloseHandle(handle_);
    if (!callback_set_) return;
    // HANDLE_CLOSING 是最终回调。在它之前保留请求上下文和读缓冲。
    std::unique_lock lock(mutex_);
    changed_.wait(lock, [&] { return closed_; });
  }
  HINTERNET get() const { return handle_; }

  bool SetCallback() {
    DWORD_PTR context = reinterpret_cast<DWORD_PTR>(this);
    if (!WinHttpSetOption(handle_, WINHTTP_OPTION_CONTEXT_VALUE, &context, sizeof(context)))
      return false;
    callback_set_ = WinHttpSetStatusCallback(
        handle_, Callback, WINHTTP_CALLBACK_FLAG_HANDLES | WINHTTP_CALLBACK_FLAG_ALL_COMPLETIONS,
        0) != WINHTTP_INVALID_STATUS_CALLBACK;
    return callback_set_;
  }

  bool Wait(const std::atomic<bool>& cancelled, DWORD expected, DWORD& value, Result& result) {
    std::unique_lock lock(mutex_);
    while (!completed_ && !cancelled.load())
      changed_.wait_for(lock, std::chrono::milliseconds(40));
    if (cancelled.load()) {
      result.error = Error::Cancelled;
      return false;
    }
    completed_ = false;
    if (status_ != expected) {
      result.error = Error::Network;
      result.native_error = value_;
      return false;
    }
    value = value_;
    return true;
  }

 private:
  static void CALLBACK Callback(HINTERNET, DWORD_PTR context, DWORD status,
                                void* info, DWORD length) {
    if (!context) return;
    auto& request = *reinterpret_cast<Request*>(context);
    std::lock_guard lock(request.mutex_);
    if (status == WINHTTP_CALLBACK_STATUS_HANDLE_CLOSING) {
      request.closed_ = true;
    } else if (status == WINHTTP_CALLBACK_STATUS_REQUEST_ERROR ||
               status == WINHTTP_CALLBACK_STATUS_SENDREQUEST_COMPLETE ||
               status == WINHTTP_CALLBACK_STATUS_HEADERS_AVAILABLE ||
               status == WINHTTP_CALLBACK_STATUS_READ_COMPLETE) {
      request.status_ = status;
      request.value_ = status == WINHTTP_CALLBACK_STATUS_REQUEST_ERROR
          ? static_cast<const WINHTTP_ASYNC_RESULT*>(info)->dwError : length;
      request.completed_ = true;
    } else {
      return;
    }
    request.changed_.notify_one();
  }

  HINTERNET handle_;
  bool callback_set_ = false;
  std::mutex mutex_;
  std::condition_variable changed_;
  bool closed_ = false;
  bool completed_ = false;
  DWORD status_ = 0;
  DWORD value_ = 0;
};

bool VerifyServerIpSan(HINTERNET request, const std::string& host) {
  PCCERT_CONTEXT certificate = nullptr;
  DWORD size = sizeof(certificate);
  if (!WinHttpQueryOption(request, WINHTTP_OPTION_SERVER_CERT_CONTEXT, &certificate, &size) ||
      !certificate) return false;
  const unsigned char* encoded = certificate->pbCertEncoded;
  X509* parsed = d2i_X509(nullptr, &encoded, certificate->cbCertEncoded);
  // WinHTTP 仍负责信任链和有效期；这里要求实际的 IP SAN，避免回落到 CN。
  const bool matches = parsed && X509_check_ip_asc(parsed, host.c_str(), 0) == 1;
  X509_free(parsed);
  CertFreeCertificateContext(certificate);
  return matches;
}

template <class Consume>
Result StreamResponse(std::string_view name, bool manifest, const std::atomic<bool>& cancelled,
                      Consume consume) {
  if (cancelled.load()) return {Error::Cancelled};
  InternetHandle session(WinHttpOpen(L"CrossDesk Personal OTA", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                     WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, WINHTTP_FLAG_ASYNC));
  if (!session.get()) return {Error::Network, GetLastError()};
  DWORD protocols = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2 | WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3;
  if (!WinHttpSetOption(session.get(), WINHTTP_OPTION_SECURE_PROTOCOLS, &protocols, sizeof(protocols))) {
    if (GetLastError() != ERROR_INVALID_PARAMETER) return {Error::Network, GetLastError()};
    protocols = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
    if (!WinHttpSetOption(session.get(), WINHTTP_OPTION_SECURE_PROTOCOLS, &protocols, sizeof(protocols)))
      return {Error::Network, GetLastError()};
  }
  if (!WinHttpSetTimeouts(session.get(), 5000, manifest ? 5000 : 15000, 5000, manifest ? 10000 : 30000))
    return {Error::Network, GetLastError()};

  // 连接的主机与路径由固定源和已校验的文件名生成，不采用 URL 中的任意地址。
  const std::string host(kOrigin.substr(8));
  const std::wstring wide_host(host.begin(), host.end());
  const std::string path = std::string(kReleasePath) + std::string(name);
  const std::wstring wide_path(path.begin(), path.end());
  InternetHandle connection(WinHttpConnect(session.get(), wide_host.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0));
  if (!connection.get()) return {Error::Network, GetLastError()};
  std::array<char, 64 * 1024> buffer;
  DWORD flags = WINHTTP_FLAG_SECURE;
  if (manifest) flags |= WINHTTP_FLAG_REFRESH;
  Request request(WinHttpOpenRequest(connection.get(), L"GET", wide_path.c_str(), nullptr,
                                     WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags));
  if (!request.get()) return {Error::Network, GetLastError()};
  DWORD redirect = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
  DWORD disabled = WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION;
  if (!WinHttpSetOption(request.get(), WINHTTP_OPTION_REDIRECT_POLICY, &redirect, sizeof(redirect)) ||
      !WinHttpSetOption(request.get(), WINHTTP_OPTION_DISABLE_FEATURE, &disabled, sizeof(disabled)) ||
      !request.SetCallback()) return {Error::Network, GetLastError()};

  Result result;
  DWORD value = 0;
  if (!WinHttpSendRequest(request.get(), manifest ? L"Cache-Control: no-cache\r\n" : WINHTTP_NO_ADDITIONAL_HEADERS,
                          manifest ? static_cast<DWORD>(-1) : 0,
                          WINHTTP_NO_REQUEST_DATA, 0, 0, reinterpret_cast<DWORD_PTR>(&request)))
    return {Error::Network, GetLastError()};
  if (!request.Wait(cancelled, WINHTTP_CALLBACK_STATUS_SENDREQUEST_COMPLETE, value, result)) return result;
  if (!WinHttpReceiveResponse(request.get(), nullptr)) return {Error::Network, GetLastError()};
  if (!request.Wait(cancelled, WINHTTP_CALLBACK_STATUS_HEADERS_AVAILABLE, value, result)) return result;
  if (!VerifyServerIpSan(request.get(), host)) return {Error::Network, ERROR_WINHTTP_SECURE_FAILURE};

  DWORD length = sizeof(result.http_status);
  if (!WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                           WINHTTP_HEADER_NAME_BY_INDEX, &result.http_status, &length, WINHTTP_NO_HEADER_INDEX))
    return {Error::Network, GetLastError()};
  if (result.http_status != 200) {
    result.error = Error::Network;
    return result;
  }
  while (!cancelled.load()) {
    if (!WinHttpReadData(request.get(), buffer.data(), static_cast<DWORD>(buffer.size()), nullptr))
      return {Error::Network, GetLastError(), result.http_status};
    if (!request.Wait(cancelled, WINHTTP_CALLBACK_STATUS_READ_COMPLETE, value, result) || value == 0)
      return result;
    result.error = consume(buffer.data(), value);
    if (result.error != Error::None) return result;
  }
  result.error = Error::Cancelled;
  return result;
}

fs::path ExecutablePath() {
  std::wstring result(32768, L'\0');
  const auto length = GetModuleFileNameW(nullptr, result.data(), static_cast<DWORD>(result.size()));
  if (length == 0 || length >= result.size()) return {};
  result.resize(length);
  return result;
}

fs::path UpdateDownloadDirectory() {
#if defined(CROSSDESK_PORTABLE) && CROSSDESK_PORTABLE
  const auto exe = ExecutablePath();
  if (exe.empty()) return {};
  return exe.parent_path() / L"updates";
#else
  PWSTR local = nullptr;
  if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local))) return {};
  fs::path directory = fs::path(local) / L"CrossDesk" / L"updates";
  CoTaskMemFree(local);
  return directory;
#endif
}

bool IsPlainDirectory(const fs::path& path) {
  const DWORD flags = GetFileAttributesW(path.c_str());
  return flags != INVALID_FILE_ATTRIBUTES && (flags & FILE_ATTRIBUTE_DIRECTORY) &&
         !(flags & FILE_ATTRIBUTE_REPARSE_POINT);
}

Result FromVerification(Verification verification) {
  switch (verification) {
    case Verification::Valid: return {};
    case Verification::Mismatch: return {Error::Integrity};
    case Verification::Cancelled: return {Error::Cancelled};
    case Verification::FileError: return {Error::Storage};
  }
  return {Error::Storage};
}

}  // namespace

Result HttpGetText(std::string& body, const std::atomic<bool>& cancelled) {
  body.clear();
  return StreamResponse(kManifestName, true, cancelled, [&](const char* data, DWORD size) {
    if (body.size() + size > kManifestLimit) return Error::Manifest;
    body.append(data, size);
    return Error::None;
  });
}

Result DownloadVerifiedFile(const Artifact& artifact, Progress& progress, fs::path& file) {
  file.clear();
  if (!ValidFileName(artifact.file_name, kCurrentChannel) ||
      artifact.url != ArtifactUrl(artifact.file_name) ||
      artifact.size == 0 || artifact.size > kArtifactLimit) return {Error::Manifest};
  const auto directory = UpdateDownloadDirectory();
  if (directory.empty()) return {Error::Storage};
  std::error_code filesystem_error;
  fs::create_directories(directory, filesystem_error);
  if (filesystem_error || !IsPlainDirectory(directory)) return {Error::Storage};
  const auto destination = directory / fs::path(artifact.file_name);
  auto part = destination;
  part += L"." + std::to_wstring(GetCurrentProcessId()) + L".part";
  HANDLE output = CreateFileW(part.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
  if (output == INVALID_HANDLE_VALUE) return {Error::Storage, GetLastError()};

  uint64_t received = 0;
  auto result = StreamResponse(artifact.file_name, false, progress.cancelled,
                               [&](const char* data, DWORD size) {
    if (size > artifact.size - received) return Error::Integrity;
    DWORD written = 0;
    if (!WriteFile(output, data, size, &written, nullptr) || written != size) return Error::Storage;
    received += written;
    progress.received.store(received);
    return Error::None;
  });
  if (result.error == Error::None && !FlushFileBuffers(output)) result = {Error::Storage, GetLastError()};
  CloseHandle(output);
  if (result.error == Error::None) {
    progress.verifying.store(true);
    result = FromVerification(VerifyDownloadedFile(part, artifact, progress.cancelled));
  }
  if (result.error == Error::None && progress.cancelled.load()) result.error = Error::Cancelled;
  if (result.error == Error::None) {
    if (MoveFileExW(part.c_str(), destination.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
      file = destination;
      return {};
    }
    result = {Error::Storage, GetLastError()};
  }
  fs::remove(part, filesystem_error);
  if (filesystem_error) return {Error::Storage, static_cast<unsigned long>(filesystem_error.value())};
  return result;
}

void CleanupStaleUpdateFiles(const VersionKey& local, const std::atomic<bool>& cancelled) {
  const auto directory = UpdateDownloadDirectory();
  if (directory.empty() || !IsPlainDirectory(directory)) return;
  std::error_code error;
  for (fs::directory_iterator iter(directory, error), end; !error && iter != end && !cancelled.load();
       iter.increment(error)) {
    const auto& path = iter->path();
    const DWORD attributes = GetFileAttributesW(path.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES ||
        (attributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY))) continue;
    const auto wide_name = path.filename().native();
    if (wide_name.find_first_not_of(L"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-") !=
        std::wstring::npos) continue;
    const auto name = path.filename().string();
    const std::string_view prefix = kCurrentChannel == Channel::Installer
        ? "crossdesk-win-x64-v" : "crossdesk-win-x64-portable-v";
    if (name.compare(0, prefix.size(), prefix) != 0) continue;
    if (path.extension() == L".part") {
      // 只清理过期的暂存文件，避免碰到另一 Windows 会话正在下载的包。
      std::error_code time_error;
      const auto modified = fs::last_write_time(path, time_error);
      if (time_error || fs::file_time_type::clock::now() - modified < std::chrono::hours(24))
        continue;
      DeleteFileW(path.c_str());
    } else if (kCurrentChannel == Channel::Installer && ValidFileName(name, kCurrentChannel)) {
      auto version = std::string_view(name).substr(prefix.size(), name.size() - prefix.size() - 4);
      const auto date_pos = version.rfind('-');
      if (date_pos == std::string_view::npos || version.size() < date_pos + 9) continue;
      const auto key = LocalVersion(version.substr(0, date_pos), version.substr(date_pos + 1));
      if (key && *key <= local) DeleteFileW(path.c_str());
    }
  }
}

bool RevealFileInExplorer(const fs::path& file) {
  if (file.empty()) return false;
  const std::wstring parameters = L"/select,\"" + file.native() + L"\"";
  return reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", L"explorer.exe", parameters.c_str(),
                                                 nullptr, SW_SHOWNORMAL)) > 32;
}

bool InstallationBlocksAdmission(const wchar_t* name) {
  HANDLE event = OpenEventW(SYNCHRONIZE, FALSE, name);
  if (!event) return GetLastError() != ERROR_FILE_NOT_FOUND;
  const DWORD result = WaitForSingleObject(event, 0);
  CloseHandle(event);
  return result != WAIT_TIMEOUT;
}

HostServiceState QueryHostService() {
  SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
  if (!scm) return HostServiceState::Unknown;
  SC_HANDLE service = OpenServiceW(scm, L"CrossDeskService", SERVICE_QUERY_STATUS);
  auto state = HostServiceState::Unknown;
  if (!service && GetLastError() == ERROR_SERVICE_DOES_NOT_EXIST) state = HostServiceState::NotInstalled;
  if (service) {
    SERVICE_STATUS status{};
    if (QueryServiceStatus(service, &status)) {
      if (status.dwCurrentState == SERVICE_STOPPED) state = HostServiceState::Stopped;
      if (status.dwCurrentState == SERVICE_RUNNING) state = HostServiceState::Running;
    }
    CloseServiceHandle(service);
  }
  CloseServiceHandle(scm);
  return state;
}

InstallationGate::~InstallationGate() { Finish(false); }

bool InstallationGate::Begin(const wchar_t* name) {
  if (event_) return false;
  // 前端和 SYSTEM 宿主共用门禁，只有管理员和 SYSTEM 可以操作。
  PSECURITY_DESCRIPTOR descriptor = nullptr;
  if (std::wstring_view(name).starts_with(L"Global\\") &&
      !ConvertStringSecurityDescriptorToSecurityDescriptorW(
          L"D:P(A;;GA;;;SY)(A;;GA;;;BA)", SDDL_REVISION_1, &descriptor, nullptr)) return false;
  SECURITY_ATTRIBUTES security{sizeof(security), descriptor, FALSE};
  SetLastError(ERROR_SUCCESS);
  HANDLE event = CreateEventW(descriptor ? &security : nullptr, TRUE, TRUE, name);
  const DWORD error = GetLastError();
  if (descriptor) LocalFree(descriptor);
  if (!event) return false;
  if (error == ERROR_ALREADY_EXISTS) {
    CloseHandle(event);
    return false;
  }
  event_ = event;
  return true;
}

void InstallationGate::Finish(bool installer_took_over) {
  if (!event_) return;
  if (!installer_took_over) ResetEvent(event_);
  CloseHandle(event_);
  event_ = nullptr;
}

#if !defined(CROSSDESK_PORTABLE) || !CROSSDESK_PORTABLE
static bool RegisteredInstallDirectory(const fs::path& directory) {
  constexpr auto key = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\CrossDesk";
  bool found = false;
  for (const DWORD view : {RRF_SUBKEY_WOW6432KEY, RRF_SUBKEY_WOW6464KEY}) {
    wchar_t value[32768]{};
    DWORD size = sizeof(value);
    const auto result = RegGetValueW(HKEY_LOCAL_MACHINE, key, L"InstallLocation",
                                     RRF_RT_REG_SZ | view, nullptr, value, &size);
    if (result == ERROR_FILE_NOT_FOUND || result == ERROR_PATH_NOT_FOUND) continue;
    if (result != ERROR_SUCCESS ||
        _wcsicmp(directory.lexically_normal().c_str(), fs::path(value).lexically_normal().c_str()) != 0)
      return false;
    found = true;
  }
  return found;
}

bool IsRegisteredInstallDirectory() {
  const auto exe = ExecutablePath();
  return !exe.empty() && RegisteredInstallDirectory(exe.parent_path());
}

Result LaunchVerifiedInstaller(const Artifact& artifact, const fs::path& file,
                               const std::atomic<bool>& cancelled) {
  const auto exe = ExecutablePath();
  if (exe.empty() || !RegisteredInstallDirectory(exe.parent_path()) ||
      !ValidFileName(artifact.file_name, Channel::Installer) ||
      file != UpdateDownloadDirectory() / fs::path(artifact.file_name))
    return {Error::Launch};
  // 重试授权也要重算哈希，锁住已核验路径直到安装器成功启动。
  HANDLE lock = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                           FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
  if (lock == INVALID_HANDLE_VALUE) return {Error::Storage, GetLastError()};
  BY_HANDLE_FILE_INFORMATION info{};
  auto check = Verification::FileError;
  if (GetFileInformationByHandle(lock, &info) &&
      !(info.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY)))
    check = VerifyFile(file, artifact, cancelled);
  if (check != Verification::Valid || cancelled.load()) {
    CloseHandle(lock);
    if (check == Verification::Mismatch && !DeleteFileW(file.c_str()))
      return {Error::Storage, GetLastError()};
    if (cancelled.load()) return {Error::Cancelled};
    return FromVerification(check);
  }

  // NSIS 的 /D= 必须是最后一项，含空格时也不能加引号。
  const auto pid = std::to_wstring(GetCurrentProcessId());
  const auto ready_name = L"Local\\CrossDeskOtaReady-v1-" + pid;
  HANDLE ready = CreateEventW(nullptr, TRUE, FALSE, ready_name.c_str());
  if (!ready) {
    const DWORD error = GetLastError();
    CloseHandle(lock);
    return {Error::Launch, error};
  }
  const std::wstring parameters = L"/S /CROSSDESK_OTA /OTA_HANDOFF /OTA_PARENT=" +
      pid + L" /D=" + exe.parent_path().native();
  SHELLEXECUTEINFOW shell{};
  shell.cbSize = sizeof(shell);
  shell.fMask = SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI | SEE_MASK_NOCLOSEPROCESS;
  shell.lpVerb = L"runas";
  shell.lpFile = file.c_str();
  shell.lpParameters = parameters.c_str();
  shell.nShow = SW_SHOWNORMAL;
  const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
  const bool com_ready = SUCCEEDED(com) || com == RPC_E_CHANGED_MODE;
  const bool launched = com_ready && ShellExecuteExW(&shell);
  DWORD error = !com_ready ? static_cast<DWORD>(com) : (launched ? 0 : GetLastError());
  if (SUCCEEDED(com)) CoUninitialize();
  CloseHandle(lock);
  if (launched && shell.hProcess) {
    const HANDLE handles[] = {ready, shell.hProcess};
    if (WaitForMultipleObjects(2, handles, FALSE, 8000) != WAIT_OBJECT_0) error = ERROR_TIMEOUT;
    CloseHandle(shell.hProcess);
  } else if (launched) {
    error = ERROR_INVALID_HANDLE;
  }
  CloseHandle(ready);
  if (launched && !error && !cancelled.load()) return {};
  if (cancelled.load()) return {Error::Cancelled, ERROR_CANCELLED};
  return {error == ERROR_CANCELLED ? Error::Cancelled : Error::Launch, error};
}
#endif

}  // namespace crossdesk::personal_update
