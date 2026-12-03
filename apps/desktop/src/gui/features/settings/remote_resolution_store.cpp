#include "remote_resolution_store.h"

#include <algorithm>
#include <fstream>
#include <iterator>

#include <display_resolution_preferences.h>

#include "common/private_file.h"

namespace crossdesk {
namespace {
constexpr std::uintmax_t kMaxStoreBytes = 8 * 1024 * 1024;
using Json = nlohmann::json;

const Json* DisplayEntries(const Json& device) {
  if (device.is_array()) return &device;
  const auto entries = device.find("displays");
  return entries != device.end() && entries->is_array() ? &*entries : nullptr;
}

std::optional<DisplayResolutionPreference> ReadLocalPreference(const Json& value) {
  try {
    DisplayResolutionPreference preference;
    preference.display_key = value.at("display_key").get<std::string>();
    if (!ReadResolution(value, preference.resolution)) return std::nullopt;
    const auto pixels = value.find("pixel_size");
    // 本地允许像素记录只剩扩展键，线上消息继续使用原来的严格校验。
    const bool only_extensions = pixels != value.end() && pixels->is_object() &&
        !pixels->contains("width") && !pixels->contains("height");
    if (!only_extensions && !ReadDisplayPixelSize(value, preference.pixel_size)) return std::nullopt;
    if (!ValidDisplayResolutionPreference(preference)) return std::nullopt;
    return preference;
  } catch (const Json::exception&) {
    return std::nullopt;
  }
}
}

bool RemoteResolutionStore::Load(const std::filesystem::path &path) {
  std::lock_guard lock(mutex_);
  path_.clear();
  document_ = {{"version", 1}, {"devices", Json::object()}};
  try {
    if (std::filesystem::exists(path)) {
      if (std::filesystem::file_size(path) > kMaxStoreBytes) return false;
      std::ifstream input(path, std::ios::binary);
      auto json = Json::parse(input);
      if (json.at("version") != 1 || !json.at("devices").is_object()) return false;
      document_ = std::move(json);
    }
    path_ = path;
    return true;
  } catch (const std::exception &) {
    return false;
  }
}

std::vector<DisplayResolutionPreference>
RemoteResolutionStore::Get(const std::string &device) const {
  std::lock_guard lock(mutex_);
  std::vector<DisplayResolutionPreference> preferences;
  if (device.empty() || document_.is_null()) return preferences;
  const auto& devices = document_.at("devices");
  const auto found = devices.find(device);
  if (found == devices.end()) return preferences;
  const auto* entries = DisplayEntries(*found);
  if (!entries) return preferences;
  for (const auto& entry : *entries) {
    auto parsed = ReadLocalPreference(entry);
    if (!parsed || std::any_of(preferences.begin(), preferences.end(),
        [&](const auto& other) { return other.display_key == parsed->display_key; })) continue;
    preferences.push_back(std::move(*parsed));
    if (preferences.size() == kMaxResolutionDisplays) break;
  }
  return preferences;
}

bool RemoteResolutionStore::Remember(
    const std::string &device, const DisplayResolutionPreference &preference) {
  if (device.empty() || !ValidDisplayResolutionPreference(preference))
    return false;
  std::lock_guard lock(mutex_);
  if (path_.empty()) return false;
  try {
    auto updated = document_;
    auto& saved = updated["devices"][device];
    if (saved.is_null()) saved = Json::array();
    auto& entries = saved.is_object() ? saved["displays"] : saved;
    if (entries.is_null()) entries = Json::array();
    if (!entries.is_array()) return false;
    const auto found = std::find_if(entries.begin(), entries.end(), [&](const auto& entry) {
      const auto key = entry.find("display_key");
      return key != entry.end() && *key == preference.display_key;
    });
    if (found == entries.end()) {
      entries.insert(entries.begin(), DisplayResolutionPreferenceJson(preference));
    } else {
      (*found)["width"] = preference.resolution.width;
      (*found)["height"] = preference.resolution.height;
      if (preference.pixel_size) {
        auto& pixels = (*found)["pixel_size"];
        if (!pixels.is_object()) pixels = Json::object();
        pixels["width"] = preference.pixel_size->width;
        pixels["height"] = preference.pixel_size->height;
      } else if (auto pixels = found->find("pixel_size"); pixels != found->end()) {
        if (pixels->is_object()) {
          pixels->erase("width");
          pixels->erase("height");
        }
        if (!pixels->is_object() || pixels->empty()) found->erase(pixels);
      }
      // 重存也刷新有效顺序；完整对象前移，保留原有扩展字段。
      std::rotate(entries.begin(), found, std::next(found));
    }
    if (updated == document_) return true;
    const auto text = updated.dump(2);
    if (text.size() > kMaxStoreBytes) return false;
    private_file::EnsureDirectory(path_.parent_path());
    private_file::Write(path_, text);
    document_ = std::move(updated);
    return true;
  } catch (const std::exception &) {
    return false;
  }
}

} // namespace crossdesk
