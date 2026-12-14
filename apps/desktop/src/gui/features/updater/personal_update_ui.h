#pragma once

#include "crossdesk_ui.h"
#include "personal_update_controller.h"

namespace crossdesk::personal_update {

inline void SyncUpdateOffer(const ui::MainWindow& window,
                            const Controller& updater) {
  using Status = ui::UpdateCheckStatus;
  const auto state = updater.state();
  const auto& artifact = updater.artifact();
  const bool available = artifact.has_value();
  if (state == State::Checking) {
    window.set_update_check_status(Status::Checking);
  } else if (state == State::UpToDate) {
    window.set_update_check_status(Status::UpToDate);
  } else if (available) {
    window.set_update_check_status(Status::Available);
  } else if (state == State::Failed) {
    window.set_update_check_status(Status::Failed);
  } else {
    window.set_update_check_status(Status::Idle);
  }
  if (artifact) {
    window.set_latest_version(slint::SharedString(artifact->version + " · " + artifact->build_id));
    window.set_personal_update_notes(slint::SharedString(artifact->notes));
  } else {
    window.set_latest_version({});
    window.set_personal_update_notes({});
  }
  window.set_update_available(available);
}

}  // namespace crossdesk::personal_update
