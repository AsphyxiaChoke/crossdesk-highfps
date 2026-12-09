#include "gui/features/settings/remote_display_settings_store.h"

#include <chrono>
#include <fstream>
#include <iostream>

int main() {
  using namespace crossdesk;
  const auto base = std::filesystem::temp_directory_path() /
      ("crossdesk-stream-settings-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  const auto path = base / "remote_display_resolutions.json";
  const auto signal = R"(["signal","host",9099,"123456789"])";
  const auto lan = R"(["lan","device-one"])";
  RemoteDisplaySettingsStore store;
  if (!store.Load(path) || !store.RememberVideoSettings(signal, {1, 120, 2}) ||
      !store.RememberSessionPreference(signal, "audio", false)) return 1;
  const nlohmann::json old{{signal, {{"quality", 2}, {"frame_rate", 60},
      {"video_preference", 1}, {"audio", true}, {"stats", true}, {"game_mouse_mode", 2}}},
      {lan, {{"quality", 0}, {"frame_rate", 60}, {"video_preference", 0},
             {"control_mouse", false}, {"microphone", true}}}};
  if (!store.MigrateLegacy(old) || !store.RememberSessionPreference(signal, "display_key", "monitor-1") ||
      !store.RememberSessionPreference(signal, "auto_fit", false) ||
      store.RememberSessionPreference(signal, "microphone", true) ||
      store.RememberSessionPreference(signal, "fullscreen", "invalid")) return 2;
  RemoteDisplaySettingsStore read;
  if (!read.Load(path)) return 3;
  const auto a = read.GetSessionPreferences(signal), b = read.GetSessionPreferences(lan);
  const auto av = read.GetVideoSettings(signal), bv = read.GetVideoSettings(lan);
  if (a.value("audio", true) || !a.value("stats", false) || !a.value("game_mouse", false) ||
      a.value("display_key", "") != "monitor-1" || a.value("auto_fit", true) ||
      b.value("control_mouse", true) ||
      b.contains("microphone") || !av || av->frame_rate != 120 || !bv || bv->frame_rate != 60) return 4;
  if (!read.MigrateLegacy({{lan, {{"stats", true}}}}) || read.GetSessionPreferences(lan).contains("stats"))
    return 5;
  {
    std::ofstream output(path, std::ios::trunc);
    output << "invalid";
  }
  if (read.Load(path) || read.RememberSessionPreference(signal, "audio", true)) return 6;
  std::filesystem::remove(path);
  std::filesystem::remove(base);
  std::cout << "Remote stream preferences passed\n";
}
