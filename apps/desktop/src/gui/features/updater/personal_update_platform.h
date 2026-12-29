#pragma once

#include "personal_update_core.h"

namespace crossdesk::personal_update {

#if defined(CROSSDESK_PORTABLE) && CROSSDESK_PORTABLE
inline constexpr Channel kCurrentChannel = Channel::Portable;
#else
inline constexpr Channel kCurrentChannel = Channel::Installer;
#endif

enum class Error { None, Network, Manifest, Storage, Integrity, Cancelled, Launch };

struct Result {
  Error error = Error::None;
  unsigned long native_error = 0;
  unsigned long http_status = 0;
};

struct Progress {
  std::atomic<bool> cancelled{false};
  std::atomic<uint64_t> received{0};
  std::atomic<bool> verifying{false};
};

Result HttpGetText(std::string& body, const std::atomic<bool>& cancelled);
Result DownloadVerifiedFile(const Artifact& artifact, Progress& progress,
                            std::filesystem::path& file);
void CleanupStaleUpdateFiles(const VersionKey& local, const std::atomic<bool>& cancelled);
bool RevealFileInExplorer(const std::filesystem::path& file);

#ifdef _WIN32
inline constexpr wchar_t kInstallAdmissionEvent[] = L"Global\\CrossDeskOtaAdmission-v1";
bool InstallationBlocksAdmission(const wchar_t* name = kInstallAdmissionEvent);
enum class HostServiceState { Unknown, NotInstalled, Stopped, Running };
HostServiceState QueryHostService();

// 计数覆盖从判断门禁到会话或传输写入活动状态之间的竞态窗口。
class AdmissionAttempt {
 public:
  explicit AdmissionAttempt(std::atomic<unsigned>& active,
                            const wchar_t* name = kInstallAdmissionEvent)
      : active_(active) {
    ++active_;
    allowed_ = !InstallationBlocksAdmission(name);
  }
  ~AdmissionAttempt() { --active_; }
  AdmissionAttempt(const AdmissionAttempt&) = delete;
  explicit operator bool() const { return allowed_; }
 private:
  std::atomic<unsigned>& active_;
  bool allowed_;
};

class InstallationGate {
 public:
  InstallationGate() = default;
  ~InstallationGate();
  bool Begin(const wchar_t* name = kInstallAdmissionEvent);
  void Finish(bool installer_took_over);
  bool Active() const { return event_ != nullptr; }
  InstallationGate(const InstallationGate&) = delete;
 private:
  void* event_ = nullptr;
};
#endif

#if !defined(CROSSDESK_PORTABLE) || !CROSSDESK_PORTABLE
bool IsRegisteredInstallDirectory();
Result LaunchVerifiedInstaller(const Artifact& artifact, const std::filesystem::path& file,
                               const std::atomic<bool>& cancelled);
#endif

}  // namespace crossdesk::personal_update
