/*
 * @Author: DI JUNKUN
 * @Date: 2026-11-09
 * Copyright (c) 2026 by DI JUNKUN, All Rights Reserved.
 */

#ifndef _LOCAL_HOST_STATUS_H_
#define _LOCAL_HOST_STATUS_H_

#include <nlohmann/json.hpp>
#include <string>

namespace crossdesk {

// Pending sections survive deferred settings and failed local persistence.
// Clear each flag only after its section has been applied successfully.
struct LocalHostStatus {
  nlohmann::json values = nlohmann::json::object();
  // Retain the last advertised paths across detach so a host crash can be diagnosed.
  std::string diagnostic_log_directory, diagnostic_component_directory;
  bool config_dirty = true;
  bool identity_dirty = true;
  uint64_t controller_sequence = 0;
  uint64_t next_privacy_drain = 0, privacy_drain = 0;
  bool privacy_drained = false;
  bool controllers_dirty = true;
  bool trusted_dirty = true;

  void Reset() {
    values.clear();
    controller_sequence = 0;
    privacy_drain = 0;
    privacy_drained = false;
    config_dirty = identity_dirty = controllers_dirty = trusted_dirty = true;
  }

  void Merge(nlohmann::json update) {
    if (update.contains("diagnostic_log_directory")) {
      diagnostic_log_directory = update.value("diagnostic_log_directory", "");
      diagnostic_component_directory = update.value("diagnostic_component_log_directory", "");
    }
    const auto changed = [&](const char* field) {
      return update.contains(field) &&
          (!values.contains(field) || update.at(field) != values.at(field));
    };
    config_dirty |= changed("config");
    identity_dirty |= changed("identity") || changed("self_hosted") || changed("server_key");
    // 只有真正携带列表的较新采样才能更新镜像；省略列表的心跳不会刷新旧列表。
    if (update.contains("controllers")) {
      const auto sequence = update.value("controller_sequence", uint64_t{0});
      if (sequence > controller_sequence) {
        controller_sequence = sequence;
        controllers_dirty = true;
      } else {
        update.erase("controllers");
      }
    }
    update.erase("controller_sequence");
    trusted_dirty |= changed("trusted");
    values.update(update);
  }
};

}  // namespace crossdesk

#endif
