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

  const std::string lan = "lan/a";
  for (const auto last : {true, false}) {
    PrivacySessionPolicy delayed;
    if (delayed.Connected(lan, true, false) ||
        delayed.SetSupported(lan, true, false) ||
        !delayed.TakeAutomatic(lan, true) ||
        delayed.TakeAutomatic(lan, true)) return 13;
    if (PrivacySessionPolicy::RememberedOrDefault(last, !last) != last) return 14;
  }
  if (!PrivacySessionPolicy::RememberedOrDefault(std::nullopt, true)) return 15;

  PrivacySessionPolicy mirrored;
  if (!mirrored.ObserveMirroredTransport("A", 120) ||
      mirrored.Connected("A", true) || !mirrored.SetSupported("A", true)) return 16;
  if (!mirrored.CanAutomaticallyEnable("A", true, true, true) ||
      mirrored.CanAutomaticallyEnable("A", false, true, true) ||
      mirrored.CanAutomaticallyEnable("A", true, false, true) ||
      mirrored.CanAutomaticallyEnable("A", true, true, false)) return 17;
  mirrored.SetSupported("A", false);
  if (mirrored.CanAutomaticallyEnable("A", true, true, true)) return 18;
  mirrored.Disconnected("A");
  if (mirrored.ObserveMirroredTransport("A", 120) ||
      mirrored.Connected("A", false) || mirrored.SetSupported("A", true)) return 19;
  mirrored.Disconnected("A");
  if (!mirrored.ObserveMirroredTransport("A", 121) ||
      mirrored.Connected("A", true) || !mirrored.SetSupported("A", true)) return 20;
  mirrored.Connected("B", true);
  mirrored.SetSupported("B", true);
  if (mirrored.CanAutomaticallyEnable("A", true, true, true)) return 21;
  PrivacySessionPolicy restarted_frontend;
  if (restarted_frontend.ObserveMirroredTransport("A", 121, false) ||
      restarted_frontend.ObserveMirroredTransport("A", 121, true) ||
      !restarted_frontend.ObserveMirroredTransport("A", 122, true)) return 22;
  std::cout << "Remote privacy preferences passed\n";
}
