#pragma once

#include <future>

#include "personal_update_platform.h"

namespace crossdesk::personal_update {

enum class State {
  Idle, Checking, UpToDate, Available, Downloading, Verifying,
  ReadyToInstall, PortableReady, Launching, DrainingForInstall, Failed, ExitForInstall
};

struct CheckDetails {
  const char* parse = "not-run";
  std::string remote_build_id;
};

class Controller {
 public:
  using CheckManifest = Result (*)(std::string&, const std::atomic<bool>&);
  using LaunchInstaller = Result (*)(const Artifact&, const std::filesystem::path&,
                                     const std::atomic<bool>&);

  Controller(std::optional<VersionKey> local, CheckManifest check = HttpGetText,
             decltype(&DownloadVerifiedFile) download = DownloadVerifiedFile,
             decltype(&RevealFileInExplorer) reveal = RevealFileInExplorer,
             LaunchInstaller launch = nullptr);
  ~Controller();

  void Check(bool silent);
  void Download();
  void Cancel();
#ifdef _WIN32
  bool PrepareInstall(const wchar_t* gate_name = kInstallAdmissionEvent);
  void AbandonInstall();
  bool CommitHandoff();
  void AbortHandoff(bool keep_verified = true);
  bool gate_active() const { return gate_.Active(); }
#endif
  void Install(bool defer_handoff_commit = false);
  void Reveal();
  bool Poll();
  void Stop();

  State state() const { return state_; }
  bool check_failed() const { return operation_ == Operation::Check && state_ == State::Failed; }
  bool has_verified_download() const {
    return state_ == State::ReadyToInstall || state_ == State::PortableReady;
  }
  const std::optional<Artifact>& artifact() const { return artifact_; }
  Result error() const { return error_; }
  const CheckDetails& check_details() const { return check_details_; }
  uint64_t received() const { return progress_.received.load(); }

 private:
  enum class Operation { Check, Download, Install };
  struct Completion {
    Result result;
    CheckDetails check_details;
    std::optional<Artifact> artifact;
    std::filesystem::path file;
  };

  std::optional<VersionKey> local_;
  CheckManifest check_;
  decltype(&DownloadVerifiedFile) download_;
  decltype(&RevealFileInExplorer) reveal_;
  LaunchInstaller launch_;
  State state_ = State::Idle;
  Operation operation_ = Operation::Check;
  Result error_;
  bool startup_checked_ = false;
  bool defer_handoff_commit_ = false;
  CheckDetails check_details_;
  std::optional<Artifact> artifact_;
  std::filesystem::path file_;
  Progress progress_;
  std::future<Completion> work_;
#ifdef _WIN32
  InstallationGate gate_;
#endif
};

}  // namespace crossdesk::personal_update
