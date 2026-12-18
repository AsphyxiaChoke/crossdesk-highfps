#include "remote_display_settings_store.h"

#include <algorithm>
#include <fstream>

#include <display_resolution_preferences.h>

#include "common/private_file.h"

namespace crossdesk {
namespace {
constexpr std::uintmax_t kMaxStoreBytes = 8 * 1024 * 1024;
bool ValidSessionPreference(std::string_view name, const nlohmann::json &value) {
  if (name == "display_key")
    return value.is_string() && !value.get_ref<const std::string&>().empty() &&
           value.get_ref<const std::string&>().size() <= 512;
  return (name == "control_mouse" || name == "stats" || name == "game_mouse" ||
          name == "auto_fit") && value.is_boolean();
}

constexpr std::pair<const char *, bool ToolbarPreferences::*> kToolbarFields[] = {
    {"privacy_screen", &ToolbarPreferences::privacy_screen}, {"audio", &ToolbarPreferences::audio},
    {"fullscreen", &ToolbarPreferences::fullscreen}, {"lock_remote", &ToolbarPreferences::lock_remote}};

// 迁移标记只针对 INI。旧 JSON 的有效字段逐项补缺，等下次正常保存时一起落盘。
void MergeLegacyToolbar(nlohmann::json &document) {
  if (!document.contains("session_preferences")) return;
  for (const auto &[device, entry] : document["session_preferences"].items()) {
    if (device.empty() || !entry.is_object()) continue;
    for (const auto &field : kToolbarFields) {
      const auto value = entry.find(field.first);
      if (value == entry.end() || !value->is_boolean()) continue;
      auto &toolbar = document["toolbar"][device];
      if (!toolbar.contains(field.first) || !toolbar[field.first].is_boolean())
        toolbar[field.first] = *value;
    }
  }
}
}

bool RemoteDisplaySettingsStore::Load(const std::filesystem::path &path) {
  std::lock_guard lock(mutex_);
  path_ = path;
  resolutions_.clear();
  video_.clear();
  document_ = nlohmann::json::object();
  writable_ = false;
  try {
    if (!std::filesystem::exists(path_)) return writable_ = true;
    if (std::filesystem::file_size(path_) > kMaxStoreBytes) return false;
    std::ifstream input(path_, std::ios::binary);
    const auto json = nlohmann::json::parse(input);
    if (json.at("version") != 1 || !json.at("devices").is_object())
      return false;
    for (const auto *key : {"toolbar", "session_preferences", "video_settings"}) {
      if (!json.contains(key)) continue;
      if (!json[key].is_object()) return false;
      if (std::string_view(key) != "video_settings")
        for (const auto &entry : json[key]) if (!entry.is_object()) return false;
    }
    for (const auto &[device, values] : json.at("devices").items()) {
      std::vector<DisplayResolutionPreference> preferences;
      // 清除可选物理尺寸时，原文件可能仍保留其他版本写入的扩展属性。
      auto known = values;
      for (auto &entry : known) {
        const auto pixels = entry.find("pixel_size");
        if (pixels != entry.end() && pixels->is_object() && !pixels->empty() &&
            !pixels->contains("width") && !pixels->contains("height")) entry.erase(pixels);
      }
      if (!device.empty() && ReadDisplayResolutionPreferences(known, preferences))
        resolutions_.emplace(device, std::move(preferences));
    }
    const auto video = json.find("video_settings");
    if (video != json.end() && video->is_object()) {
      for (const auto &[device, value] : video->items()) {
        if (device.empty() || !value.is_array() || value.size() != 3 ||
            !std::all_of(value.begin(), value.end(), [](const auto &v) {
              return v.is_number_integer() && v >= 0 && v <= kVideoFrameRates.back();
            })) continue;
        // Keep the v1 array for older clients, but never restore a retired policy.
        if (value[2] > 2) continue;
        const VideoSettings settings{value[0].get<int>(), value[1].get<int>(),
                                     kAutomaticVideoPreference};
        if (ValidVideoSettings(settings)) video_.emplace(device, settings);
      }
    }
    document_ = json;
    // 仅迁移通过校验的记录，下一次正常保存时再持久化。
    for (const auto &[device, settings] : video_)
      document_["video_settings"][device][2] = kAutomaticVideoPreference;
    MergeLegacyToolbar(document_);
    return writable_ = true;
  } catch (const std::exception &) {
    return false;
  }
}

std::vector<DisplayResolutionPreference>
RemoteDisplaySettingsStore::GetResolutions(const std::string &device) const {
  std::lock_guard lock(mutex_);
  const auto found = resolutions_.find(device);
  if (found == resolutions_.end()) return {};
  return found->second;
}

bool RemoteDisplaySettingsStore::RememberResolution(
    const std::string &device, const DisplayResolutionPreference &preference) {
  if (device.empty() || !ValidDisplayResolutionPreference(preference))
    return false;
  std::lock_guard lock(mutex_);
  // 原数组存在而内存中没有对应的完整解析结果，不能按新设备覆盖。
  if (document_.contains("devices") && document_["devices"].contains(device) &&
      !resolutions_.count(device)) return false;
  auto document = document_;
  auto &entries = document["devices"][device];
  auto updated = resolutions_;
  auto &preferences = updated[device];
  const auto found = std::find_if(preferences.begin(), preferences.end(),
      [&](const auto &saved) { return saved.display_key == preference.display_key; });
  if (found != preferences.end()) {
    if (found->resolution == preference.resolution &&
        found->pixel_size == preference.pixel_size) return true;
    // 完整解析保留数组顺序。只改匹配屏幕的尺寸，保留同屏、嵌套和其他屏的未知字段。
    auto &entry = entries.at(found - preferences.begin());
    entry["width"] = preference.resolution.width;
    entry["height"] = preference.resolution.height;
    if (preference.pixel_size) {
      entry["pixel_size"]["width"] = preference.pixel_size->width;
      entry["pixel_size"]["height"] = preference.pixel_size->height;
    } else if (entry.contains("pixel_size")) {
      auto &pixels = entry["pixel_size"];
      pixels.erase("width");
      pixels.erase("height");
      if (pixels.empty()) entry.erase("pixel_size");
    }
    *found = preference;
  } else {
    if (preferences.size() >= kMaxResolutionDisplays) return false;
    entries.push_back(DisplayResolutionPreferenceJson(preference));
    preferences.push_back(preference);
  }
  if (!Save(std::move(document))) return false;
  resolutions_ = std::move(updated);
  return true;
}

std::optional<VideoSettings> RemoteDisplaySettingsStore::GetVideoSettings(
    const std::string &device) const {
  std::lock_guard lock(mutex_);
  const auto it = video_.find(device);
  if (it == video_.end()) return {};
  return it->second;
}

bool RemoteDisplaySettingsStore::RememberVideoSettings(
    const std::string &device, const VideoSettings &settings) {
  if (device.empty() || !ValidVideoSettings(settings)) return false;
  std::lock_guard lock(mutex_);
  const auto it = video_.find(device);
  if (it != video_.end() && it->second.quality == settings.quality &&
      it->second.frame_rate == settings.frame_rate) return true;
  auto updated = video_;
  updated[device] = {settings.quality, settings.frame_rate, kAutomaticVideoPreference};
  auto document = document_;
  document["video_settings"][device] = {settings.quality, settings.frame_rate, kAutomaticVideoPreference};
  if (!Save(std::move(document))) return false;
  video_ = std::move(updated);
  return true;
}

ToolbarPreferences RemoteDisplaySettingsStore::GetToolbarPreferences(
    const std::string &device) const {
  std::lock_guard lock(mutex_);
  ToolbarPreferences prefs;
  if (!document_.contains("toolbar") || !document_["toolbar"].contains(device)) return prefs;
  const auto &entry = document_["toolbar"][device];
  for (const auto &[name, setting] : kToolbarFields)
    if (entry.contains(name) && entry[name].is_boolean()) prefs.*setting = entry[name].get<bool>();
  return prefs;
}

bool RemoteDisplaySettingsStore::RememberToolbarSetting(
    const std::string &device, bool ToolbarPreferences::*setting, bool enabled) {
  if (device.empty() || !setting) return false;
  std::lock_guard lock(mutex_);
  for (const auto &[name, member] : kToolbarFields) {
    if (setting != member) continue;
    auto updated = document_;
    auto &value = updated["toolbar"][device][name];
    if (value == enabled) return true;
    value = enabled;
    return Save(std::move(updated));
  }
  return false;
}

bool RemoteDisplaySettingsStore::Save(nlohmann::json json) {
  if (!writable_ || path_.empty()) return false;
  try {
    json["version"] = 1;
    if (!json.contains("devices")) json["devices"] = nlohmann::json::object();
    const auto text = json.dump(2);
    if (text.size() > kMaxStoreBytes) return false;
    private_file::EnsureDirectory(path_.parent_path());
    private_file::Write(path_, text);
    document_ = std::move(json);
    return true;
  } catch (const std::exception &) {
    return false;
  }
}

nlohmann::json RemoteDisplaySettingsStore::GetSessionPreferences(const std::string &device) const {
  std::lock_guard lock(mutex_);
  auto result = nlohmann::json::object();
  if (!document_.contains("session_preferences")) return result;
  const auto &entries = document_["session_preferences"];
  const auto entry = entries.find(device);
  if (entry == entries.end() || !entry->is_object()) return result;
  for (const auto &[name, value] : entry->items())
    if (ValidSessionPreference(name, value)) result[name] = value;
  return result;
}

bool RemoteDisplaySettingsStore::RememberSessionPreference(const std::string &device,
    const char *field, const nlohmann::json &value) {
  if (device.empty() || !ValidSessionPreference(field, value)) return false;
  std::lock_guard lock(mutex_);
  auto updated = document_;
  auto &entry = updated["session_preferences"][device];
  if (!entry.is_object()) entry = nlohmann::json::object();
  if (entry.contains(field) && entry[field] == value) return true;
  entry[field] = value;
  return Save(std::move(updated));
}

bool RemoteDisplaySettingsStore::MigrateLegacy(const nlohmann::json &legacy) {
  if (!legacy.is_object() || legacy.empty()) return true;
  std::lock_guard lock(mutex_);
  if (document_.contains("legacy_stream_preferences_imported") &&
      document_["legacy_stream_preferences_imported"] == true) return true;
  auto updated = document_;
  for (const auto &[device, values] : legacy.items()) {
    if (device.empty() || !values.is_object()) continue;
    // 旧 ID 键记录的是自建输入框，无法判断当时是否实际连接了该端点。
    // LAN 键直接采用被控设备 ID，可以按原键迁移。
    const auto key = nlohmann::json::parse(device, nullptr, false);
    if (!key.is_array() || key.size() != 2 || key[0] != "lan" ||
        !key[1].is_string() || key[1] == "") continue;
    auto &entry = updated["session_preferences"][device];
    if (!entry.is_object()) entry = nlohmann::json::object();
    for (const auto &[name, value] : values.items())
      if (!entry.contains(name) && (ValidSessionPreference(name, value) ||
          ((name == "audio" || name == "fullscreen") && value.is_boolean()))) entry[name] = value;
    const auto game = values.find("game_mouse_mode");
    if (!entry.contains("game_mouse") && game != values.end() && game->is_number_integer() &&
        (*game == 0 || *game == 1 || *game == 2)) entry["game_mouse"] = *game == 1;
    // 视频三元组只有当前会话匹配的成功 ACK 才能写入。
  }
  MergeLegacyToolbar(updated);
  updated["legacy_stream_preferences_imported"] = true;
  return Save(std::move(updated));
}

} // namespace crossdesk
