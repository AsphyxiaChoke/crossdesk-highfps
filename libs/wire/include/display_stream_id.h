/*
 * @Author: DI JUNKUN
 * @Date: 2026-09-01
 * Copyright (c) 2026 by DI JUNKUN, All Rights Reserved.
 */

#ifndef _DISPLAY_STREAM_ID_H_
#define _DISPLAY_STREAM_ID_H_

#include <cstddef>
#include <charconv>
#include <optional>
#include <string>
#include <string_view>

#include <display_resolution.h>

namespace crossdesk {

// MiniRTC stream identifiers are wire-facing logical identifiers. Keep
// them independent from platform display handles and user-visible names, both
// of which may change or contain duplicate/Unicode text.
inline std::string MakeDisplayStreamId(size_t display_index) {
  return "Display" + std::to_string(display_index + 1);
}

inline std::optional<int> ParseDisplayStreamId(std::string_view stream_id) {
  constexpr std::string_view prefix = "Display";
  if (stream_id.substr(0, prefix.size()) != prefix) return std::nullopt;
  stream_id.remove_prefix(prefix.size());
  if (stream_id.empty() || stream_id.front() < '1' || stream_id.front() > '9')
    return std::nullopt;
  int number = 0;
  const auto end = stream_id.data() + stream_id.size();
  const auto parsed = std::from_chars(stream_id.data(), end, number);
  if (parsed.ec != std::errc{} || parsed.ptr != end ||
      number > kMaxResolutionDisplays)
    return std::nullopt;
  return number - 1;
}

inline std::optional<int> ResolveIncomingDisplay(std::string_view stream_id,
                                                 int fallback_display,
                                                 bool concurrent) {
  const int display = ParseDisplayStreamId(stream_id).value_or(fallback_display);
  // 旧版被控端切屏后仍可能收到正在解码的上一屏画面。
  if (!concurrent && display != fallback_display) return std::nullopt;
  return display;
}

inline bool IsRegisteredDisplayStreamId(const std::string& stream_id,
                                        size_t display_count) {
  if (stream_id.empty()) {
    return false;
  }

  for (size_t index = 0; index < display_count; ++index) {
    if (stream_id == MakeDisplayStreamId(index)) {
      return true;
    }
  }
  return false;
}

// Resolves a backend-reported identifier to a stream registered with MiniRTC.
// Backends should report MakeDisplayStreamId(index); the fallbacks keep older
// capture plugins and hotplug transitions safe.
inline std::string ResolveDisplayStreamId(
    const char* reported_id, size_t display_count, int preferred_index = -1,
    const std::string& previous_id = {}) {
  const std::string candidate = reported_id ? reported_id : "";
  if (IsRegisteredDisplayStreamId(candidate, display_count)) {
    return candidate;
  }

  if (preferred_index >= 0 &&
      preferred_index < static_cast<int>(display_count)) {
    return MakeDisplayStreamId(static_cast<size_t>(preferred_index));
  }

  if (IsRegisteredDisplayStreamId(previous_id, display_count)) {
    return previous_id;
  }

  if (display_count == 1) {
    return MakeDisplayStreamId(0);
  }

  return {};
}

}  // namespace crossdesk

#endif
