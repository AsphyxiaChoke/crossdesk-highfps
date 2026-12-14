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
  const auto signal = SignalDevicePreferenceKey("host", 9099, "123456789");
  const auto other_signal = SignalDevicePreferenceKey("other", 9099, "123456789");
  const auto other_port = SignalDevicePreferenceKey("host", 9100, "123456789");
  const auto lan = LanDevicePreferenceKey("123456789");
  const auto force = LanDevicePreferenceKey("force");
  const auto off = LanDevicePreferenceKey("off");
  const auto current = LanDevicePreferenceKey("existing");
  RemoteDisplaySettingsStore store;
  if (!store.Load(path) || !store.RememberVideoSettings(signal, {1, 120, 2}) ||
      !store.RememberSessionPreference(signal, "audio", false) ||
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
  if (a.value("audio", true) || a.contains("stats") || a.contains("game_mouse") ||
      a.value("display_key", "") != "monitor-1" || a.value("auto_fit", true) ||
      b.value("control_mouse", true) ||
      b.contains("microphone") || !av || av->frame_rate != 120 || bv ||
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
  if (read.Load(path) || read.RememberSessionPreference(signal, "audio", true)) return 6;
  std::string original;
  if (!(std::ifstream(path) >> original) || original != "invalid") return 11;
  std::filesystem::remove(path);
  std::filesystem::remove(base);
  std::cout << "Remote stream preferences passed\n";
}
