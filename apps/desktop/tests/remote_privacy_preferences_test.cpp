#include "gui/runtime/local_host_status.h"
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
  if (!mirrored.ObserveMirroredTransport("A", 120, 1, 1) ||
      mirrored.Connected("A", true) || !mirrored.SetSupported("A", true)) return 16;
  if (!mirrored.CanAutomaticallyEnable("A", true, true, true) ||
      mirrored.CanAutomaticallyEnable("A", false, true, true) ||
      mirrored.CanAutomaticallyEnable("A", true, false, true) ||
      mirrored.CanAutomaticallyEnable("A", true, true, false)) return 17;
  mirrored.SetSupported("A", false);
  if (mirrored.CanAutomaticallyEnable("A", true, true, true)) return 18;
  mirrored.Disconnected("A");
  if (mirrored.ObserveMirroredTransport("A", 120, 1, 2) ||
      mirrored.Connected("A", false) || mirrored.SetSupported("A", true)) return 19;
  mirrored.Disconnected("A");
  if (!mirrored.ObserveMirroredTransport("A", 121, 2, 2) ||
      mirrored.Connected("A", true) || !mirrored.SetSupported("A", true)) return 20;
  mirrored.Connected("B", true);
  mirrored.SetSupported("B", true);
  if (mirrored.CanAutomaticallyEnable("A", true, true, true)) return 21;
  // 运行层绑定随真实代次从自动启用到挂起和恢复，急停只能撤销原设备对。
  PrivacyPreferenceOwner owner{"A", "pair-a", mirrored.TransportEpoch("A", 1), 3, true};
  PrivacyStatus automatic{};
  automatic.local_unlock_revision = 3;
  automatic.state = PrivacyState::on;
  automatic.overlay_active = true;
  if (!owner.KeepAfterStatus(automatic, true) ||
      owner.ShouldRememberUnlock("A", 121, automatic)) return 22;
  automatic.state = PrivacyState::failed;
  automatic.overlay_active = false;
  if (!owner.KeepAfterStatus(automatic, true) || owner.KeepAfterStatus(automatic, false)) return 23;
  automatic.state = PrivacyState::off;
  if (!owner.KeepAfterStatus(automatic, true) || owner.KeepAfterStatus(automatic, false)) return 24;
  automatic.state = PrivacyState::on;
  automatic.overlay_active = true;
  if (!owner.KeepAfterStatus(automatic, true)) return 25;
  automatic.state = PrivacyState::stopping;
  ++automatic.local_unlock_revision;
  bool remembered = true;
  if (owner.ShouldRememberUnlock("A", 121, automatic)) remembered = false;
  if (remembered || owner.ShouldRememberUnlock("B", 121, automatic) ||
      owner.ShouldRememberUnlock("A", 122, automatic)) return 26;
  PrivacyPreferenceOwner replacement{"A", "pair-a", 122, automatic.local_unlock_revision, true};
  if (replacement.ShouldRememberUnlock("A", 122, automatic)) return 27;

  // 使用收发队列共用的附着校验，模拟旧 RTC 的实时 HostInfo 先于快照。
  LocalHostAttachment host_pipe, gui_pipe;
  host_pipe.Attach();
  gui_pipe.Attach();
  const auto old_host = host_pipe.Current(), old_gui = gui_pipe.Current();
  host_pipe.Detach();
  gui_pipe.Detach();
  if (LocalHostAttachment::Matches(old_host, host_pipe.Current())) return 28;
  host_pipe.Attach();
  gui_pipe.Attach();
  const auto host = host_pipe.Current(), gui = gui_pipe.Current();
  PrivacySessionPolicy restarted_frontend;
  const auto deliver = [&](uint64_t epoch, uint64_t rtc_attachment, uint64_t receive_attachment) {
    if (!LocalHostAttachment::Matches(receive_attachment, gui_pipe.Current())) return false;
    const auto eligible = LocalHostAttachment::Matches(rtc_attachment, host)
        ? receive_attachment : 0;
    return restarted_frontend.ObserveMirroredTransport("A", epoch, eligible, gui_pipe.Current());
  };
  if (LocalHostAttachment::Matches(old_host, host) ||
      deliver(121, old_host, gui) || restarted_frontend.Connected("A", false) ||
      restarted_frontend.SetSupported("A", true) ||
      deliver(121, old_host, gui) || deliver(121, host, old_gui) ||
      restarted_frontend.MirroredAutomaticAllowed("A", gui)) return 29;
  restarted_frontend.Disconnected("A");
  if (!deliver(122, host, gui) || restarted_frontend.Connected("A", true) ||
      !restarted_frontend.SetSupported("A", true) || deliver(122, host, gui) ||
      deliver(121, host, old_gui) || deliver(121, old_host, gui) ||
      restarted_frontend.TransportEpoch("A", 4) != 122 ||
      !restarted_frontend.MirroredAutomaticAllowed("A", gui)) return 30;
  gui_pipe.Detach();
  if (restarted_frontend.MirroredAutomaticAllowed("A", gui_pipe.Current())) return 31;

  for (const bool omit_controllers : {false, true}) {
    PrivacySessionPolicy live_frontend;
    LocalHostStatus snapshot;
    const auto empty = nlohmann::json::object();
    snapshot.Merge({{"controllers", empty}});
    snapshot.controllers_dirty = false;

    // 实时 HostInfo 先建镜像并消费当前附着上的机会。
    const auto admit = [&](uint64_t epoch) {
      const bool allow = live_frontend.ObserveMirroredTransport("A", epoch, gui, gui);
      live_frontend.Connected("A", allow);
      return live_frontend.SetSupported("A", true);
    };
    if (!admit(121)) return 32;
    snapshot.controllers_dirty = true;  // 实时消息建镜像后，原快照仍待对齐。
    if (omit_controllers) snapshot.Merge({{"online", true}});
    else snapshot.Merge({{"controllers", empty}});
    const auto& controllers = snapshot.values.at("controllers");
    if (!snapshot.controllers_dirty || controllers.contains("A")) return 33;
    live_frontend.Disconnected("A");

    snapshot.Merge({{"controllers", {{"A", {{"epoch", 121}}}}}});
    if (admit(snapshot.values.at("controllers").at("A").at("epoch")) ||
        live_frontend.MirroredAutomaticAllowed("A", gui) ||
        live_frontend.TransportEpoch("A", 9) != 121) return 34;

    live_frontend.Disconnected("A");
    if (!admit(122) || !live_frontend.MirroredAutomaticAllowed("A", gui) ||
        admit(122)) return 35;
    live_frontend.Disconnected("A");
    if (admit(121) || live_frontend.TransportEpoch("A", 9) != 121) return 36;
    live_frontend.Disconnected("A");
    if (admit(122) || live_frontend.MirroredAutomaticAllowed("A", gui)) return 37;
  }
  std::cout << "Remote privacy preferences passed\n";
}
