/*
 * @Author: DI JUNKUN
 * @Date: 2026-11-11
 * Copyright (c) 2026 by DI JUNKUN, All Rights Reserved.
 */

#ifndef _DISPLAY_RESOLUTION_STATE_H_
#define _DISPLAY_RESOLUTION_STATE_H_

#include <display_resolution.h>
#include <cmath>

namespace crossdesk {

// Guarded by RemoteSession::display_resolution_mutex_. The current selection
// always comes from the host, never from an unacknowledged request.
struct DisplayResolutionState {
  std::vector<DisplayResolutionInfo> displays;
  DisplayResolutionChange requested;
  bool pending = false;
  bool failed = false;
  uint64_t request_tick = 0;
  uint64_t host_info_generation = 0;
  bool host_info_received = false;
  std::vector<DisplayResolutionPreference> remembered_to_restore;

  bool remember = true;

  void ReceiveHostInfo(std::vector<DisplayResolutionInfo> available) {
    if (!host_info_received) ++host_info_generation;
    host_info_received = true;
    displays = std::move(available);
  }

  void ResetConnection() {
    const auto generation = host_info_generation;
    *this = {};
    host_info_generation = generation;
  }

  std::optional<DisplayResolutionChange> BeginRemembered(uint64_t now) {
    if (!host_info_received || pending) return std::nullopt;
    while (!remembered_to_restore.empty()) {
      const auto saved = std::move(remembered_to_restore.back());
      remembered_to_restore.pop_back();
      const auto display = std::find_if(displays.begin(), displays.end(),
          [&](const auto& info) { return info.display_key == saved.display_key; });
      if (display == displays.end()) continue;
      DisplayResolutionChange change{display->display_id, display->display_key, saved.resolution};
      change.pixel_size = saved.pixel_size;
      if (Begin(change, now, false)) return requested;
    }
    return std::nullopt;
  }

  bool Begin(const DisplayResolutionChange &selection, uint64_t now, bool remember_selection = true) {
    if (pending)
      return false;
    for (const auto &display : displays) {
      if (!SupportsDisplayResolution(display, selection))
        continue;
      if (IsCurrentDisplayResolution(display, selection))
        return false;
      uint32_t next = requested.request_id + 1;
      if (next == 0)
        next = 1;
      requested = {display.display_id, display.display_key,
                   selection.resolution, next, false, selection.pixel_size};
      pending = true;
      failed = false;
      request_tick = now;
      remember = remember_selection;
      return true;
    }
    return false;
  }

  std::optional<DisplayResolutionPreference> Complete(const DisplayResolutionChange &response,
                std::vector<DisplayResolutionInfo> actual) {
    if (response.request_id != requested.request_id ||
        response.display_id != requested.display_id ||
        response.display_key != requested.display_key ||
        !(response.resolution == requested.resolution) ||
        (response.pixel_size && response.pixel_size != requested.pixel_size))
      return std::nullopt;
    displays = std::move(actual);
    pending = false;
    failed = !response.accepted;
    if (response.accepted) {
      const auto found = std::find_if(
          displays.begin(), displays.end(), [&](const auto &display) {
            return display.display_id == response.display_id &&
                   display.display_key == response.display_key &&
                   IsCurrentDisplayResolution(display, requested);
          });
      if (found != displays.end())
        return remember ? std::optional(found->CurrentPreference()) : std::nullopt;
      failed = true;
    }
    return std::nullopt;
  }

  void Expire(uint64_t now) {
    if (pending && now - request_tick >= 10000) {
      pending = false;
      failed = true;
    }
  }
};

struct AutoFitLayout {
  int display_id = -1;
  int width = 0;
  int height = 0;
  bool fullscreen = false;
  uint64_t host_info_generation = 0;

  bool Update(int next_display, int next_width, int next_height, bool next_fullscreen,
              uint64_t next_generation) {
    if (next_width < 320 || next_height < 200) return false;
    if (display_id == next_display && fullscreen == next_fullscreen &&
        host_info_generation == next_generation &&
        std::abs(next_width - width) < 48 && std::abs(next_height - height) < 48)
      return false;
    *this = {next_display, next_width, next_height, next_fullscreen, next_generation};
    return true;
  }
};

// Initial host information can arrive before Connected. Consume it only once
// per connection, and let legacy controllers without metadata start after a
// bounded wait. Late metadata can still apply the remembered selection.
struct DisplayResolutionStartup {
  bool connected = false;
  bool received = false;
  bool applied = false;
  uint64_t deadline = 0;
  std::vector<DisplayResolutionPreference> preferences;

  void Begin(uint64_t now) {
    if (connected) return;
    connected = true;
    deadline = now + 2000;
  }

  void Receive(std::vector<DisplayResolutionPreference> values) {
    if (received) return;
    preferences = std::move(values);
    received = true;
  }

  bool NeedsApply() const { return connected && received && !applied; }

  bool Ready(uint64_t now) const {
    return !connected || applied || (!received && now >= deadline);
  }
};

} // namespace crossdesk

#endif
