#include "gui/runtime/local_host_status.h"
#include "gui/runtime/privacy_preference_request.h"
#include "gui/runtime/privacy_session_policy.h"

#include <iostream>

namespace {
using crossdesk::PrivacySessionPolicy;
using AutomaticAction = PrivacySessionPolicy::AutomaticAction;

struct AutomaticProbe {
  bool desktop_ready = false;
  bool service_ready = true;
  int desktop_checks = 0;
  int enabled = 0;

  AutomaticAction Poll(PrivacySessionPolicy& policy, const std::string& id,
                       bool allowed = true, bool identity_ready = true) {
    const auto action = policy.TakeAutomatic(id, allowed, identity_ready, [&] {
      ++desktop_checks;
      return desktop_ready && service_ready;
    });
    if (action == AutomaticAction::enable) ++enabled;
    return action;
  }
};
}  // namespace

int main() {
  using namespace crossdesk;
  const auto none = AutomaticAction::none;
  const auto wait = AutomaticAction::report_desktop_wait;
  const auto activate = AutomaticAction::enable;
  // HostInfo 早到、晚到，以及 LAN 能力已知但签名身份晚到。
  for (int arrival = 0; arrival < 3; ++arrival) {
    const std::string id = arrival == 2 ? "lan/a" : "A";
    PrivacySessionPolicy policy;
    AutomaticProbe probe;
    if (arrival == 0) policy.RememberSupport(id, true);
    policy.Connected(id, true);
    if (!policy.IsOnlyController(id)) return 1;
    if (arrival == 1 && (probe.Poll(policy, id) != none || probe.desktop_checks != 0)) return 2;
    if (arrival != 0) policy.SetSupported(id, true);
    if (arrival == 2 && (probe.Poll(policy, id, true, false) != none ||
                         probe.desktop_checks != 0)) return 3;
    if (probe.Poll(policy, id) != wait || probe.Poll(policy, id) != none ||
        probe.enabled != 0 || policy.WaitingForAutomatic() != id) return 4;
    policy.OnPrivacyCommand(id, PrivacyCommandFlag::query);
    probe.desktop_ready = true;
    if (probe.Poll(policy, id) != activate) return 5;
    policy.OnPrivacyCommand(id, PrivacyCommandFlag::disable);
    policy.SetSupported(id, true);
    if (probe.Poll(policy, id) != none || probe.enabled != 1) return 38;
  }

  for (const auto flag : {PrivacyCommandFlag::enable, PrivacyCommandFlag::disable,
                          PrivacyCommandFlag::lock}) {
    PrivacySessionPolicy policy;
    AutomaticProbe probe;
    policy.Connected("A", true);
    policy.SetSupported("A", true);
    if (probe.Poll(policy, "A") != wait) return 39;
    policy.OnPrivacyCommand("A", flag);
    probe.desktop_ready = true;
    policy.SetSupported("A", true);
    if (probe.Poll(policy, "A") != none || probe.desktop_checks != 1) return 40;
  }

  // 两个控制端、掉线、撤销偏好、本机急停和能力降级均不可恢复同一机会。
  for (int reason = 0; reason < 5; ++reason) {
    PrivacySessionPolicy policy;
    AutomaticProbe probe;
    policy.Connected("A", true);
    policy.SetSupported("A", true);
    if (probe.Poll(policy, "A") != wait) return 41;
    if (reason == 0) policy.Disconnected("A");
    if (reason == 1) {
      policy.Connected("B", true);
      policy.Disconnected("B");
    }
    if (reason == 2 || reason == 3) {
      const bool allowed = reason == 2
          ? PrivacySessionPolicy::RememberedOrDefault(false, true) : false;
      if (probe.Poll(policy, "A", allowed) != none) return 42;
    }
    if (reason == 4) policy.SetSupported("A", false);
    policy.SetSupported("A", true);
    probe.desktop_ready = true;
    if (probe.Poll(policy, "A") != none || probe.desktop_checks != 1) return 43;
  }
  for (const std::string id : {"A", "web-A"}) {
    PrivacySessionPolicy policy;
    AutomaticProbe probe;
    policy.Connected(id, true);
    policy.SetSupported(id, true);
    // 初次规则拒绝时不查询桌面；偏好之后恢复也不会触发。
    if (probe.Poll(policy, id, id != "A") != none) return 44;
    probe.desktop_ready = true;
    if (probe.Poll(policy, id) != none || probe.desktop_checks != 0) return 45;
  }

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

  for (const auto last : {true, false}) {
    if (PrivacySessionPolicy::RememberedOrDefault(last, !last) != last) return 14;
  }
  if (!PrivacySessionPolicy::RememberedOrDefault(std::nullopt, true)) return 15;

  PrivacySessionPolicy mirrored;
  AutomaticProbe mirrored_probe{true};
  const auto mirror = [&](uint64_t epoch, uint64_t rtc_attachment, uint64_t gui_attachment) {
    mirrored.Connected("A", mirrored.ObserveMirroredTransport("A", epoch, rtc_attachment, gui_attachment));
    mirrored.SetSupported("A", true);
    return mirrored_probe.Poll(mirrored, "A", mirrored.MirroredAutomaticAllowed("A", gui_attachment));
  };
  if (mirror(120, 1, 1) != activate) return 16;
  if (!mirrored.CanAutomaticallyEnable("A", true, true, true) ||
      mirrored.CanAutomaticallyEnable("A", false, true, true) ||
      mirrored.CanAutomaticallyEnable("A", true, false, true) ||
      mirrored.CanAutomaticallyEnable("A", true, true, false)) return 17;
  mirrored.SetSupported("A", false);
  if (mirrored.CanAutomaticallyEnable("A", true, true, true)) return 18;
  mirrored.Disconnected("A");
  if (mirror(120, 1, 2) != none) return 19;
  mirrored.Disconnected("A");
  if (mirror(121, 2, 2) != activate) return 20;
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
  AutomaticProbe restarted_probe;
  const auto deliver = [&](uint64_t epoch, uint64_t rtc_attachment, uint64_t receive_attachment) {
    if (!LocalHostAttachment::Matches(receive_attachment, gui_pipe.Current())) return false;
    const auto eligible = LocalHostAttachment::Matches(rtc_attachment, host)
        ? receive_attachment : 0;
    return restarted_frontend.ObserveMirroredTransport("A", epoch, eligible, gui_pipe.Current());
  };
  restarted_frontend.Connected("A", deliver(121, old_host, gui));
  restarted_frontend.SetSupported("A", true);
  if (LocalHostAttachment::Matches(old_host, host) ||
      restarted_probe.Poll(restarted_frontend, "A") != none ||
      deliver(121, old_host, gui) || deliver(121, host, old_gui) ||
      restarted_frontend.MirroredAutomaticAllowed("A", gui)) return 29;
  restarted_frontend.Disconnected("A");
  restarted_frontend.Connected("A", deliver(122, host, gui));
  restarted_frontend.SetSupported("A", true);
  if (restarted_probe.Poll(restarted_frontend, "A") != wait || deliver(122, host, gui) ||
      deliver(121, host, old_gui) || deliver(121, old_host, gui) ||
      restarted_frontend.TransportEpoch("A", 4) != 122 ||
      !restarted_frontend.MirroredAutomaticAllowed("A", gui)) return 30;
  gui_pipe.Detach();
  const bool still_attached = restarted_frontend.MirroredAutomaticAllowed("A", gui_pipe.Current());
  if (still_attached || restarted_probe.Poll(restarted_frontend, "A", still_attached) != none)
    return 31;
  restarted_frontend.Disconnected("A");
  gui_pipe.Attach();
  restarted_frontend.Connected("A", deliver(122, host, gui_pipe.Current()));
  restarted_frontend.SetSupported("A", true);
  restarted_probe.desktop_ready = true;
  if (restarted_probe.Poll(restarted_frontend, "A") != none) return 46;

  for (const bool omit_controllers : {false, true}) {
    PrivacySessionPolicy live_frontend;
    AutomaticProbe probe;
    probe.service_ready = false;
    LocalHostStatus snapshot;
    const auto empty = nlohmann::json::object();
    snapshot.Merge({{"controllers", empty}});
    snapshot.controllers_dirty = false;

    // 实时 HostInfo 先建镜像。锁屏时同代心跳保留候选，解锁只消费一次。
    const auto admit = [&](uint64_t epoch) {
      const bool allow = live_frontend.ObserveMirroredTransport("A", epoch, gui, gui);
      live_frontend.Connected("A", allow);
      live_frontend.SetSupported("A", true);
      return probe.Poll(live_frontend, "A", live_frontend.MirroredAutomaticAllowed("A", gui));
    };
    if (admit(121) != wait || admit(121) != none ||
        live_frontend.WaitingForAutomatic() != "A") return 32;
    probe.desktop_ready = true;
    if (admit(121) != none || live_frontend.WaitingForAutomatic() != "A") return 48;
    probe.service_ready = true;
    if (admit(121) != activate || admit(121) != none) return 47;
    snapshot.controllers_dirty = true;  // 实时消息建镜像后，原快照仍待对齐。
    if (omit_controllers) snapshot.Merge({{"online", true}});
    else snapshot.Merge({{"controllers", empty}});
    const auto& controllers = snapshot.values.at("controllers");
    if (!snapshot.controllers_dirty || controllers.contains("A")) return 33;
    live_frontend.Disconnected("A");

    snapshot.Merge({{"controllers", {{"A", {{"epoch", 121}}}}}});
    if (admit(snapshot.values.at("controllers").at("A").at("epoch")) != none ||
        live_frontend.MirroredAutomaticAllowed("A", gui) ||
        live_frontend.TransportEpoch("A", 9) != 121) return 34;

    live_frontend.Disconnected("A");
    if (admit(122) != activate || !live_frontend.MirroredAutomaticAllowed("A", gui) ||
        admit(122) != none || probe.enabled != 2) return 35;
    live_frontend.Disconnected("A");
    if (admit(121) != none || live_frontend.TransportEpoch("A", 9) != 121) return 36;
    live_frontend.Disconnected("A");
    if (admit(122) != none || live_frontend.MirroredAutomaticAllowed("A", gui)) return 37;
  }
  std::cout << "Remote privacy preferences passed\n";
}
