#include "personal_update_controller.h"

#include <chrono>

namespace crossdesk::personal_update {

Controller::Controller(std::optional<VersionKey> local, CheckManifest check,
                       decltype(&DownloadVerifiedFile) download, decltype(&RevealFileInExplorer) reveal)
    : local_(local), check_(check), download_(download), reveal_(reveal) {}

Controller::~Controller() { Stop(); }

void Controller::Check(bool silent) {
  if (work_.valid() || has_verified_download() || (silent && startup_checked_)) return;
  if (silent) startup_checked_ = true;
  artifact_.reset();
  file_.clear();
  error_ = {};
  progress_.cancelled.store(false);
  progress_.received.store(0);
  state_ = State::Checking;
  operation_ = Operation::Check;
  work_ = std::async(std::launch::async, [this, silent] {
    Completion done;
    if (!local_) {
      done.result.error = Error::Manifest;
      return done;
    }
    if (silent) CleanupStaleUpdateFiles(*local_, progress_.cancelled);
    std::string body;
    done.result = check_(body, progress_.cancelled);
    if (done.result.error == Error::None) {
      if (!ParseManifest(body, kCurrentChannel, done.artifact)) {
        done.result.error = Error::Manifest;
        done.check_details.parse = "invalid";
      } else {
        done.check_details.parse = "ok";
        if (done.artifact) {
          // 保存校验过的构建号，即使该版本不需要升级也能记录比较结果。
          done.check_details.remote_build_id = done.artifact->build_id;
          if (done.artifact->key <= *local_) done.artifact.reset();
        }
      }
    }
    return done;
  });
}

void Controller::Download() {
  if (work_.valid() || !artifact_ || (state_ != State::Available && state_ != State::Failed))
    return;
  error_ = {};
  file_.clear();
  progress_.cancelled.store(false);
  progress_.received.store(0);
  progress_.verifying.store(false);
  state_ = State::Downloading;
  operation_ = Operation::Download;
  work_ = std::async(std::launch::async, [this, artifact = *artifact_] {
    Completion done;
    done.result = download_(artifact, progress_, done.file);
    return done;
  });
}

void Controller::Cancel() {
  if (work_.valid() && operation_ == Operation::Download) progress_.cancelled.store(true);
}

#ifdef _WIN32
bool Controller::PrepareInstall() {
  return kCurrentChannel == Channel::Installer && !work_.valid() &&
      state_ == State::ReadyToInstall && gate_.Begin();
}

void Controller::AbandonInstall() { gate_.Finish(false); }
#endif

void Controller::Install() {
#if !defined(CROSSDESK_PORTABLE) || !CROSSDESK_PORTABLE
  if (work_.valid() || state_ != State::ReadyToInstall || !artifact_ || file_.empty()) return;
#ifdef _WIN32
  if (!gate_.Active()) return;
#endif
  error_ = {};
  progress_.cancelled.store(false);
  state_ = State::Launching;
  operation_ = Operation::Install;
  work_ = std::async(std::launch::async, [this, artifact = *artifact_, file = file_] {
    Completion done;
    done.result = LaunchVerifiedInstaller(artifact, file, progress_.cancelled);
    return done;
  });
#endif
}

void Controller::Reveal() {
  if (has_verified_download() && !reveal_(file_)) error_.error = Error::Storage;
}

bool Controller::Poll() {
  if (!work_.valid()) return false;
  if (state_ == State::Downloading && progress_.verifying.load()) state_ = State::Verifying;
  if (work_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return false;
  Completion done;
  try {
    done = work_.get();
  } catch (const std::exception&) {
    done.result.error = Error::Storage;
  }
  error_ = done.result;
  if (operation_ == Operation::Check) {
    check_details_ = std::move(done.check_details);
    if (error_.error == Error::None) {
      artifact_ = std::move(done.artifact);
      state_ = artifact_ ? State::Available : State::UpToDate;
    } else {
      state_ = State::Failed;
    }
  } else if (operation_ == Operation::Download) {
    if (error_.error == Error::None) {
      file_ = std::move(done.file);
      state_ = kCurrentChannel == Channel::Portable ? State::PortableReady : State::ReadyToInstall;
    } else if (error_.error == Error::Cancelled) {
      error_ = {};
      state_ = State::Available;
    } else {
      state_ = State::Failed;
    }
  } else if (error_.error == Error::None) {
#ifdef _WIN32
    gate_.Finish(true);
#endif
    state_ = State::ExitForInstall;
  } else if (error_.error == Error::Cancelled || error_.error == Error::Launch) {
    if (error_.error == Error::Cancelled) error_ = {};
    state_ = State::ReadyToInstall;
  } else {
    file_.clear();
    state_ = State::Failed;
  }
#ifdef _WIN32
  if (operation_ == Operation::Install && state_ != State::ExitForInstall) AbandonInstall();
#endif
  return true;
}

void Controller::Stop() {
  progress_.cancelled.store(true);
  if (work_.valid()) {
    work_.wait();
    work_ = {};
  }
#ifdef _WIN32
  AbandonInstall();
#endif
}

}  // namespace crossdesk::personal_update
