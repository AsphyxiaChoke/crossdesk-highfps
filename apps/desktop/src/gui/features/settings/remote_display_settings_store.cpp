#include "remote_display_settings_store.h"

#include <algorithm>
#include <fstream>
#include <optional>
#include <stdexcept>
#include <string_view>

#include <display_resolution_preferences.h>

#include "common/private_file.h"

namespace crossdesk {
namespace {
using Json = nlohmann::json;
constexpr std::uintmax_t kMaxStoreBytes = 8 * 1024 * 1024;
constexpr size_t kMaxDisplayKeyBytes = 1024;

// Keep explicit follow choices alongside fixed modes, separate from the
// legacy settings and .follow.json files that older clients may rewrite.
std::filesystem::path FixedResolutionPath(std::filesystem::path path) {
  return path.replace_extension(".fixed.json");
}

bool ValidSessionPreference(std::string_view name, const Json &value) {
  if (name == "display_key")
    return value.is_string() && !value.get_ref<const std::string &>().empty() &&
           value.get_ref<const std::string &>().size() <= 512;
  return (name == "control_mouse" || name == "stats" || name == "game_mouse" ||
          name == "auto_fit") && value.is_boolean();
}

constexpr std::pair<const char *, bool ToolbarPreferences::*> kToolbarFields[] = {
    {"privacy_screen", &ToolbarPreferences::privacy_screen},
    {"audio", &ToolbarPreferences::audio},
    {"microphone", &ToolbarPreferences::microphone},
    {"fullscreen", &ToolbarPreferences::fullscreen},
    {"lock_remote", &ToolbarPreferences::lock_remote}};

// 迁移标记只针对 INI。旧 JSON 的有效字段逐项补缺，等下次正常保存时一起落盘。
void MergeLegacyToolbar(Json &document) {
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

Json StripExtensionOnlyPixelSize(const Json &values) {
  auto known = values;
  if (!known.is_array()) return known;
  for (auto &entry : known) {
    if (!entry.is_object()) continue;
    const auto pixels = entry.find("pixel_size");
    if (pixels != entry.end() && pixels->is_object() && !pixels->empty() &&
        !pixels->contains("width") && !pixels->contains("height"))
      entry.erase(pixels);
  }
  return known;
}

std::vector<std::string> ReadFollowKeys(const Json &values) {
  std::vector<std::string> keys;
  if (!values.is_array() || values.size() > kMaxResolutionDisplays) return keys;
  for (const auto &value : values) {
    if (!value.is_string()) continue;
    const auto &key = value.get_ref<const std::string &>();
    if (key.empty() || key.size() > kMaxDisplayKeyBytes || key.find('\0') != std::string::npos ||
        std::find(keys.begin(), keys.end(), key) != keys.end()) continue;
    keys.push_back(key);
  }
  return keys;
}

// A temporary viewport borrows the physical monitor's wire identity. Never
// replay its zoom on the physical desktop. PipeWire node IDs are session-only.
std::string ScaleKey(std::string key, bool virtual_follow) {
  constexpr std::string_view mutter = "mutter|";
  if (key.starts_with(mutter)) {
    const auto stream = key.find('|', mutter.size());
    if (stream != std::string::npos) key.resize(stream);
  }
  return (virtual_follow ? "viewport/" : "display/") + key;
}

bool MatchesScale(std::string_view saved, std::string_view current) {
  const auto prefix = current.substr(0, current.find('/') + 1);
  return saved.starts_with(prefix) &&
         MatchesDisplayPreference(saved.substr(prefix.size()), current.substr(prefix.size()));
}

constexpr size_t kMaxScales = 2 * kMaxResolutionDisplays;
constexpr size_t kMaxScaleKeyBytes = kMaxDisplayKeyBytes + std::string_view("viewport/").size();

std::map<std::string, int> ReadScales(const Json &values) {
  std::map<std::string, int> scales;
  if (!values.is_object()) return scales;
  for (const auto &[key, value] : values.items()) {
    if (key.empty() || key.size() > kMaxScaleKeyBytes || key.find('\0') != std::string::npos ||
        !value.is_number_integer() || value < 100 || value > 500) continue;
    scales.emplace(key, value.get<int>());
    if (scales.size() == kMaxScales) break;
  }
  return scales;
}

Json ReadStore(const std::filesystem::path &path) {
  if (!std::filesystem::exists(path))
    return Json{{"version", 1}, {"devices", Json::object()}};
  if (std::filesystem::file_size(path) > kMaxStoreBytes)
    throw std::runtime_error("Display settings too large");
  std::ifstream input(path, std::ios::binary);
  auto json = Json::parse(input);
  if (json.at("version") != 1 || !json.at("devices").is_object())
    throw std::runtime_error("Invalid display settings");
  return json;
}

void WriteStore(const std::filesystem::path &path, const Json &json) {
  const auto text = json.dump(2);
  if (text.size() > kMaxStoreBytes)
    throw std::runtime_error("Display settings too large");
  private_file::EnsureDirectory(path.parent_path());
  private_file::Write(path, text);
}

bool ReplaceDevice(Json &devices, const std::string &device, Json values) {
  if (values.empty()) return devices.erase(device) != 0;
  if (devices.contains(device) && devices.at(device) == values) return false;
  devices[device] = std::move(values);
  return true;
}
} // namespace

bool RemoteDisplaySettingsStore::Load(const std::filesystem::path &path) {
  std::lock_guard lock(mutex_);
  path_ = path;
  fixed_resolutions_.clear();
  invalid_fixed_devices_.clear();
  followed_displays_.clear();
  scales_.clear();
  video_.clear();
  document_ = Json::object();
  fixed_document_ = Json::object();
  writable_ = false;
  fixed_writable_ = false;
  bool loaded = true;
  try {
    auto fixed = ReadStore(FixedResolutionPath(path_));
    for (const auto &[device, values] : fixed.at("devices").items()) {
      if (device.empty()) continue;
      std::vector<DisplayResolutionPreference> modes;
      // 清除可选物理尺寸时，原文件可能仍保留其他版本写入的扩展属性。
      const auto known = StripExtensionOnlyPixelSize(values);
      if (ReadDisplayResolutionPreferences(known, modes)) {
        if (!modes.empty()) fixed_resolutions_.emplace(device, std::move(modes));
      } else {
        // 原数组存在而未完整通过校验，拒写该设备以保护未知/同组记录（A-M01）。
        invalid_fixed_devices_.insert(device);
      }
    }
    const auto follow = fixed.find("follow_controller");
    if (follow != fixed.end() && follow->is_object()) {
      for (const auto &[device, values] : follow->items()) {
        auto keys = ReadFollowKeys(values);
        if (!device.empty() && !keys.empty()) followed_displays_.emplace(device, std::move(keys));
      }
    }
    const auto scales = fixed.find("scales");
    if (scales != fixed.end() && scales->is_object()) {
      for (const auto &[device, values] : scales->items()) {
        auto steps = ReadScales(values);
        if (!device.empty() && !steps.empty()) scales_.emplace(device, std::move(steps));
      }
    }
    fixed_document_ = std::move(fixed);
    fixed_writable_ = true;
  } catch (const std::exception &) {
    // A damaged resolution file must not discard video or toolbar settings.
    loaded = false;
  }
  try {
    auto shared = ReadStore(path_);
    for (const auto *key : {"toolbar", "session_preferences", "video_settings"}) {
      if (!shared.contains(key)) continue;
      if (!shared[key].is_object()) return false;
      if (std::string_view(key) != "video_settings")
        for (const auto &entry : shared[key])
          if (!entry.is_object()) return false;
    }
    const auto video = shared.find("video_settings");
    if (video != shared.end() && video->is_object()) {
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
    document_ = std::move(shared);
    MergeLegacyToolbar(document_);
    writable_ = true;
    return loaded;
  } catch (const std::exception &) {
    return false;
  }
}

std::vector<DisplayResolutionPreference>
RemoteDisplaySettingsStore::GetResolutions(const std::string &device) const {
  std::lock_guard lock(mutex_);
  const auto found = fixed_resolutions_.find(device);
  if (found == fixed_resolutions_.end()) return {};
  return found->second;
}

bool RemoteDisplaySettingsStore::FollowsController(
    const std::string &device, const std::string &display_key) const {
  std::lock_guard lock(mutex_);
  const auto follow = followed_displays_.find(device);
  if (follow == followed_displays_.end() ||
      std::none_of(follow->second.begin(), follow->second.end(),
                   [&](const auto &key) { return MatchesDisplayPreference(key, display_key); }))
    return false;
  // A fixed mode saved by an older client overrides a stale follow choice.
  const auto found = fixed_resolutions_.find(device);
  return found == fixed_resolutions_.end() ||
         std::none_of(found->second.begin(), found->second.end(),
                      [&](const auto &mode) { return MatchesDisplayPreference(mode.display_key, display_key); });
}

bool RemoteDisplaySettingsStore::RememberResolution(
    const std::string &device, const DisplayResolutionPreference &preference,
    bool follow_controller) {
  if (device.empty() || !ValidDisplayResolutionPreference(preference))
    return false;
  std::lock_guard lock(mutex_);
  if (!fixed_writable_ || path_.empty() || invalid_fixed_devices_.count(device))
    return false;
  auto store = fixed_document_;
  auto &devices = store["devices"];
  if (!devices.is_object()) devices = Json::object();
  std::vector<DisplayResolutionPreference> fixed;
  if (const auto it = fixed_resolutions_.find(device); it != fixed_resolutions_.end())
    fixed = it->second;
  Json entries = Json::array();
  if (const auto it = devices.find(device); it != devices.end()) {
    if (!it->is_array() || it->size() != fixed.size()) return false;
    entries = *it;
  }
  auto &follow = store["follow_controller"];
  if (!follow.is_object()) follow = Json::object();
  std::vector<std::string> following;
  if (const auto it = followed_displays_.find(device); it != followed_displays_.end())
    following = it->second;

  const auto matches = [&](const auto &key) {
    return MatchesDisplayPreference(key, preference.display_key);
  };
  bool changed = false;
  if (std::erase_if(following, matches) != 0) changed = true;

  if (follow_controller) {
    for (size_t i = fixed.size(); i-- > 0;) {
      if (matches(fixed[i].display_key)) {
        fixed.erase(fixed.begin() + static_cast<std::ptrdiff_t>(i));
        entries.erase(entries.begin() + static_cast<std::ptrdiff_t>(i));
        changed = true;
      }
    }
    if (following.size() >= kMaxResolutionDisplays) following.erase(following.begin());
    following.push_back(preference.display_key);
  } else {
    const auto found = std::find_if(fixed.begin(), fixed.end(),
        [&](const auto &mode) { return matches(mode.display_key); });
    if (found != fixed.end()) {
      const auto index = static_cast<size_t>(found - fixed.begin());
      // 完整解析保留数组顺序。只改匹配屏幕的尺寸，保留同屏、嵌套和其他屏的未知字段（A-M01）。
      if (!(found->resolution == preference.resolution &&
            found->pixel_size == preference.pixel_size &&
            found->display_key == preference.display_key)) {
        auto &entry = entries.at(index);
        entry["display_key"] = preference.display_key;
        entry["width"] = preference.resolution.width;
        entry["height"] = preference.resolution.height;
        if (preference.pixel_size) {
          if (!entry.contains("pixel_size") || !entry["pixel_size"].is_object())
            entry["pixel_size"] = Json::object();
          entry["pixel_size"]["width"] = preference.pixel_size->width;
          entry["pixel_size"]["height"] = preference.pixel_size->height;
        } else if (entry.contains("pixel_size") && entry["pixel_size"].is_object()) {
          auto &pixels = entry["pixel_size"];
          pixels.erase("width");
          pixels.erase("height");
          if (pixels.empty()) entry.erase("pixel_size");
        } else {
          entry.erase("pixel_size");
        }
        *found = preference;
        changed = true;
      }
      // 如有按前缀匹配到的同屏冗余项，仅删除后续重复项，不重建其余屏幕。
      for (size_t i = fixed.size(); i-- > index + 1;) {
        if (matches(fixed[i].display_key)) {
          fixed.erase(fixed.begin() + static_cast<std::ptrdiff_t>(i));
          entries.erase(entries.begin() + static_cast<std::ptrdiff_t>(i));
          changed = true;
        }
      }
    } else {
      if (fixed.size() >= kMaxResolutionDisplays) return false;
      entries.push_back(DisplayResolutionPreferenceJson(preference));
      fixed.push_back(preference);
      changed = true;
    }
  }

  if (ReplaceDevice(devices, device, std::move(entries))) changed = true;
  if (ReplaceDevice(follow, device, following)) changed = true;
  // macOS implements DPI and resolution with the same display mode. A
  // later explicit fixed mode already captures its exact Retina backing.
  std::optional<std::map<std::string, int>> remaining_scales;
  if (!follow_controller && preference.pixel_size) {
    const auto superseded = ScaleKey(preference.display_key, false);
    auto scales = store.find("scales");
    if (scales != store.end() && scales->contains(device) && scales->at(device).is_object()) {
      auto &values = scales->at(device);
      remaining_scales = ReadScales(values);
      if (std::erase_if(*remaining_scales, [&](const auto &item) { return MatchesScale(item.first, superseded); })) {
        values = *remaining_scales;
        changed = true;
      }
    }
  }
  if (changed && !SaveFixedLocked(std::move(store))) return false;
  if (remaining_scales) scales_[device] = std::move(*remaining_scales);
  if (fixed.empty()) fixed_resolutions_.erase(device);
  else fixed_resolutions_[device] = std::move(fixed);
  if (following.empty()) followed_displays_.erase(device);
  else followed_displays_[device] = std::move(following);
  return true;
}

int RemoteDisplaySettingsStore::GetScale(
    const std::string &device, const DisplayResolutionInfo &display) const {
  std::lock_guard lock(mutex_);
  const auto found = scales_.find(device);
  if (found == scales_.end()) return 0;
  const auto key = ScaleKey(display.PreferenceKey(), display.virtual_follow);
  const auto it = found->second.find(key);
  if (it != found->second.end()) return it->second;
  if (display.preference_key.empty()) return 0;
  const auto instance = found->second.find(ScaleKey(display.display_key, display.virtual_follow));
  if (instance != found->second.end()) return instance->second;
  // Legacy DPI entries have no timestamps. Avoid picking an arbitrary
  // monitor's scale if several previous IDs disagree.
  int legacy = 0;
  for (const auto &[saved, percent] : found->second) {
    if (!MatchesScale(saved, key)) continue;
    if (legacy && legacy != percent) return 0;
    legacy = percent;
  }
  return legacy;
}

bool RemoteDisplaySettingsStore::RememberScale(
    const std::string &device, const DisplayResolutionInfo &display) {
  const int percent = display.ScalePercent();
  if (device.empty() || !ValidDisplayResolutionPreference(display.CurrentPreference()) ||
      percent < 100 || percent > 500 || !display.SupportsScale(percent)) return false;
  std::lock_guard lock(mutex_);
  if (!fixed_writable_ || path_.empty()) return false;
  auto store = fixed_document_;
  auto &values = store["scales"][device];
  auto scales = ReadScales(values);
  const auto key = ScaleKey(display.PreferenceKey(), display.virtual_follow);
  std::erase_if(scales, [&](const auto &item) { return MatchesScale(item.first, key); });
  if (scales.size() >= kMaxScales) scales.erase(scales.begin());
  scales[key] = percent;
  if (values != scales) {
    values = scales;
    if (!SaveFixedLocked(std::move(store))) return false;
  }
  scales_[device] = std::move(scales);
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
  auto updated = document_;
  updated["video_settings"][device] = {settings.quality, settings.frame_rate, settings.preference};
  if (!SaveMainLocked(std::move(updated))) return false;
  video_[device] = {settings.quality, settings.frame_rate, settings.preference};
  return true;
}

ToolbarPreferences RemoteDisplaySettingsStore::GetToolbarPreferences(
    const std::string &device) const {
  std::lock_guard lock(mutex_);
  ToolbarPreferences prefs;
  if (!document_.contains("toolbar") || !document_["toolbar"].contains(device)) return prefs;
  const auto &entry = document_["toolbar"][device];
  if (!entry.is_object()) return prefs;
  for (const auto &[name, setting] : kToolbarFields)
    if (entry.contains(name) && entry[name].is_boolean()) prefs.*setting = entry[name].get<bool>();
  const auto mode = entry.find("cursor_mode");
  if (mode != entry.end() && mode->is_number_integer() &&
      *mode >= static_cast<int>(StreamCursorMode::Local) &&
      *mode <= static_cast<int>(StreamCursorMode::Hidden))
    prefs.cursor_mode = static_cast<StreamCursorMode>(mode->get<int>());
  return prefs;
}

bool RemoteDisplaySettingsStore::RememberToolbarSetting(
    const std::string &device, bool ToolbarPreferences::*setting, bool enabled) {
  if (device.empty() || !setting) return false;
  // Privacy confirmations can arrive while the UI changes audio or fullscreen.
  std::lock_guard lock(mutex_);
  for (const auto &[name, member] : kToolbarFields) {
    if (setting != member) continue;
    auto updated = document_;
    auto &entry = updated["toolbar"][device];
    if (!entry.is_object()) entry = Json::object();
    auto &value = entry[name];
    if (value == enabled) return true;
    value = enabled;
    return SaveMainLocked(std::move(updated));
  }
  return false;
}

bool RemoteDisplaySettingsStore::RememberCursorMode(const std::string &device, StreamCursorMode mode) {
  if (device.empty() || mode < StreamCursorMode::Local || mode > StreamCursorMode::Hidden) return false;
  std::lock_guard lock(mutex_);
  auto updated = document_;
  auto &entry = updated["toolbar"][device];
  if (!entry.is_object()) entry = Json::object();
  const int encoded = static_cast<int>(mode);
  if (entry.contains("cursor_mode") && entry["cursor_mode"] == encoded) return true;
  entry["cursor_mode"] = encoded;
  return SaveMainLocked(std::move(updated));
}

Json RemoteDisplaySettingsStore::GetSessionPreferences(const std::string &device) const {
  std::lock_guard lock(mutex_);
  auto result = Json::object();
  if (!document_.contains("session_preferences")) return result;
  const auto &entries = document_["session_preferences"];
  const auto entry = entries.find(device);
  if (entry == entries.end() || !entry->is_object()) return result;
  for (const auto &[name, value] : entry->items())
    if (ValidSessionPreference(name, value)) result[name] = value;
  return result;
}

bool RemoteDisplaySettingsStore::RememberSessionPreference(const std::string &device,
    const char *field, const Json &value) {
  if (device.empty() || !ValidSessionPreference(field, value)) return false;
  std::lock_guard lock(mutex_);
  auto updated = document_;
  auto &entry = updated["session_preferences"][device];
  if (!entry.is_object()) entry = Json::object();
  if (entry.contains(field) && entry[field] == value) return true;
  entry[field] = value;
  return SaveMainLocked(std::move(updated));
}

bool RemoteDisplaySettingsStore::MigrateLegacy(const Json &legacy) {
  if (!legacy.is_object() || legacy.empty()) return true;
  std::lock_guard lock(mutex_);
  if (document_.contains("legacy_stream_preferences_imported") &&
      document_["legacy_stream_preferences_imported"] == true) return true;
  auto updated = document_;
  for (const auto &[device, values] : legacy.items()) {
    if (device.empty() || !values.is_object()) continue;
    // 旧 ID 键记录的是自建输入框，无法判断当时是否实际连接了该端点。
    // LAN 键直接采用被控设备 ID，可以按原键迁移。
    const auto key = Json::parse(device, nullptr, false);
    if (!key.is_array() || key.size() != 2 || key[0] != "lan" ||
        !key[1].is_string() || key[1] == "") continue;
    auto &entry = updated["session_preferences"][device];
    if (!entry.is_object()) entry = Json::object();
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
  return SaveMainLocked(std::move(updated));
}

bool RemoteDisplaySettingsStore::SaveMainLocked(Json json) {
  if (!writable_ || path_.empty()) return false;
  try {
    json["version"] = 1;
    if (!json.contains("devices")) json["devices"] = Json::object();
    WriteStore(path_, json);
    document_ = std::move(json);
    return true;
  } catch (const std::exception &) {
    return false;
  }
}

bool RemoteDisplaySettingsStore::SaveFixedLocked(Json json) {
  if (!fixed_writable_ || path_.empty()) return false;
  try {
    json["version"] = 1;
    if (!json.contains("devices")) json["devices"] = Json::object();
    WriteStore(FixedResolutionPath(path_), json);
    fixed_document_ = std::move(json);
    return true;
  } catch (const std::exception &) {
    return false;
  }
}

} // namespace crossdesk
