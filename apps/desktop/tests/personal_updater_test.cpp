#include "gui/features/updater/personal_update_controller.h"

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
  if (!failures) std::cout << "personal_updater_test passed\n";
  return failures ? 1 : 0;
}
