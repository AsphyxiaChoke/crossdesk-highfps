#include "gui/features/settings/remote_display_settings_store.h"
#include "gui/features/settings/remote_device_preference_key.h"

#include <chrono>
#include <fstream>
#include <iostream>

int main() {
  using namespace crossdesk;
  const auto base = std::filesystem::temp_directory_path() /
      ("crossdesk-stream-settings-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  const auto path = base / "remote_display_resolutions.json";
  const auto fixed_path = base / "remote_display_resolutions.fixed.json";
  const auto signal = SignalDevicePreferenceKey("host", 9099, "123456789");
  const auto other_signal = SignalDevicePreferenceKey("other", 9099, "123456789");
  const auto other_port = SignalDevicePreferenceKey("host", 9100, "123456789");
  const auto lan = LanDevicePreferenceKey("123456789");
  const auto force = LanDevicePreferenceKey("force");
  const auto off = LanDevicePreferenceKey("off");
  const auto current = LanDevicePreferenceKey("existing");
  RemoteDisplaySettingsStore store;
  if (!store.Load(path) || !store.RememberVideoSettings(signal, {1, 120, 1}) ||
      !store.RememberToolbarSetting(signal, &ToolbarPreferences::audio, false) ||
      !store.RememberToolbarSetting(signal, &ToolbarPreferences::microphone, true) ||
      !store.RememberCursorMode(signal, StreamCursorMode::Hidden) ||
      !store.RememberSessionPreference(current, "game_mouse", false)) return 1;
  const nlohmann::json old{{signal, {{"quality", 2}, {"frame_rate", 60},
      {"video_preference", 1}, {"audio", true}, {"stats", true}, {"game_mouse_mode", 2}}},
      {lan, {{"quality", 0}, {"frame_rate", 60}, {"video_preference", 0},
             {"control_mouse", false}, {"microphone", true}, {"game_mouse_mode", 0}}},
      {force, {{"game_mouse_mode", 1}}}, {off, {{"game_mouse_mode", 2}}},
      {current, {{"game_mouse_mode", 1}}}};
  if (!store.MigrateLegacy(old) || !store.RememberSessionPreference(signal, "display_key", "monitor-1") ||
      !store.RememberSessionPreference(signal, "auto_fit", false) ||
      store.RememberSessionPreference(signal, "microphone", true) ||
      store.RememberSessionPreference(signal, "fullscreen", "invalid")) return 2;
  RemoteDisplaySettingsStore read;
  if (!read.Load(path)) return 3;
  const auto a = read.GetSessionPreferences(signal), b = read.GetSessionPreferences(lan);
  const auto av = read.GetVideoSettings(signal), bv = read.GetVideoSettings(lan);
  const auto tb = read.GetToolbarPreferences(signal);
  if (tb.audio || !tb.microphone || tb.cursor_mode != StreamCursorMode::Hidden ||
      a.contains("stats") || a.contains("game_mouse") ||
      a.value("display_key", "") != "monitor-1" || a.value("auto_fit", true) ||
      b.value("control_mouse", true) ||
      b.contains("microphone") || !av || av->frame_rate != 120 || av->preference != 1 || bv ||
      b.value("game_mouse", true) ||
      !read.GetSessionPreferences(force).value("game_mouse", false) ||
      read.GetSessionPreferences(off).value("game_mouse", true) ||
      read.GetSessionPreferences(current).value("game_mouse", true) ||
      !read.GetSessionPreferences(other_signal).empty() ||
      !read.GetSessionPreferences(other_port).empty() ||
      read.GetVideoSettings(other_signal) || read.GetVideoSettings(other_port)) return 4;
  if (!read.MigrateLegacy({{lan, {{"stats", true}}}}) || read.GetSessionPreferences(lan).contains("stats"))
    return 5;
  // 用户可以在没有启动鼠标捕获的情况下开启设置，再明确关闭；重连读到关闭。
  if (!read.RememberSessionPreference(current, "game_mouse", true) ||
      !read.GetSessionPreferences(current).value("game_mouse", false) ||
      !read.RememberSessionPreference(current, "game_mouse", false)) return 7;
  RemoteDisplaySettingsStore reconnected;
  if (!reconnected.Load(path) ||
      reconnected.GetSessionPreferences(current).value("game_mouse", true)) return 8;
  {
    auto doc = nlohmann::json::parse(std::ifstream(path));
    doc["extension"] = "retained";
    doc["session_preferences"][signal]["future_field"] = 17;
    std::ofstream(path, std::ios::trunc) << doc;
  }
  if (!read.Load(path) || !read.RememberSessionPreference(signal, "stats", true)) return 9;
  const auto saved = nlohmann::json::parse(std::ifstream(path));
  if (saved.at("extension") != "retained" ||
      saved.at("session_preferences").at(signal).at("future_field") != 17) return 10;
  {
    std::ofstream output(path, std::ios::trunc);
    output << "invalid";
  }
  if (read.Load(path) || read.RememberToolbarSetting(signal, &ToolbarPreferences::audio, true)) return 6;
  std::string original;
  if (!(std::ifstream(path) >> original) || original != "invalid") return 11;
  // 已经迁移过的 JSON 仍逐字段回退；显式 false 和未知属性不能被默认值覆盖。
  auto mixed = saved;
  mixed["session_preferences"][signal]["audio"] = true;
  mixed["session_preferences"][signal]["fullscreen"] = true;
  mixed["session_preferences"][lan]["audio"] = false;
  mixed["toolbar"][signal]["privacy_screen"] = true;
  mixed["toolbar"][signal]["future"] = 31;
  std::ofstream(path, std::ios::trunc) << mixed;
  if (!read.Load(path)) return 12;
  const auto loaded = read.GetToolbarPreferences(signal);
  if (!loaded.privacy_screen || loaded.audio || !loaded.microphone || !loaded.fullscreen ||
      loaded.lock_remote || loaded.cursor_mode != StreamCursorMode::Hidden ||
      read.GetToolbarPreferences(lan).audio || !read.GetToolbarPreferences(other_signal).audio) return 13;
  if (!read.RememberToolbarSetting(signal, &ToolbarPreferences::lock_remote, true) ||
      !read.RememberToolbarSetting(signal, &ToolbarPreferences::fullscreen, false) ||
      !read.RememberCursorMode(signal, StreamCursorMode::Local) ||
      !read.RememberVideoSettings(signal, {1, 144, 0}) || !read.Load(path)) return 14;
  const auto combined = nlohmann::json::parse(std::ifstream(path));
  const auto toolbar = read.GetToolbarPreferences(signal);
  if (!toolbar.lock_remote || toolbar.audio || !toolbar.privacy_screen || toolbar.fullscreen ||
      !toolbar.microphone || toolbar.cursor_mode != StreamCursorMode::Local ||
      combined.at("toolbar").at(signal).at("future") != 31 ||
      combined.at("session_preferences") != mixed.at("session_preferences") ||
      combined.at("toolbar").at(lan).at("audio") != false ||
      read.RememberSessionPreference(signal, "display_key", std::string(513, 'x'))) return 15;
  std::ofstream(path, std::ios::trunc) << std::string(8 * 1024 * 1024 + 1, ' ');
  if (read.Load(path) || read.RememberSessionPreference(signal, "stats", true) ||
      std::filesystem::file_size(path) != 8 * 1024 * 1024 + 1) return 16;
  std::ofstream(path, std::ios::trunc) << combined;

  // A-M01：.fixed.json 按 display_key 原地更新，保留 A 的扩展字段/嵌套字段和完整的 B 记录。
  nlohmann::json screens{{"version", 1}, {"devices", nlohmann::json::object()}, {"fixed_ext", "ok"}};
  auto &entries = screens["devices"][signal];
  entries = nlohmann::json::parse(R"([
    {"display_key":"A","width":1024,"height":768,"extra":1,"pixel_size":{"width":1024,"height":768,"future":4}},
    {"display_key":"B","width":1920,"height":1080,"extra":2,"pixel_size":{"width":1920,"height":1080,"future":3}}
  ])");
  std::ofstream(fixed_path, std::ios::trunc) << screens;
  if (!read.Load(path) || !read.RememberResolution(signal, {"A", {1280, 720}, DisplayResolution{2560, 1440}})) return 19;
  auto fixed_doc = nlohmann::json::parse(std::ifstream(fixed_path));
  auto stored = fixed_doc.at("devices").at(signal);
  if (fixed_doc.at("fixed_ext") != "ok" ||
      stored.at(0).at("extra") != 1 || stored.at(0).at("pixel_size").at("future") != 4 ||
      stored.at(0).at("pixel_size").at("width") != 2560 || stored.at(1) != entries.at(1)) return 20;
  if (!read.RememberResolution(signal, {"A", {1280, 720}, {}}) || !read.Load(path)) return 21;
  stored = nlohmann::json::parse(std::ifstream(fixed_path)).at("devices").at(signal);
  const auto parsed = read.GetResolutions(signal);
  if (parsed.size() != 2 || parsed[0].pixel_size || parsed[0].resolution.width != 1280 ||
      stored.at(0).at("pixel_size") != nlohmann::json{{"future", 4}} || stored.at(1) != entries.at(1)) return 22;

  // 切换 A 为跟随控端窗口时，应仅移出 A 并保持 B 的扩展字段完整。
  if (!read.RememberResolution(signal, {"A", {1280, 720}, {}}, /*follow_controller=*/true) ||
      !read.FollowsController(signal, "A") || read.FollowsController(signal, "B")) return 29;
  stored = nlohmann::json::parse(std::ifstream(fixed_path)).at("devices").at(signal);
  if (stored.size() != 1 || stored.at(0) != entries.at(1)) return 30;

  // 超过 32 屏上限时拒写，不丢弃旧屏。
  nlohmann::json full_doc{{"version", 1}, {"devices", nlohmann::json::object()}};
  full_doc["devices"][lan] = nlohmann::json::array();
  for (int i = 0; i < 32; ++i)
    full_doc["devices"][lan].push_back({{"display_key", "D" + std::to_string(i)}, {"width", 1920}, {"height", 1080}});
  std::ofstream(fixed_path, std::ios::trunc) << full_doc;
  if (!read.Load(path) || read.GetResolutions(lan).size() != 32 ||
      read.RememberResolution(lan, {"D32", {1280, 720}, {}}) ||
      read.GetResolutions(lan).size() != 32) return 31;

  // 一个损坏的宽度不能让同组 B 被删除，拒写前后的磁盘和已提交内存应相同。
  entries[0]["width"] = "invalid";
  const auto original_bytes = screens.dump();
  std::ofstream(fixed_path, std::ios::binary) << original_bytes;
  if (!read.Load(path) || !read.GetResolutions(signal).empty() ||
      read.RememberResolution(signal, {"A", {1280, 720}, {}}) || !read.GetResolutions(signal).empty()) return 23;
  {
    std::ifstream input(fixed_path, std::ios::binary);
    if (std::string(std::istreambuf_iterator<char>(input), {}) != original_bytes) return 24;
  }

  // 损坏的 .fixed.json 不能丢失主文件，也不能被 RememberResolution 覆盖。
  std::ofstream(fixed_path, std::ios::binary) << "{broken";
  if (read.Load(path) || !read.GetVideoSettings(signal) ||
      read.RememberResolution(signal, {"A", {1280, 720}, {}})) return 32;
  {
    std::ifstream input(fixed_path, std::ios::binary);
    if (std::string(std::istreambuf_iterator<char>(input), {}) != "{broken") return 33;
  }
  std::filesystem::remove(fixed_path);

  // v1.7.14-1 恢复三档视频策略（0/1/2），必须完整保留不强制改写为 2。
  auto policies = combined;
  auto &video = policies["video_settings"];
  for (int p = 0; p < 3; ++p) video[std::to_string(p)] = {p, 120, p};
  video["unknown"] = {2, 144, 3};
  video["broken"] = {1, 60};
  std::ofstream(path, std::ios::trunc) << policies;
  if (!read.Load(path) || read.GetVideoSettings("unknown") || read.GetVideoSettings("broken") ||
      nlohmann::json::parse(std::ifstream(path)) != policies) return 25;
  for (int p = 0; p < 3; ++p) {
    const auto settings = read.GetVideoSettings(std::to_string(p));
    if (!settings || settings->quality != p || settings->frame_rate != 120 ||
        settings->preference != p) return 26;
  }
  if (!read.RememberVideoSettings("new", {2, 144, 0})) return 27;
  video["new"] = {2, 144, 0};
  if (nlohmann::json::parse(std::ifstream(path)) != policies) return 28;
  std::ofstream(path, std::ios::trunc) << combined;
  if (!read.Load(path)) return 17;
  std::filesystem::remove(path);
  std::filesystem::create_directory(path);
  if (read.RememberToolbarSetting(signal, &ToolbarPreferences::audio, true) ||
      read.GetToolbarPreferences(signal).audio) return 18;
  std::filesystem::remove(path);
  std::filesystem::remove(base);
  std::cout << "Remote stream preferences passed\n";
}
