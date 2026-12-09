#include "gui/runtime/privacy_preference_request.h"
#include "gui/runtime/privacy_session_policy.h"

#include <iostream>

int main() {
  using namespace crossdesk;
  PrivacySessionPolicy policy;
  policy.RememberSupport("A", true);
  if (!policy.Connected("A", true) || !policy.IsOnlyController("A") || policy.SetSupported("A", true)) return 1;
  if (policy.Connected("B", true) || policy.IsOnlyController("A") || policy.SetSupported("B", true)) return 2;
  policy.Disconnected("B");
  if (!policy.IsOnlyController("A") || policy.SetSupported("A", true)) return 3;
  policy.Disconnected("A");
  if (policy.Connected("A", false) || policy.SetSupported("A", true)) return 4;
  policy.Disconnected("A");
  if (policy.Connected("A", true) || !policy.SetSupported("A", true)) return 5;

  PrivacyPreferenceRequest enable{"A", "pair-a", 41, 1000, 10, 0, true};
  PrivacyStatus status{};
  status.revision = 10;
  status.state = PrivacyState::on;
  status.overlay_active = true;
  if (enable.Matches("A", 42) || enable.Matches("B", 41) || enable.Confirmed(status)) return 6;
  status.revision = 11;
  status.state = PrivacyState::starting;
  if (enable.Confirmed(status)) return 7;
  status.state = PrivacyState::on;
  if (!enable.Confirmed(status) || enable.Invalid(status, 999) || !enable.Invalid(status, 1000)) return 8;
  status.local_unlock_revision = 1;
  if (!enable.Invalid(status, 999) || enable.Confirmed(status)) return 9;
  PrivacyPreferenceRequest disable{"A", "pair-a", 41, 2000, 11, 1, false};
  status.revision = 12;
  status.state = PrivacyState::failed;
  if (!disable.Invalid(status, 1000) || disable.Confirmed(status)) return 10;
  status.state = PrivacyState::off;
  if (disable.Confirmed(status)) return 11;
  status.overlay_active = false;
  if (!disable.Confirmed(status)) return 12;
  std::cout << "Remote privacy preferences passed\n";
}
