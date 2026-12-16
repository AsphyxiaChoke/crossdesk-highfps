#pragma once

#include <string>

#include <nlohmann/json.hpp>

namespace crossdesk {

inline std::string SignalDevicePreferenceKey(const std::string& host, int port,
                                             const std::string& id) {
  return nlohmann::json::array({"signal", host, port, id}).dump();
}

inline std::string LanDevicePreferenceKey(const std::string& id) {
  return nlohmann::json::array({"lan", id}).dump();
}

}  // namespace crossdesk
