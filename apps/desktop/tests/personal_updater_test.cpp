#include "gui/features/updater/personal_update_controller.h"
#include "gui/features/updater/personal_update_handoff.h"
#include "gui/runtime/local_host_status.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winhttp.h>

#include <chrono>
#include <fstream>
#include <iostream>
#include <thread>

#include <nlohmann/json.hpp>

namespace {

namespace ota = crossdesk::personal_update;
namespace fs = std::filesystem;
using Json = nlohmann::json;
using namespace std::chrono_literals;

int failures = 0;
constexpr auto kHash = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";

void Expect(bool value, const char* description) {
  if (!value) {
    std::cerr << "FAIL: " << description << '\n';
    ++failures;
  }
}

Json Manifest() {
  const char* exe = "crossdesk-win-x64-v1.7.8-20261204.42.exe";
  const char* zip = "crossdesk-win-x64-portable-v1.7.8-20261204.42.zip";
  Json installer = {{"version", "1.7.8"}, {"build_id", "20261204.42"},
                    {"file_name", exe}, {"url", ota::ArtifactUrl(exe)},
                    {"sha256", kHash}, {"size", 3}, {"notes", "更新说明\n测试"}};
  Json portable = installer;
  portable["file_name"] = zip;
  portable["url"] = ota::ArtifactUrl(zip);
  return {{"schema_version", 1}, {"published_at", "2026-12-04T20:30:00+08:00"},
          {"windows_installer", installer}, {"windows_portable", portable}, {"android_arm64", nullptr}};
}

void TestManifest() {
  const Json correct = Manifest();
  std::optional<ota::Artifact> artifact;
  const auto parse = [&](const Json& data, ota::Channel channel = ota::Channel::Installer) {
    return ota::ParseManifest(data.dump(), channel, artifact);
  };
  Expect(parse(correct) && artifact && artifact->key == ota::VersionKey{1, 7, 8, 0, 20261204, 42},
         "有效安装清单与六元版本");
  Expect(parse(correct, ota::Channel::Portable) && artifact &&
             artifact->file_name.find("-portable-") != std::string::npos,
         "便携版严格选择 ZIP 通道");
  Json data = correct;
  data["windows_portable"] = nullptr;
  Expect(parse(data, ota::Channel::Portable) && !artifact, "便携版不回退到安装通道");
  data = correct;
  data.erase("windows_installer");
  Expect(parse(data) && !artifact, "缺省安装通道不回退到便携通道");
  data["windows_portable"] = nullptr;
  data["windows_installer"] = nullptr;
  Expect(parse(data) && !artifact, "全 null 清单有效");
  data["windows_portable"] = false;
  Expect(!parse(data, ota::Channel::Portable), "当前通道必须是对象或 null");
  Expect(parse(data) && !artifact, "非当前通道不影响检查");

  for (const auto* field : {"schema_version", "published_at"}) {
    data = correct;
    data.erase(field);
    Expect(!parse(data), field);
  }
  for (const Json invalid : {Json(2), Json(1.0), Json(true), Json("1")}) {
    data = correct;
    data["schema_version"] = invalid;
    Expect(!parse(data), "schema_version 必须为整数 1");
  }
  for (const auto* timestamp : {"2026-02-29T09:00:00Z", "2026-13-04T09:00:00Z",
                               "2026-12-04T24:00:00Z", "2026-12-04T09:00:00",
                               "2026-12-04T09:00:00+08:99", "2026-12-04T09:00:00.Z"}) {
    data = correct;
    data["published_at"] = timestamp;
    Expect(!parse(data), timestamp);
  }
  data["published_at"] = "2024-02-29T09:00:00.123Z";
  Expect(parse(data), "合法闰日及 UTC 小数秒");
  for (const auto* field : {"version", "build_id", "file_name", "url", "size", "sha256", "notes"}) {
    data = correct;
    data["windows_installer"].erase(field);
    Expect(!parse(data), field);
  }
  for (const Json invalid : {Json(1.0), Json(false), Json(0), Json(-1), Json(536870913), Json("3")}) {
    data = correct;
    data["windows_installer"]["size"] = invalid;
    Expect(!parse(data), "精确字节数必须为范围内正整数");
  }
  for (const auto* invalid : {"https://version.crossdesk.cn/version.json",
                             "https://downloads.crossdesk.cn/crossdesk-win-x64-v1.7.8-20261204.42.exe",
                             "https://crossdesk.cn/crossdesk-releases/crossdesk-win-x64-v1.7.8-20261204.42.exe",
                             "https://8.138.201.116.example/crossdesk-releases/crossdesk-win-x64-v1.7.8-20261204.42.exe",
                             "https://8.138.201.116@127.0.0.1/crossdesk-releases/a.exe",
                             "http://8.138.201.116/crossdesk-releases/crossdesk-win-x64-v1.7.8-20261204.42.exe",
                             "https://8.138.201.116:443/crossdesk-releases/crossdesk-win-x64-v1.7.8-20261204.42.exe",
                             "https://8.138.201.116/crossdesk-releases/../crossdesk-win-x64-v1.7.8-20261204.42.exe",
                             "https://8.138.201.116/crossdesk-releases/%2e%2e/a.exe",
                             "https://8.138.201.116/crossdesk-releases/crossdesk-win-x64-v1.7.8-20261204.42.exe?x=1",
                             "https://8.138.201.116/crossdesk-releases/crossdesk-win-x64-v1.7.8-20261204.42.exe#x",
                             "https://8.138.201.116/crossdesk-releases/different.exe"}) {
    data = correct;
    data["windows_installer"]["url"] = invalid;
    Expect(!parse(data), invalid);
  }
  for (const auto* name : {"../evil.exe", "x/evil.exe", R"(x\evil.exe)", "a..b.exe", "a b.exe",
                          "a%2eb.exe", "a.zip", "aux.exe", "LPT1.exe", "名.exe"}) {
    data = correct;
    data["windows_installer"]["file_name"] = name;
    data["windows_installer"]["url"] = ota::ArtifactUrl(name);
    Expect(!parse(data), "拒绝越界路径、Windows 设备名或错误的通道后缀");
  }
  data = correct;
  data["windows_portable"] = data["windows_installer"];
  Expect(!parse(data, ota::Channel::Portable), "便携通道拒绝 EXE");
  data = correct;
  data["windows_installer"]["sha256"] = std::string(64, 'A');
  Expect(!parse(data), "仅接受小写 SHA-256");
  data = correct;
  data["windows_installer"]["notes"] = std::string(4097, 'a');
  Expect(!parse(data), "说明最多 4096 字节");
  data["windows_installer"]["notes"] = std::string("text\0continued", 14);
  Expect(!parse(data), "不允许说明含控制符");
  data["windows_installer"]["notes"] = "";
  Expect(parse(data), "允许空说明");

  const auto body = correct.dump();
  for (const auto& invalid : {std::string{}, body.substr(0, body.size() - 1),
                              "\xef\xbb\xbf" + body, body + "garbage",
                              "{\"schema_version\":1," + body.substr(1),
                              body + std::string(ota::kManifestLimit, ' ')}) {
    Expect(!ota::ParseManifest(invalid, ota::Channel::Installer, artifact),
           "拒绝截断、BOM、尾部数据、重复键和超大清单");
    Expect(!artifact, "解析失败禁止保留候选包");
  }
}

void TestVersions() {
  const auto current = ota::LocalVersion("v1.7.10-20261214", "20261214.1");
  Expect(current && current == ota::LocalVersion("1.7.10", "20261214.1") &&
             current > ota::LocalVersion("1.7.9-1", "20261210.30"),
         "官方三段版本和独立构建号应高于旧自用版");
  Expect(ota::LocalVersion("v1.7.8-20261204", "") == ota::LocalVersion("1.7.8", "20261204.0"),
         "旧版日期与 .0 回落一致");
  Expect(ota::LocalVersion("V1.7.8-1-20261204", "") == ota::LocalVersion("1.7.8-1", "20261204"),
         "兼容旧补丁号及日期");
  Expect(ota::LocalVersion("1.7", "") == ota::VersionKey{1, 7, 0, 0, 0, 0},
         "本地开发版允许缺省段");
  Expect(ota::LocalVersion("1.7.8", "20261204.10") > ota::LocalVersion("1.7.8", "20261204.9"),
         "同日序号按整数比较");
  Expect(ota::LocalVersion("1.7.8", "20261205") > ota::LocalVersion("1.7.8", "20261204.999"),
         "同版本按日期比较");
  Expect(ota::LocalVersion("1.7.9", "20260101") > ota::LocalVersion("1.7.8-99", "20261204.9"),
         "补丁版优先于日期及热修号");
  Expect(ota::LocalVersion("1.7.8-1", "20260101") > ota::LocalVersion("1.7.8", "20261204.9"),
         "热修号优先于日期");
  Expect(ota::LocalVersion("2.0.0", "") > ota::LocalVersion("1.99.99", "20261204.99"),
         "大版本防降级");
  std::optional<ota::Artifact> artifact;
  for (const auto* build : {"", "20261204.", "20261204.18446744073709551616", "20261204.-1",
                           "20260230", "20261204.1.2", "2026-12-04"}) {
    auto data = Manifest();
    data["windows_installer"]["build_id"] = build;
    Expect(!ota::ParseManifest(data.dump(), ota::Channel::Installer, artifact), build);
  }
  for (const auto* version : {"1.7", "1.7.8-20261204", "1.7.8-12345", "1.7.8-alpha", "1.7.8.9",
                             "18446744073709551616.0.0"}) {
    auto data = Manifest();
    data["windows_installer"]["version"] = version;
    Expect(!ota::ParseManifest(data.dump(), ota::Channel::Installer, artifact), version);
  }
}

void TestVerification() {
  const auto part = fs::temp_directory_path() /
      ("crossdesk-ota-test-" + std::to_string(GetCurrentProcessId()) + ".part");
  ota::Artifact artifact;
  artifact.sha256 = kHash;
  artifact.size = 3;
  std::atomic<bool> cancelled{false};
  std::ofstream(part, std::ios::binary) << "abc";
  Expect(ota::VerifyDownloadedFile(part, artifact, cancelled) == ota::Verification::Valid && fs::exists(part),
         "正确哈希及精确字节数通过");
  for (const auto* damaged : {"abd", "ab", "abcd"}) {
    std::ofstream(part, std::ios::binary | std::ios::trunc) << damaged;
    Expect(ota::VerifyDownloadedFile(part, artifact, cancelled) == ota::Verification::Mismatch &&
               !fs::exists(part), "拒绝篡改、截断、超出大小，立即删除");
  }
  std::ofstream(part, std::ios::binary) << "abc";
  cancelled.store(true);
  Expect(ota::VerifyDownloadedFile(part, artifact, cancelled) == ota::Verification::Cancelled &&
             !fs::exists(part), "取消时删除待核验文件");
}

std::atomic<int> checks{0};
std::atomic<bool> wait_for_cancel{false};
std::atomic<bool> check_error{false};
std::atomic<bool> invalid_manifest{false};

ota::Result FakeCheck(std::string& body, const std::atomic<bool>& cancelled) {
  ++checks;
  while (wait_for_cancel.load() && !cancelled.load()) std::this_thread::sleep_for(1ms);
  if (cancelled.load()) return {ota::Error::Cancelled};
  if (check_error.load()) return {ota::Error::Network, ERROR_WINHTTP_TIMEOUT};
  body = invalid_manifest.load() ? "invalid" : Manifest().dump();
  return {ota::Error::None, 0, 200};
}

bool Finish(ota::Controller& controller, std::chrono::seconds timeout = 3s) {
  const auto end = std::chrono::steady_clock::now() + timeout;
  while (std::chrono::steady_clock::now() < end) {
    if (controller.Poll()) return true;
    std::this_thread::sleep_for(5ms);
  }
  controller.Stop();
  return false;
}

fs::path verified_path;
fs::path revealed_path;

ota::Result VerifyFixture(const ota::Artifact& artifact, ota::Progress& progress, fs::path& file) {
  verified_path = fs::temp_directory_path() /
      ("crossdesk-ota-ready-" + std::to_string(GetCurrentProcessId()) + "-" + artifact.file_name);
  std::ofstream(verified_path, std::ios::binary) << "abc";
  progress.received.store(3);
  progress.verifying.store(true);
  if (ota::VerifyDownloadedFile(verified_path, artifact, progress.cancelled) != ota::Verification::Valid)
    return {ota::Error::Integrity};
  file = verified_path;
  return {};
}

bool CaptureReveal(const fs::path& file) {
  revealed_path = file;
  return !file.empty() && fs::exists(file);
}

void TestVerifiedDownloadSurvivesCheck() {
  ota::Controller controller(ota::LocalVersion("1.7.8", "20261204.41"), FakeCheck,
                             VerifyFixture, CaptureReveal);
  controller.Check(false);
  if (!Finish(controller) || controller.state() != ota::State::Available || !controller.artifact()) {
    Expect(false, "检查清单后应发现可下载的新版本");
    return;
  }
  const auto expected = *controller.artifact();
  for (bool invalid : {false, true}) {
    check_error = !invalid;
    invalid_manifest = invalid;
    controller.Check(false);
    controller.Download();
    Expect(controller.state() == ota::State::Checking && controller.artifact() && verified_path.empty(),
           "复查期间保留候选但拒绝并发下载");
    Expect(Finish(controller) && controller.check_failed() && controller.artifact() &&
               controller.artifact()->key == expected.key && controller.artifact()->sha256 == expected.sha256,
           "网络或解析失败保留上次有效清单");
  }
  invalid_manifest = false;
  controller.Download();
  const auto ready = ota::kCurrentChannel == ota::Channel::Portable ? ota::State::PortableReady :
                                                                     ota::State::ReadyToInstall;
  const bool finished = Finish(controller);
  Expect(finished && controller.state() == ready && controller.has_verified_download(),
         "当前通道下载校验后应进入就绪状态");
  if (finished && controller.state() == ready) {
    if (ota::kCurrentChannel == ota::Channel::Portable) {
      Expect(!controller.PrepareInstall(), "便携包不得接管安装门禁");
      controller.Install();
      Expect(controller.state() == ota::State::PortableReady, "便携包不得启动安装器");
    }
    controller.Reveal();
    const auto previous_path = revealed_path;
    Expect(!previous_path.empty() && previous_path == verified_path, "打开目录应收到已校验文件路径");
    const int previous_checks = checks.load();
    controller.Check(false);
    Expect(!controller.Poll() && checks.load() == previous_checks && controller.state() == ready,
           "已校验文件就绪时拒绝复查并保留状态");
    const auto& artifact = controller.artifact();
    Expect(artifact && artifact->key == expected.key && artifact->file_name == expected.file_name &&
               artifact->sha256 == expected.sha256, "复查后保留已校验的更新包信息");
    revealed_path.clear();
    controller.Reveal();
    Expect(!previous_path.empty() && revealed_path == previous_path && controller.error().error == ota::Error::None,
           "复查后仍可打开同一已校验文件所在目录");
  }
  std::error_code error;
  if (!verified_path.empty()) fs::remove(verified_path, error);
}

void TestController() {
  ota::Controller controller(ota::LocalVersion("1.7.8", "20261204.42"), FakeCheck);
  check_error.store(true);
  controller.Check(true);
  controller.Check(true);
  Expect(Finish(controller) && controller.state() == ota::State::Failed && checks == 1 &&
             controller.error().native_error == ERROR_WINHTTP_TIMEOUT &&
             std::string_view(controller.check_details().parse) == "not-run",
         "启动检查失败可见，保留脱敏诊断且只发起一次");
  controller.Check(true);
  Expect(checks == 1 && controller.state() == ota::State::Failed, "启动检查结束后不轮询");
  controller.Check(false);
  Expect(Finish(controller) && controller.state() == ota::State::Failed && checks == 2,
         "手动检查显示错误");
  check_error.store(false);
  invalid_manifest.store(true);
  controller.Check(false);
  Expect(Finish(controller) && controller.state() == ota::State::Failed && checks == 3 &&
             controller.error().http_status == 200 &&
             std::string_view(controller.check_details().parse) == "invalid" &&
             controller.check_details().remote_build_id.empty(),
         "清单解析失败区分于网络失败，只保留状态与解析结果");
  invalid_manifest.store(false);
  controller.Check(false);
  Expect(Finish(controller) && controller.state() == ota::State::UpToDate && checks == 4 &&
             controller.error().http_status == 200 &&
             std::string_view(controller.check_details().parse) == "ok" &&
             controller.check_details().remote_build_id == "20261204.42",
         "同一构建号重试后显示已是最新，无重复升级");
  ota::Controller newer(ota::LocalVersion("1.7.9", ""), FakeCheck);
  newer.Check(false);
  Expect(Finish(newer) && newer.state() == ota::State::UpToDate, "远端低版本不会降级");
  ota::Controller older(ota::LocalVersion("1.7.8", "20261204.9"), FakeCheck);
  older.Check(false);
  Expect(Finish(older) && older.state() == ota::State::Available, "同日更新序号显示新版");
  wait_for_cancel.store(true);
  const auto start = std::chrono::steady_clock::now();
  controller.Check(false);
  controller.Stop();
  Expect(std::chrono::steady_clock::now() - start < 1s, "Stop 取消并回收检查任务");
  wait_for_cancel.store(false);
}

void TestInstallationAdmission() {
  const auto name = L"Local\\CrossDeskOtaTest-" + std::to_wstring(GetCurrentProcessId());
  std::atomic<unsigned> active{0};
  ota::InstallationGate gate;
  {
    const ota::AdmissionAttempt incoming(active, name.c_str());
    Expect(static_cast<bool>(incoming) && active == 1, "无交接时可接入且计入尚未登记的连接");
    Expect(gate.Begin(name.c_str()) && active == 1, "开始交接后的空闲检查仍看到在途接入");
  }
  Expect(active == 0, "在途接入已退出");
  std::thread simultaneous([&] {
    const ota::AdmissionAttempt transfer(active, name.c_str());
    Expect(!transfer, "交接期间，另一线程不能启动传输");
  });
  simultaneous.join();
  ota::InstallationGate competing;
  Expect(!competing.Begin(name.c_str()), "同一门禁不能同时交给两个更新器");
  gate.Finish(false);
  {
    const ota::AdmissionAttempt after_cancel(active, name.c_str());
    Expect(static_cast<bool>(after_cancel), "拒绝授权或启动失败后立即恢复接入");
  }
  Expect(gate.Begin(name.c_str()), "取消后可重新交接");
  HANDLE installer = OpenEventW(SYNCHRONIZE, FALSE, name.c_str());
  Expect(installer != nullptr, "已启动安装器可接力持有门禁");
  gate.Finish(true);
  Expect(ota::InstallationBlocksAdmission(name.c_str()), "前端退出后仍拒绝接入");
  if (installer) CloseHandle(installer);
  Expect(!ota::InstallationBlocksAdmission(name.c_str()), "安装器退出后恢复接入");
}

std::atomic<int> launch_calls{0};
std::atomic<int> launch_mode{0};  // 0=ok, 1=cancelled, 2=launch_error
HANDLE fake_installer_gate_handle = nullptr;
std::wstring fake_installer_gate_name;

ota::Result FakeLaunchInstaller(const ota::Artifact&, const fs::path&,
                                const std::atomic<bool>&) {
  ++launch_calls;
  const int mode = launch_mode.load();
  if (mode == 1) return {ota::Error::Cancelled, ERROR_CANCELLED};
  if (mode == 2) return {ota::Error::Launch, ERROR_TIMEOUT};
  if (!fake_installer_gate_name.empty()) {
    fake_installer_gate_handle =
        OpenEventW(SYNCHRONIZE, FALSE, fake_installer_gate_name.c_str());
  }
  return {};
}

void TestActiveSessionPreflightAndDeduplication() {
  using ota::Channel;
  using ota::ConfirmationBinding;
  using ota::ConfirmReverifyOutcome;
  using ota::EvaluateConfirmReverify;
  using ota::EvaluatePreflight;
  using ota::PreflightAction;
  using ota::PreflightBlockReason;
  using ota::SessionDirection;
  using ota::SessionSideSnapshot;

  SessionSideSnapshot empty;
  {
    const auto d = EvaluatePreflight(Channel::Portable, true, empty);
    Expect(d.action == PreflightAction::Blocked &&
               d.block_reason == PreflightBlockReason::PortableChannel,
           "便携版必须硬拦，绝不进入安装或二次确认");
  }
  {
    const auto d = EvaluatePreflight(Channel::Installer, false, empty);
    Expect(d.action == PreflightAction::Blocked &&
               d.block_reason == PreflightBlockReason::NoVerifiedDownload,
           "未就绪校验包必须硬拦");
  }
  {
    const auto d = EvaluatePreflight(Channel::Installer, true, empty, empty);
    Expect(d.action == PreflightAction::InstallIdle && d.total_count == 0,
           "两端均空闲时直接走免确认安装");
  }

  // 硬拦优先矩阵：文件传输/file_only、Connecting/信任/隐私恢复、锁屏、宿主异常、断开自动锁屏。
  {
    SessionSideSnapshot fe;
    fe.inbound_keys = {"in:peerA#1"};
    fe.transfer_or_file = true;
    const auto d = EvaluatePreflight(Channel::Installer, true, fe, empty);
    Expect(d.action == PreflightAction::Blocked &&
               d.block_reason == PreflightBlockReason::TransferOrFileSession,
           "前端存在文件传输或独立 file_only 会话时硬拦且不弹确认");
  }
  {
    SessionSideSnapshot host;
    host.inbound_keys = {"in:peerA#1"};
    host.transfer_or_file = true;
    const auto d = EvaluatePreflight(Channel::Installer, true, empty, host);
    Expect(d.action == PreflightAction::Blocked &&
               d.block_reason == PreflightBlockReason::TransferOrFileSession,
           "宿主存在独立 file_only 或文件传输时硬拦且不弹确认");
  }
  {
    SessionSideSnapshot fe;
    fe.outbound_keys = {"out:peerB#2"};
    fe.transitioning = true;
    const auto d = EvaluatePreflight(Channel::Installer, true, fe);
    Expect(d.action == PreflightAction::Blocked &&
               d.block_reason == PreflightBlockReason::ConnectionTransitioning,
           "连接建立/待信任/清理中硬拦");
  }
  {
    SessionSideSnapshot host;
    host.privacy_recovery = true;
    const auto d = EvaluatePreflight(Channel::Installer, true, empty, host);
    Expect(d.action == PreflightAction::Blocked &&
               d.block_reason == PreflightBlockReason::ConnectionTransitioning,
           "隐私拓扑恢复未完成时硬拦");
  }
  {
    SessionSideSnapshot fe;
    fe.inbound_keys = {"in:peerA#1"};
    fe.desktop_locked = true;
    const auto d = EvaluatePreflight(Channel::Installer, true, fe);
    Expect(d.action == PreflightAction::Blocked &&
               d.block_reason == PreflightBlockReason::DesktopLockedOrUnavailable,
           "锁屏/安全桌面/状态未知硬拦优先于活动会话确认");
  }
  {
    SessionSideSnapshot host;
    host.host_or_install_unavailable = true;
    const auto d = EvaluatePreflight(Channel::Installer, true, empty, host);
    Expect(d.action == PreflightAction::Blocked &&
               d.block_reason == PreflightBlockReason::HostOrInstallUnavailable,
           "宿主异常/旧宿主非空闲/目录或SCM不符硬拦");
  }
  {
    SessionSideSnapshot host;
    host.inbound_keys = {"in:peerA#5"};
    host.will_lock_on_disconnect = true;
    const auto d = EvaluatePreflight(Channel::Installer, true, empty, host);
    Expect(d.action == PreflightAction::Blocked &&
               d.block_reason == PreflightBlockReason::DisconnectLockRequired,
           "开启断开自动锁屏且断开当前入站会话必锁屏时硬拦，禁止绕过锁屏");
  }
  {
    SessionSideSnapshot fe;
    fe.outbound_keys = {"out:remote1#3"};
    fe.will_lock_on_disconnect = true;
    const auto d = EvaluatePreflight(Channel::Installer, true, fe);
    Expect(d.action == PreflightAction::NeedConfirm &&
               d.direction == SessionDirection::Outbound && d.total_count == 1,
           "仅有出站控端会话时本地断开锁屏不误拦");
  }

  // 去重与仅宿主入站控制场景。
  {
    SessionSideSnapshot fe;
    fe.inbound_keys = {"in:peer1#7"};
    SessionSideSnapshot host;
    host.inbound_keys = {"in:peer1#7"};
    const auto d = EvaluatePreflight(Channel::Installer, true, fe, host);
    Expect(d.action == PreflightAction::NeedConfirm &&
               d.direction == SessionDirection::Inbound &&
               d.inbound_count == 1 && d.outbound_count == 0 && d.total_count == 1,
           "前端镜像与宿主原始入站会话按 ID+epoch 去重为 1 个");
  }
  {
    SessionSideSnapshot host;
    host.inbound_keys = {"in:hostonly#9"};
    const auto d = EvaluatePreflight(Channel::Installer, true, empty, host);
    Expect(d.action == PreflightAction::NeedConfirm &&
               d.direction == SessionDirection::Inbound && d.total_count == 1,
           "仅宿主存在入站控制会话时仍正确进入二次确认");
  }
  {
    SessionSideSnapshot fe;
    fe.inbound_keys = {"in:peer1#7"};
    fe.outbound_keys = {"out:peer2#4"};
    SessionSideSnapshot host;
    host.inbound_keys = {"in:peer1#7"};
    const auto d = EvaluatePreflight(Channel::Installer, true, fe, host);
    Expect(d.action == PreflightAction::NeedConfirm &&
               d.direction == SessionDirection::Both &&
               d.inbound_count == 1 && d.outbound_count == 1 && d.total_count == 2,
           "双向活动远控去重汇总正确");

    const ConfirmationBinding binding{kHash, d.session_token, 42, d.direction, d.total_count};
    Expect(EvaluateConfirmReverify(binding, kHash, 42, d) ==
               ConfirmReverifyOutcome::InstallAfterDisconnect,
           "确认后包哈希、管道代次与会话集合一致允许继续交棒");
    Expect(EvaluateConfirmReverify(binding, "0000", 42, d) ==
               ConfirmReverifyOutcome::Rejected,
           "换包导致哈希变化必须作废确认");
    Expect(EvaluateConfirmReverify(binding, kHash, 43, d) ==
               ConfirmReverifyOutcome::Rejected,
           "宿主管道代次变化必须作废确认");
    SessionSideSnapshot changed_fe = fe;
    changed_fe.outbound_keys.push_back("out:peer3#5");
    const auto d_changed = EvaluatePreflight(Channel::Installer, true, changed_fe, host);
    Expect(EvaluateConfirmReverify(binding, kHash, 42, d_changed) ==
               ConfirmReverifyOutcome::Rejected,
           "新会话接入导致集合变化必须作废确认");
    const auto d_idle = EvaluatePreflight(Channel::Installer, true, empty, empty);
    Expect(EvaluateConfirmReverify(binding, kHash, 42, d_idle) ==
               ConfirmReverifyOutcome::InstallIdle,
           "确认后会话已自行优雅断开时可直接走空闲安装");
  }
}

void TestTwoPhaseHandoffStateMachine() {
  if (ota::kCurrentChannel != ota::Channel::Installer) return;
  const auto gate_name =
      L"Local\\CrossDeskOtaC9Test-" + std::to_wstring(GetCurrentProcessId());
  fake_installer_gate_name = gate_name;
  launch_calls.store(0);
  verified_path.clear();

  ota::Controller controller(ota::LocalVersion("1.7.8", "20261204.41"), FakeCheck,
                             VerifyFixture, CaptureReveal, FakeLaunchInstaller);
  controller.Check(false);
  if (!Finish(controller) || controller.state() != ota::State::Available) {
    Expect(false, "C9 交棒测试应检测到新版本");
    return;
  }
  controller.Download();
  if (!Finish(controller) || controller.state() != ota::State::ReadyToInstall) {
    Expect(false, "C9 交棒测试下载后应进入 ReadyToInstall");
    return;
  }

  // 1) UAC 取消：释放门禁、回到 ReadyToInstall，不断开远控会话。
  launch_mode.store(1);
  Expect(controller.PrepareInstall(gate_name.c_str()), "UAC 取消场景获取门禁");
  controller.Install(true);
  Expect(Finish(controller) && controller.state() == ota::State::ReadyToInstall &&
             !controller.gate_active() &&
             !ota::InstallationBlocksAdmission(gate_name.c_str()),
         "UAC 取消后保持 ReadyToInstall 且释放门禁，不触发断连");

  // 2) UAC 通过且 .onInit ready，但排空失败/超时/转锁：AbortHandoff 撤销门禁并保留已验包。
  launch_mode.store(0);
  Expect(controller.PrepareInstall(gate_name.c_str()), "排空失败场景获取门禁");
  controller.Install(true);
  Expect(Finish(controller) && controller.state() == ota::State::DrainingForInstall &&
             controller.gate_active() &&
             ota::InstallationBlocksAdmission(gate_name.c_str()),
         "收到安装器 ready 后进入 DrainingForInstall 且持续阻塞新接入");
  {
    std::atomic<unsigned> active{0};
    const ota::AdmissionAttempt blocked(active, gate_name.c_str());
    Expect(!blocked, "排空期间 AdmissionAttempt 必须拦截新会话与新传输");
  }
  controller.AbortHandoff(true);
  Expect(controller.state() == ota::State::ReadyToInstall &&
             !controller.gate_active() &&
             !ota::InstallationBlocksAdmission(gate_name.c_str()),
         "排空失败调用 AbortHandoff 后撤销门禁使安装器中止并保留已验包");
  if (fake_installer_gate_handle) {
    CloseHandle(fake_installer_gate_handle);
    fake_installer_gate_handle = nullptr;
  }

  // 3) UAC 通过且 .onInit ready，礼貌断连与排空完成：CommitHandoff 交棒退出。
  launch_mode.store(0);
  Expect(controller.PrepareInstall(gate_name.c_str()), "排空成功场景获取门禁");
  controller.Install(true);
  Expect(Finish(controller) && controller.state() == ota::State::DrainingForInstall &&
             fake_installer_gate_handle != nullptr,
         "二次交棒进入 DrainingForInstall 且安装器持有门禁句柄");
  Expect(controller.CommitHandoff() && controller.state() == ota::State::ExitForInstall &&
             !controller.gate_active() &&
             ota::InstallationBlocksAdmission(gate_name.c_str()),
         "排空完成后 CommitHandoff 保持全局门禁置位并转入 ExitForInstall");
  if (fake_installer_gate_handle) {
    CloseHandle(fake_installer_gate_handle);
    fake_installer_gate_handle = nullptr;
  }
  Expect(!ota::InstallationBlocksAdmission(gate_name.c_str()),
         "安装器退出关闭门禁句柄后恢复接入");

  std::error_code error;
  if (!verified_path.empty()) fs::remove(verified_path, error);
}

void TestPostReadyHandoffAndServicePrecheck() {
  using ota::Channel;
  using ota::ConfirmationBinding;
  using ota::ConfirmReverifyOutcome;
  using ota::EvaluatePostReadyHandoff;
  using ota::EvaluatePreflight;
  using ota::IsServiceRegistrationAllowedForOta;
  using ota::PreflightBlockReason;
  using ota::SessionSideSnapshot;

  // M02: UAC 期间断管、重连换代次、转锁、新文件/file_only 会话或新远控会话均须在断连前拒绝。
  SessionSideSnapshot fe;
  fe.outbound_keys = {"out:remote1#1"};
  SessionSideSnapshot host;
  host.inbound_keys = {"in:ctrl1#7"};
  const auto initial = EvaluatePreflight(Channel::Installer, true, fe, host);
  const std::optional<ConfirmationBinding> binding = ConfirmationBinding{
      kHash, initial.session_token, 10, initial.direction, initial.total_count};

  {
    const auto d = EvaluatePostReadyHandoff(
        true, binding, kHash, 10, Channel::Installer, true, fe, host);
    Expect(d.outcome == ConfirmReverifyOutcome::Rejected &&
               d.block_reason == PreflightBlockReason::HostOrInstallUnavailable,
           "UAC 等待期间宿主断管后 ready 必须立即中止且不断开任何远控");
  }
  {
    const auto d = EvaluatePostReadyHandoff(
        false, binding, kHash, 11, Channel::Installer, true, fe, host);
    Expect(d.outcome == ConfirmReverifyOutcome::Rejected &&
               d.block_reason == PreflightBlockReason::HostOrInstallUnavailable,
           "UAC 期间宿主重连导致管道代次变化必须中止且不断开任何远控");
  }
  {
    SessionSideSnapshot locked_fe = fe;
    locked_fe.desktop_locked = true;
    const auto d = EvaluatePostReadyHandoff(
        false, binding, kHash, 10, Channel::Installer, true, locked_fe, host);
    Expect(d.outcome == ConfirmReverifyOutcome::Rejected &&
               d.block_reason == PreflightBlockReason::DesktopLockedOrUnavailable,
           "UAC 期间桌面转锁必须中止且不断开任何远控");
  }
  {
    SessionSideSnapshot file_host = host;
    file_host.transfer_or_file = true;
    const auto d = EvaluatePostReadyHandoff(
        false, binding, kHash, 10, Channel::Installer, true, fe, file_host);
    Expect(d.outcome == ConfirmReverifyOutcome::Rejected &&
               d.block_reason == PreflightBlockReason::TransferOrFileSession,
           "UAC 期间宿主出现文件传输或 file_only 会话必须中止且不断开任何远控");
  }
  {
    SessionSideSnapshot extra_fe = fe;
    extra_fe.outbound_keys.push_back("out:remote2#2");
    const auto d = EvaluatePostReadyHandoff(
        false, binding, kHash, 10, Channel::Installer, true, extra_fe, host);
    Expect(d.outcome == ConfirmReverifyOutcome::Rejected &&
               d.block_reason == PreflightBlockReason::ConnectionTransitioning,
           "UAC 期间新增未确认会话必须中止，绝不混入断连名单");
  }
  {
    const auto d = EvaluatePostReadyHandoff(
        false, binding, kHash, 10, Channel::Installer, true, fe, host);
    Expect(d.outcome == ConfirmReverifyOutcome::InstallAfterDisconnect &&
               d.block_reason == PreflightBlockReason::None,
           "ready 后管道、双端无硬拦且会话代次完全一致才允许断开已确认会话");
  }
  {
    SessionSideSnapshot empty;
    const auto d = EvaluatePostReadyHandoff(
        false, binding, kHash, 10, Channel::Installer, true, empty, empty);
    Expect(d.outcome == ConfirmReverifyOutcome::InstallIdle &&
               d.block_reason == PreflightBlockReason::None,
           "ready 时已确认会话已全部自然结束则免断连直接推进");
  }

  // m01: 预检区分未安装与已停止；已停止服务须校验同目录二进制（兼容禁用态），路径不符必须拦截。
  Expect(IsServiceRegistrationAllowedForOta(false, true, false, false, false, false, false, false),
         "独立模式服务未安装允许升级");
  Expect(IsServiceRegistrationAllowedForOta(false, false, true, false, true, false, true, false),
         "独立模式已停服务且路径匹配允许升级");
  Expect(IsServiceRegistrationAllowedForOta(false, false, true, false, false, true, true, true),
         "独立模式同目录已禁用服务兼容升级");
  Expect(!IsServiceRegistrationAllowedForOta(false, false, true, false, false, true, false, false),
         "独立模式已停服务但二进制路径不符必须拦截");
  Expect(!IsServiceRegistrationAllowedForOta(false, false, true, false, false, true, false, true),
         "独立模式已禁用服务但二进制路径不符必须拦截");
  Expect(!IsServiceRegistrationAllowedForOta(false, false, false, true, false, true, true, true),
         "独立模式运行中服务状态异常必须拦截");
  Expect(IsServiceRegistrationAllowedForOta(true, false, false, true, true, false, true, false),
         "托管模式仅运行中且登记当前目录允许升级");
  Expect(!IsServiceRegistrationAllowedForOta(true, false, true, false, true, false, true, false),
         "托管模式服务已停必须拦截");
}

void TestOutboundZombieClassificationAndHostRecovery() {
  using ota::Channel;
  using ota::ClassifyOutboundSessionForOta;
  using ota::EvaluatePreflight;
  using ota::OutboundSessionOtaClass;
  using ota::OutboundSessionOtaState;
  using ota::PreflightAction;
  using ota::PreflightBlockReason;
  using ota::SessionDirection;
  using ota::SessionSideSnapshot;

  // 1) 已完成清理的 closing_==true 残留对象不再误报 transitioning。
  {
    OutboundSessionOtaState zombie;
    zombie.closing = true;
    Expect(ClassifyOutboundSessionForOta(zombie) == OutboundSessionOtaClass::Ignore,
           "已完成清理的 closing 僵尸会话应忽略，不触发 transitioning");

    SessionSideSnapshot fe;
    if (ClassifyOutboundSessionForOta(zombie) == OutboundSessionOtaClass::Transitioning) {
      fe.transitioning = true;
    }
    const auto d = EvaluatePreflight(Channel::Installer, true, fe, SessionSideSnapshot{});
    Expect(d.action == PreflightAction::InstallIdle &&
               d.block_reason == PreflightBlockReason::None,
           "仅剩已清理完毕的 closing 残留对象时预检应返回 InstallIdle");
  }

  // 2) closing 期间仍有活跃清理、流恢复或 LAN 未排空时必须继续拦截为 Transitioning。
  {
    OutboundSessionOtaState active_cleanup;
    active_cleanup.closing = true;
    active_cleanup.has_active_cleanup = true;
    Expect(ClassifyOutboundSessionForOta(active_cleanup) ==
               OutboundSessionOtaClass::Transitioning,
           "closing 且仍有 session_cleanup/id_peer_close 任务时必须判为 Transitioning");

    OutboundSessionOtaState recovering;
    recovering.closing = true;
    recovering.in_recovery = true;
    Expect(ClassifyOutboundSessionForOta(recovering) ==
               OutboundSessionOtaClass::Transitioning,
           "closing 且处于流恢复重连中必须判为 Transitioning");

    OutboundSessionOtaState lan_draining;
    lan_draining.closing = true;
    lan_draining.lan_unquiesced = true;
    Expect(ClassifyOutboundSessionForOta(lan_draining) ==
               OutboundSessionOtaClass::Transitioning,
           "closing 且 LAN 尚未排空时必须判为 Transitioning");
  }

  // 3) 非 closing 会话的稳态/文件/建链分类保持原语义。
  {
    OutboundSessionOtaState files_only;
    files_only.files_only = true;
    Expect(ClassifyOutboundSessionForOta(files_only) ==
               OutboundSessionOtaClass::TransferOrFile,
           "独立文件会话必须判为 TransferOrFile");

    OutboundSessionOtaState steady;
    steady.was_connected = true;
    steady.connected = true;
    Expect(ClassifyOutboundSessionForOta(steady) ==
               OutboundSessionOtaClass::SteadyOutbound,
           "已连上且非 polling_join 的出站会话必须判为 SteadyOutbound");

    OutboundSessionOtaState polling = steady;
    polling.polling_join = true;
    Expect(ClassifyOutboundSessionForOta(polling) ==
               OutboundSessionOtaClass::Transitioning,
           "polling_join 尚未结束的出站会话必须判为 Transitioning");

    OutboundSessionOtaState connecting;
    Expect(ClassifyOutboundSessionForOta(connecting) ==
               OutboundSessionOtaClass::Transitioning,
           "未建链完成的出站会话必须判为 Transitioning");
  }

  // 4) 托管模式下被控稳态分类及 HostDisplayRecovery 前端恢复同步归零回归。
  {
    crossdesk::HostDisplayRecovery recovery;
    recovery.AwaitFrontendRecovery(5);
    Expect(!recovery.FrontendRecoveryPending(),
           "未启用前端拓扑回报时不置位 FrontendRecoveryPending");

    recovery.ReportFrontendRecovery(
        Json{{"privacy_recovery_pending", false}, {"controller_sequence", uint64_t{5}}});
    Expect(!recovery.FrontendRecoveryPending(),
           "前端上报恢复完成后 FrontendRecoveryPending 保持 false");

    // 稳态被控：未开断开自动锁屏进 NeedConfirm；开启断开自动锁屏进 DisconnectLockRequired。
    SessionSideSnapshot fe_inbound;
    fe_inbound.inbound_keys = {"in:ctrlA#5"};
    SessionSideSnapshot host_inbound;
    host_inbound.inbound_keys = {"in:ctrlA#5"};
    host_inbound.privacy_recovery = recovery.FrontendRecoveryPending();
    const auto confirmable =
        EvaluatePreflight(Channel::Installer, true, fe_inbound, host_inbound);
    Expect(confirmable.action == PreflightAction::NeedConfirm &&
               confirmable.direction == SessionDirection::Inbound &&
               confirmable.total_count == 1,
           "托管模式稳态被控未开断开锁屏应进入 NeedConfirm");

    host_inbound.will_lock_on_disconnect = true;
    const auto lock_blocked =
        EvaluatePreflight(Channel::Installer, true, fe_inbound, host_inbound);
    Expect(lock_blocked.action == PreflightAction::Blocked &&
               lock_blocked.block_reason == PreflightBlockReason::DisconnectLockRequired,
           "托管模式稳态被控开启断开自动锁屏应拦截为 DisconnectLockRequired");

    // 刚断连：宿主发出空控制器列表 controller_sequence=6，等待前端回报恢复完成。
    recovery.AwaitFrontendRecovery(6);
    Expect(recovery.FrontendRecoveryPending(),
           "断连后空列表发布须置位 FrontendRecoveryPending");
    SessionSideSnapshot host_recovering;
    host_recovering.privacy_recovery = recovery.FrontendRecoveryPending();
    const auto recovering_decision =
        EvaluatePreflight(Channel::Installer, true, SessionSideSnapshot{}, host_recovering);
    Expect(recovering_decision.action == PreflightAction::Blocked &&
               recovering_decision.block_reason ==
                   PreflightBlockReason::ConnectionTransitioning,
           "前端隐私恢复尚未确认前应短暂拦截为 ConnectionTransitioning");

    // 滞后旧序列号不得提前归零。
    recovery.ReportFrontendRecovery(
        Json{{"privacy_recovery_pending", false}, {"controller_sequence", uint64_t{5}}});
    Expect(recovery.FrontendRecoveryPending(),
           "旧 controller_sequence 回报不得清除待确认恢复标志");

    // 新序列号回报 false 后立即归零并恢复 InstallIdle。
    recovery.ReportFrontendRecovery(
        Json{{"privacy_recovery_pending", false}, {"controller_sequence", uint64_t{6}}});
    Expect(!recovery.FrontendRecoveryPending(),
           "最新 controller_sequence 回报恢复完成后应立即归零");
    SessionSideSnapshot host_idle;
    host_idle.privacy_recovery = recovery.FrontendRecoveryPending();
    const auto idle_decision =
        EvaluatePreflight(Channel::Installer, true, SessionSideSnapshot{}, host_idle);
    Expect(idle_decision.action == PreflightAction::InstallIdle &&
               idle_decision.block_reason == PreflightBlockReason::None,
           "前端恢复归零后宿主空闲应返回 InstallIdle");
  }
}

ota::Result LiveCheck(std::string& body, const std::atomic<bool>& cancelled) {
  const auto result = ota::HttpGetText(body, cancelled);
  std::cout << "WinHTTP HTTP=" << result.http_status << ", code=" << result.native_error
            << ", body bytes=" << body.size() << '\n';
  if (result.error == ota::Error::None) std::cout << body << '\n';
  return result;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc == 2 && std::string_view(argv[1]) == "--live") {
    ota::Controller controller(ota::LocalVersion("1.7.8", "20261204.42"), LiveCheck);
    controller.Check(false);
    Expect(Finish(controller, 25s) && controller.state() == ota::State::UpToDate &&
               !controller.artifact(), "线上清单经实际 WinHTTP 检查为已是最新");
    if (!failures) std::cout << "UpToDate\n";
    return failures ? 1 : 0;
  }
  TestManifest();
  TestVersions();
  TestVerification();
  TestController();
  TestVerifiedDownloadSurvivesCheck();
  TestInstallationAdmission();
  TestActiveSessionPreflightAndDeduplication();
  TestTwoPhaseHandoffStateMachine();
  TestPostReadyHandoffAndServicePrecheck();
  TestOutboundZombieClassificationAndHostRecovery();
  if (!failures) std::cout << "personal_updater_test passed\n";
  return failures ? 1 : 0;
}
