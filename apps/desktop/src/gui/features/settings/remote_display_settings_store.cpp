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
  return (name == "audio" || name == "control_mouse" || name == "stats" ||
          name == "game_mouse" || name == "fullscreen" || name == "auto_fit") && value.is_boolean();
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
    for (const auto &[device, values] : json.at("devices").items()) {
      std::vector<DisplayResolutionPreference> preferences;
      if (!device.empty() && ReadDisplayResolutionPreferences(values, preferences))
        resolutions_.emplace(device, std::move(preferences));
    }
    const auto video = json.find("video_settings");
    if (video != json.end() && video->is_object()) {
      for (const auto &[device, value] : video->items()) {
        if (device.empty() || !value.is_array() || value.size() != 3 ||
            !std::all_of(value.begin(), value.end(), [](const auto &v) {
              return v.is_number_integer() && v >= 0 && v <= kVideoFrameRates.back();
            })) continue;
        const VideoSettings settings{value[0].get<int>(), value[1].get<int>(),
                                     value[2].get<int>()};
        if (ValidVideoSettings(settings)) video_.emplace(device, settings);
      }
    }
    document_ = json;
    if (!document_.contains("session_preferences") || !document_["session_preferences"].is_object())
      document_["session_preferences"] = nlohmann::json::object();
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
  auto updated = resolutions_;
  auto &preferences = updated[device];
  const auto found = std::find_if(preferences.begin(), preferences.end(),
      [&](const auto &saved) { return saved.display_key == preference.display_key; });
  if (found != preferences.end()) {
    if (found->resolution == preference.resolution &&
        found->pixel_size == preference.pixel_size) return true;
    *found = preference;
  } else {
    if (preferences.size() >= kMaxResolutionDisplays)
      preferences.erase(preferences.begin());
    preferences.push_back(preference);
  }
  if (!Save(updated, video_, document_)) return false;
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
      it->second.frame_rate == settings.frame_rate &&
      it->second.preference == settings.preference) return true;
  auto updated = video_;
  updated[device] = {settings.quality, settings.frame_rate, settings.preference};
  if (!Save(resolutions_, updated, document_)) return false;
  video_ = std::move(updated);
  return true;
}

bool RemoteDisplaySettingsStore::Save(const Resolutions &resolutions,
                                      const VideoPreferences &video,
                                      const nlohmann::json &document) const {
  if (!writable_ || path_.empty()) return false;
  try {
    auto json = document;
    json["version"] = 1;
    if (!json.contains("devices")) json["devices"] = nlohmann::json::object();
    if (!json.contains("video_settings") || !json["video_settings"].is_object())
      json["video_settings"] = nlohmann::json::object();
    for (const auto &[id, saved] : resolutions)
      json["devices"][id] = DisplayResolutionPreferencesJson(saved);
    for (const auto &[id, settings] : video)
      json["video_settings"][id] = {settings.quality, settings.frame_rate, settings.preference};
    const auto text = json.dump(2);
    if (text.size() > kMaxStoreBytes) return false;
    private_file::EnsureDirectory(path_.parent_path());
    private_file::Write(path_, text);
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
  if (!Save(resolutions_, video_, updated)) return false;
  document_ = std::move(updated);
  return true;
}

bool RemoteDisplaySettingsStore::MigrateLegacy(const nlohmann::json &legacy) {
  if (!legacy.is_object() || legacy.empty()) return true;
  std::lock_guard lock(mutex_);
  if (document_.contains("legacy_stream_preferences_imported") &&
      document_["legacy_stream_preferences_imported"] == true) return true;
  auto updated = document_;
  auto video = video_;
  for (const auto &[device, values] : legacy.items()) {
    if (device.empty() || !values.is_object()) continue;
    auto &entry = updated["session_preferences"][device];
    if (!entry.is_object()) entry = nlohmann::json::object();
    for (const auto &[name, value] : values.items())
      if (!entry.contains(name) && ValidSessionPreference(name, value)) entry[name] = value;
    const auto game = values.find("game_mouse_mode");
    if (!entry.contains("game_mouse") && game != values.end() && game->is_number_integer() &&
        (*game == 0 || *game == 1 || *game == 2)) entry["game_mouse"] = *game != 0;
    if (!video.count(device)) {
      const auto quality = values.find("quality"), rate = values.find("frame_rate"),
                 preference = values.find("video_preference");
      const auto valid = [&](auto it, int max) {
        return it != values.end() && it->is_number_integer() && *it >= 0 && *it <= max;
      };
      if (valid(quality, 2) && valid(rate, kVideoFrameRates.back()) && valid(preference, 2)) {
        const VideoSettings settings{quality->get<int>(), rate->get<int>(), preference->get<int>()};
        if (ValidVideoSettings(settings)) video.emplace(device, settings);
      }
    }
  }
  updated["legacy_stream_preferences_imported"] = true;
  if (!Save(resolutions_, video, updated)) return false;
  document_ = std::move(updated);
  video_ = std::move(video);
  return true;
}

} // namespace crossdesk
