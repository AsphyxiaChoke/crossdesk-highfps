#include "gui/runtime/local_host_status.h"
#include "gui/runtime/privacy_preference_request.h"
#include "gui/runtime/privacy_session_policy.h"
#include "platform/windows/service/desktop_transition_policy.h"

#include <iostream>
#include <mutex>
#include <vector>

#ifdef _WIN32
#include "privacy/privacy_controller.h"
#include "platform/windows/service/local_host_channel.h"
#include <atomic>
#include <chrono>
#include <thread>

// 测试只使用注入的后端，不加载实体屏或输入钩子。
std::unique_ptr<crossdesk::PrivacyBackend> crossdesk::CreateWindowsPrivacyBackend(
    WindowsPrivacyDisplay*) {
  return nullptr;
}
#endif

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
#ifdef _WIN32
using namespace std::chrono_literals;

struct ProbeBackend : crossdesk::PrivacyBackend {
  ProbeBackend(std::atomic<int>& attempts, std::atomic<bool>& blocking, bool fail,
               std::atomic<bool>* emergency_exit = nullptr)
      : attempts(attempts), blocking(blocking), fail(fail), emergency_exit(emergency_exit) {}

  crossdesk::PrivacyCapabilities Query() override { return {true, true, {}}; }
  bool Enable(bool block, const crossdesk::PrivacyScreenText&, std::string& error) override {
    blocking = block;
    ++attempts;
    if (fail) error = "test hard failure";
    return !fail;
  }
  void UpdateText(const crossdesk::PrivacyScreenText&) override {}
  void Recover() override {}
  bool IsRecovered() const override { return true; }
  crossdesk::PrivacyHealth Poll() override {
    crossdesk::PrivacyHealth health{};
    if (emergency_exit && emergency_exit->exchange(false)) health.emergency_exit = true;
    return health;
  }
  void WaitForEvents(unsigned) override { std::this_thread::sleep_for(1ms); }
  void Wake() override {}

  std::atomic<int>& attempts;
  std::atomic<bool>& blocking;
  bool fail;
  std::atomic<bool>* emergency_exit;
};

template <typename Condition>
bool Await(Condition condition) {
  const auto deadline = std::chrono::steady_clock::now() + 2s;
  while (!condition() && std::chrono::steady_clock::now() < deadline)
    std::this_thread::sleep_for(1ms);
  return condition();
}

bool CheckCaptureRecovery(bool fail) {
  using namespace crossdesk;
  std::atomic<int> attempts{0};
  std::atomic<bool> blocking{true};
  std::atomic<bool> emergency_exit{false};
  PrivacyController privacy([&] {
    return std::make_unique<ProbeBackend>(attempts, blocking, fail, &emergency_exit);
  });
  if (!Await([&] { return privacy.Snapshot().state == PrivacyState::off; })) return false;
  privacy.Enable(false, true, 1);  // 较新的急停必须拒绝旧意图提交。
  if (privacy.Snapshot().state != PrivacyState::off) return false;
  privacy.Enable(false, true, 0);
  privacy.CaptureChanged(false);
  if (privacy.Snapshot().state != PrivacyState::starting || attempts) return false;
  privacy.CaptureChanged(true);
  if (!Await([&] { return fail ? !privacy.Engaged() : privacy.Snapshot().state == PrivacyState::on; }) ||
      attempts != 1 || blocking) return false;
  if (!fail) {
    privacy.Enable(false, true, 0);  // 同一次启动已完成，不再调用原生开启。
    emergency_exit.store(true);
    if (!Await([&] {
          const auto snap = privacy.Snapshot();
          return snap.state == PrivacyState::off && snap.local_unlock_revision == 1;
        }))
      return false;
    // 急停后旧代次预期不得开启，新的手动开启在最新急停代次下应正常工作。
    privacy.Enable(false, true, 0);
    if (privacy.Snapshot().state != PrivacyState::off) return false;
    privacy.Enable(true, true, 1);
    if (!Await([&] { return privacy.Snapshot().state == PrivacyState::on; }) ||
        attempts != 2 || !blocking)
      return false;
    privacy.Disable();
    if (!Await([&] { return privacy.Snapshot().state == PrivacyState::off; })) return false;
  }
  privacy.ResumeAfterDesktopRecovery();
  return attempts == (fail ? 1 : 2) && !privacy.AutomaticRecoveryRequest();
}

bool CheckRecoveryRequest() {
  using namespace crossdesk;
  std::atomic<int> attempts{0};
  std::atomic<bool> blocking{false};
  PrivacyController privacy([&] { return std::make_unique<ProbeBackend>(attempts, blocking, false); });
  privacy.CaptureChanged(true);
  privacy.EnableOnConnection();
  if (!Await([&] { return privacy.Snapshot().state == PrivacyState::on; })) return false;
  privacy.SuspendForDesktop();
  if (!Await([&] { return !privacy.Engaged(); })) return false;
  privacy.ResumeAfterDesktopRecovery();
  const auto old = privacy.AutomaticRecoveryRequest();
  privacy.SuspendForDesktop();
  privacy.ResumeAfterDesktopRecovery();
  const auto current = privacy.AutomaticRecoveryRequest();
  if (!old || !current || old == current) return false;
  privacy.ApplyAutomaticRecovery(old);
  if (privacy.Engaged() || attempts != 1) return false;
  privacy.ApplyAutomaticRecovery(current);
  return Await([&] { return privacy.Snapshot().state == PrivacyState::on; }) && attempts == 2;
}

// 急停后原生连接和镜像连接都只能按旧代次写回，不能用重连代次补写。
bool CheckEmergencyOwner(bool mirrored) {
  using namespace crossdesk;
  std::atomic<int> attempts{0};
  std::atomic<bool> blocking{false}, emergency{false};
  PrivacyController privacy([&] {
    return std::make_unique<ProbeBackend>(attempts, blocking, false, &emergency);
  });
  PrivacySessionPolicy sessions;
  sessions.Connected("A", !mirrored || sessions.ObserveMirroredTransport("A", 120, 1, 1));
  sessions.SetSupported("A", true);
  const PrivacyPreferenceOwner owner{"A", "pair-a", sessions.TransportEpoch("A", 77), 0, true};
  privacy.CaptureChanged(true);
  privacy.EnableOnConnection();
  if (!Await([&] { return privacy.Snapshot().state == PrivacyState::on; })) return false;
  emergency = true;
  if (!Await([&] { return privacy.Snapshot().state == PrivacyState::off; })) return false;
  const auto stopped = privacy.Snapshot();
  if (!owner.ShouldRememberUnlock("A", sessions.TransportEpoch("A", 77), stopped)) return false;
  sessions.Disconnected("A");
  sessions.Connected("B", true);
  if (owner.ShouldRememberUnlock("B", owner.epoch, stopped)) return false;
  sessions.Disconnected("B");
  sessions.Connected("A", !mirrored || sessions.ObserveMirroredTransport("A", 121, 1, 1));
  return !owner.ShouldRememberUnlock("A", sessions.TransportEpoch("A", 78), stopped) &&
         attempts == 1 && stopped.local_unlock_revision == 1;
}

// 同一条管道上交替验证空读可撤销、完整关闭已写入时不能提交，以及后续可再读。
bool CheckOverlappedDrain() {
  using namespace crossdesk;
  const auto name = LR"(\\.\pipe\CrossDesk.PrivacyDrain.)" + std::to_wstring(GetCurrentProcessId());
  HANDLE reader = CreateNamedPipeW(name.c_str(), PIPE_ACCESS_INBOUND | FILE_FLAG_OVERLAPPED,
      PIPE_TYPE_BYTE | PIPE_REJECT_REMOTE_CLIENTS, 1, 4096, 4096, 0, nullptr);
  if (reader == INVALID_HANDLE_VALUE) return false;
  HANDLE writer = CreateFileW(name.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
  OVERLAPPED op{};
  op.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
  LocalHostControlRead drain{reader, op.hEvent, &op};
  bool ok = writer != INVALID_HANDLE_VALUE && op.hEvent;
  uint8_t packet[134]{}, data[134]{};
  for (int i = 0; ok && i < 32; ++i) {
    DWORD count = 0;
    ResetEvent(op.hEvent);
    ok = !ReadFile(reader, data, sizeof(data), &count, &op) && GetLastError() == ERROR_IO_PENDING;
    if (!ok) break;
    if (i % 2 == 0) {
      ok = drain();
    } else {
      ok = WriteFile(writer, packet, sizeof(packet), &count, nullptr) && count == sizeof(packet) &&
           !drain() && GetOverlappedResult(reader, &op, &count, TRUE) && count == sizeof(packet);
    }
    if (!ok) {
      CancelIoEx(reader, &op);
      GetOverlappedResult(reader, &op, &count, TRUE);
    }
  }
  if (op.hEvent) CloseHandle(op.hEvent);
  if (writer != INVALID_HANDLE_VALUE) CloseHandle(writer);
  CloseHandle(reader);
  return ok;
}

// 收件箱为空时，内核未读字节和已完成但未解包的读取都必须阻止开启。
bool CheckControlPipe() {
  using namespace crossdesk;
  HANDLE reader = nullptr, writer = nullptr;
  if (!CreatePipe(&reader, &writer, nullptr, 4096)) return false;
  LocalHostControlRead read{reader, CreateEventW(nullptr, TRUE, FALSE, nullptr)};
  LocalHostAttachment channel;
  channel.Attach();
  std::mutex mutex;
  std::vector<int> inbox;
  int enabled = 0;
  const auto attempt = [&] {
    return channel.CommitIfDrained(channel.Current(), mutex, inbox, [&] { ++enabled; }, read);
  };
  const auto cancel = nlohmann::json::to_cbor({{"controller_sequence", 6}, {"type", 9},
                                              {"privacy_command", {{"flag", 2}}}});
  DWORD count = 0;
  std::vector<uint8_t> bytes(cancel.size());
  const bool ok = read.completion && WriteFile(writer, cancel.data(), DWORD(cancel.size()), &count, nullptr) &&
      count == cancel.size() && !attempt() &&
      ReadFile(reader, bytes.data(), DWORD(bytes.size()), &count, nullptr) && bytes == cancel &&
      SetEvent(read.completion) && !attempt() && enabled == 0 && ResetEvent(read.completion) &&
      attempt() && enabled == 1;
  if (read.completion) CloseHandle(read.completion);
  CloseHandle(reader);
  CloseHandle(writer);
  return ok;
}
#endif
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
    LocalHostStatus snapshot;
    const auto empty = nlohmann::json::object();
    const auto online = [](uint64_t epoch) {
      return nlohmann::json{{"A", {{"epoch", epoch}}}};
    };
    uint64_t active_epoch = 0;
    const auto apply = [&](nlohmann::json message) {
      snapshot.Merge(std::move(message));
      if (!snapshot.controllers_dirty) return;
      const auto& controllers = snapshot.values.at("controllers");
      const uint64_t next = controllers.contains("A") ? controllers.at("A").at("epoch").get<uint64_t>() : 0;
      if (next != active_epoch) {
        if (active_epoch) live_frontend.Disconnected("A");
        if (next) {
          live_frontend.Connected("A", live_frontend.ObserveMirroredTransport("A", next, gui, gui));
          live_frontend.SetSupported("A", true);
        }
        active_epoch = next;
      }
      snapshot.controllers_dirty = false;
    };
    apply({{"controllers", empty}, {"controller_sequence", 1}});
    apply({{"op", "controllers"}, {"controllers", online(121)}, {"controller_sequence", 3}});
    if (probe.Poll(live_frontend, "A") != wait) return 32;
    if (omit_controllers) apply({{"online", true}, {"controller_sequence", 4}});
    else apply({{"controllers", empty}, {"controller_sequence", 2}});
    if (active_epoch != 121 || snapshot.controller_sequence != 3 ||
        live_frontend.WaitingForAutomatic() != "A") return 33;
    apply({{"controllers", online(121)}, {"controller_sequence", 5}});
    probe.desktop_ready = true;
    if (probe.Poll(live_frontend, "A") != activate) return 34;
    apply({{"controllers", empty}, {"controller_sequence", 4}});
    apply({{"online", true}});
    if (active_epoch != 121 || probe.Poll(live_frontend, "A") != none) return 35;
    apply({{"controllers", empty}, {"controller_sequence", 6}});
    apply({{"controllers", online(121)}, {"controller_sequence", 7}});
    if (probe.Poll(live_frontend, "A") != none ||
        live_frontend.MirroredAutomaticAllowed("A", gui)) return 36;
    apply({{"controllers", online(122)}, {"controller_sequence", 8}});
    if (probe.Poll(live_frontend, "A") != activate ||
        probe.Poll(live_frontend, "A") != none || probe.enabled != 2) return 37;
    // 已取消代次遇到旧空快照或同代在线快照也绝不能重开；只有真正新代次可再开 1 次。
    apply({{"controllers", online(123)}, {"controller_sequence", 9}});
    live_frontend.OnPrivacyCommand("A", omit_controllers ? PrivacyCommandFlag::lock : PrivacyCommandFlag::disable);
    apply({{"controllers", empty}, {"controller_sequence", 8}});
    apply({{"online", true}});
    apply({{"controllers", online(123)}, {"controller_sequence", 10}});
    if (probe.Poll(live_frontend, "A") != none || probe.enabled != 2) return 63;
    apply({{"controllers", online(124)}, {"controller_sequence", 11}});
    if (probe.Poll(live_frontend, "A") != activate ||
        probe.Poll(live_frontend, "A") != none || probe.enabled != 3) return 64;
  }

  // 模拟首次取件之后、首次裁决之前进入同一收件箱的取消/状态变化。
  for (int event = 0; event < 5; ++event) {
    LocalHostAttachment channel;
    channel.Attach();
    const auto attachment = channel.Current();
    std::mutex inbox_mutex;
    std::vector<int> inbox{event};
    PrivacySessionPolicy policy;
    AutomaticProbe probe;
    policy.Connected("A", true);
    policy.SetSupported("A", true);
    if (probe.Poll(policy, "A") != wait) return 49;
    probe.desktop_ready = true;
    const auto commit = [&] { probe.Poll(policy, "A"); };
    if (channel.CommitIfDrained(attachment, inbox_mutex, inbox, commit) || probe.enabled) return 50;
    switch (inbox.front()) {
      case 0: policy.OnPrivacyCommand("A", PrivacyCommandFlag::disable); break;
      case 1: policy.OnPrivacyCommand("A", PrivacyCommandFlag::lock); break;
      case 2: policy.Disconnected("A"); break;
      case 3: policy.Connected("B", true); policy.Disconnected("B"); break;
      case 4: policy.SetSupported("A", false); policy.SetSupported("A", true); break;
    }
    inbox.clear();
    if (!channel.CommitIfDrained(attachment, inbox_mutex, inbox, commit) || probe.enabled) return 51;
    channel.Detach();
    channel.Attach();
    if (channel.CommitIfDrained(attachment, inbox_mutex, inbox, commit)) return 52;
  }

  // LAN 晚验签：全局默认按登记和裁决两次取值，已验证设备记忆优先。
  for (const bool initial : {false, true}) {
    for (const bool current : {false, true}) {
      for (const auto remembered : {std::optional<bool>{}, std::optional{false}, std::optional{true}}) {
        PrivacySessionPolicy policy;
        AutomaticProbe probe{true};
        policy.Connected("lan/a", true, initial);
        policy.SetSupported("lan/a", true);
        if (probe.Poll(policy, "lan/a", true, false) != none || probe.desktop_checks) return 53;
        const bool allowed = policy.AllowsInitialPreference(remembered, current);
        if (allowed != remembered.value_or(initial && current) ||
            probe.Poll(policy, "lan/a", allowed) != (allowed ? activate : none) ||
            probe.Poll(policy, "lan/a") != none) return 54;
      }
    }
  }

  // 首帧门槛在资格成立时生效，接手后由启动状态延续，失败或拒绝即释放。
  for (const bool allowed : {false, true}) {
    PrivacySessionPolicy policy;
    policy.Connected("A", true);
    policy.SetSupported("A", true);
    const bool pending = policy.AutomaticReady("A", allowed, true);
    if (pending != allowed || PrivacySessionPolicy::HoldFirstFrame(true, false, pending) ||
        PrivacySessionPolicy::HoldFirstFrame(false, true, pending) ||
        PrivacySessionPolicy::HoldFirstFrame(true, true, pending) != allowed) return 55;
    AutomaticProbe probe{true};
    const bool starting = probe.Poll(policy, "A", allowed) == activate;
    if (policy.AutomaticReady("A", allowed, true) ||
        PrivacySessionPolicy::HoldFirstFrame(true, true, starting) != allowed ||
        PrivacySessionPolicy::HoldFirstFrame(true, true, false)) return 56;
  }
  if (!PrivacySessionPolicy::AwaitingDisplayAck(5, 6, 100, 101) ||
      PrivacySessionPolicy::AwaitingDisplayAck(6, 6, 100, 101) ||
      PrivacySessionPolicy::AwaitingDisplayAck(5, 6, 101, 101)) return 57;

  // 已确认的登录屏障不能代替恢复确认。旧帧和前一轮回执均不得放行。
  {
    HostDisplayRecovery recovery;
    recovery.SecureDesktop();
    if (recovery.Pending()) return 71;
    recovery.Apply(true, 0);
    recovery.SecureDesktop();
    recovery.Apply(true, 0);
    if (!recovery.Pending() || recovery.Captured(30)) return 72;
    recovery.UserFrame(30);
    const auto old = recovery.Captured(31);
    if (!old || !recovery.Pending() || recovery.Captured(30)) return 73;
    recovery.SecureDesktop();
    recovery.UserFrame(33);
    recovery.Apply(true, old);
    const auto fresh = recovery.Captured(34);
    if (!recovery.Pending() || recovery.Captured(33) || !fresh || fresh == old) return 74;
    recovery.Apply(true, fresh);
    if (recovery.Pending()) return 75;
    recovery.SecureDesktop();
    recovery.Apply(false, 0);
    if (recovery.Pending()) return 76;
  }

  // 托管前端的拓扑恢复和首帧屏障分别确认；旧版、旧序号与异常字段不能误改交接状态。
  {
    HostDisplayRecovery host;
    host.ReportFrontendRecovery({{"op", "hello"}});
    host.AwaitFrontendRecovery(5);
    if (host.FrontendRecoveryPending()) return 78;
    host.ReportFrontendRecovery({{"privacy_recovery_pending", false}, {"controller_sequence", 6u}});
    host.AwaitFrontendRecovery(7);
    host.ReportFrontendRecovery({{"privacy_recovery_pending", false}, {"controller_sequence", 6u}});
    if (!host.FrontendRecoveryPending() || host.Pending()) return 79;
    host.ReportFrontendRecovery({{"privacy_recovery_pending", true}, {"controller_sequence", 7u}});
    host.ReportFrontendRecovery({{"controller_sequence", 7u}});
    host.ReportFrontendRecovery({{"privacy_recovery_pending", "false"}, {"controller_sequence", 7u}});
    host.ReportFrontendRecovery({{"privacy_recovery_pending", false}, {"controller_sequence", -1}});
    if (!host.FrontendRecoveryPending()) return 80;
    host.ReportFrontendRecovery({{"privacy_recovery_pending", false}, {"controller_sequence", 7u}});
    if (host.FrontendRecoveryPending()) return 81;
    host.ReportFrontendRecovery({{"privacy_recovery_pending", true}, {"controller_sequence", 7u}});
    if (!host.FrontendRecoveryPending()) return 82;
    host.ResetFrontendRecovery();
    host.AwaitFrontendRecovery(8);
    if (host.FrontendRecoveryPending()) return 83;
  }

  // 回执 5 不能覆盖新开启 6；关闭 7 排在新回执前时不得提交。
  {
    using Action = LocalHostStatus::PrivacyAction;
    LocalHostStatus status;
    status.AdvanceControllerSequence(5);
    const LocalHostStatus::PrivacyDecision initial{Action::initial, gui, 77, 120};
    if (!status.BeginPrivacyDrain(initial) || !status.ReceivePrivacyDrain(gui, 1, 5) ||
        status.BeginPrivacyDrain(initial) || status.privacy_drained != 5) return 65;
    status.AdvanceControllerSequence(6);
    const LocalHostStatus::PrivacyDecision enable{Action::explicit_enable, gui, 77, 1};
    if (status.privacy_drained || !status.BeginPrivacyDrain(enable) ||
        !status.ReceivePrivacyDrain(gui, 1, 5) || status.privacy_drained ||
        !status.ReceivePrivacyDrain(old_gui, 2, 6) || status.privacy_drained) return 66;
    status.AdvanceControllerSequence(7);
    if (!status.ReceivePrivacyDrain(gui, 2, 7) || status.privacy_drained) return 67;
    for (const auto& decision : std::vector<LocalHostStatus::PrivacyDecision>{
             enable, {Action::explicit_enable, gui, 77, 2}, {Action::recovery, gui, 77, 2},
             {Action::recovery, gui, 78, 2}, {Action::recovery, gui + 1, 78, 2}}) {
      if (!status.BeginPrivacyDrain(decision) || status.privacy_drained ||
          !status.ReceivePrivacyDrain(decision.attachment, status.privacy_drain, 7) ||
          status.privacy_drained != 7) return 68;
    }
    status.Merge({{"controllers", nlohmann::json::object()}, {"controller_sequence", 8}});
    if (status.privacy_drained || !status.BeginPrivacyDrain(initial) ||
        status.ReceivePrivacyDrain(gui, status.privacy_drain, 9) || status.privacy_drained) return 69;
  }

  // b11 各档：手机不发开启时走自动裁决，开启时接管同一机会并等待新采集。
  using Deferred = PrivacySessionPolicy::DeferredEnableAction;
  for (const auto mobile : {std::optional<bool>{}, std::optional{false}, std::optional{true}}) {
    PrivacySessionPolicy policy;
    AutomaticProbe probe;
    policy.Connected("A", true);
    policy.SetSupported("A", true);
    if (probe.Poll(policy, "A") != wait) return 58;
    const bool live_desktop = PreferUserDesktopInput(true, false);  // 前一拍服务采样仍是锁屏。
    probe.desktop_ready = live_desktop;
    if (mobile.value_or(false)) {
      policy.OnPrivacyCommand("A", PrivacyCommandFlag::enable);
      uint64_t deadline = 0;
      if (PrivacySessionPolicy::DeferredEnable(true, false, false, 100, deadline) != Deferred::wait ||
          deadline != 0 ||
          PrivacySessionPolicy::DeferredEnable(true, live_desktop, false, 200, deadline) != Deferred::wait ||
          deadline != 10200 ||
          PrivacySessionPolicy::DeferredEnable(false, live_desktop, true, 201, deadline) != Deferred::cancel ||
          PrivacySessionPolicy::DeferredEnable(true, live_desktop, true, 10200, deadline) != Deferred::expire ||
          PrivacySessionPolicy::DeferredEnable(true, live_desktop, true, 202, deadline) != Deferred::enable)
        return 59;
      ++probe.enabled;  // 显式意图提交，原自动候选不会再次提交。
    } else {
      if (probe.Poll(policy, "A") != activate) return 60;
    }
    if (probe.Poll(policy, "A") != none || probe.enabled != 1) return 61;
  }
#ifdef _WIN32
  if (!CheckCaptureRecovery(false) || !CheckCaptureRecovery(true)) return 62;
  if (!CheckControlPipe() || !CheckOverlappedDrain()) return 63;
  if (!CheckRecoveryRequest()) return 70;
  if (!CheckEmergencyOwner(false) || !CheckEmergencyOwner(true)) return 77;
#endif
  std::cout << "Remote privacy preferences passed\n";
}
