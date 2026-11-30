/*
 * @Author: DI JUNKUN
 * @Date: 2025-12-28
 * Copyright (c) 2026 by DI JUNKUN, All Rights Reserved.
 */

#ifndef _CLIPBOARD_H_
#define _CLIPBOARD_H_

#include "clipboard_file_promise.h"

#include <array>
#include <cstddef>
#include <cstring>
#include <functional>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace crossdesk {

inline constexpr size_t kMaxClipboardImageBytes = 16 * 1024 * 1024;

inline bool IsClipboardPng(const uint8_t* data, size_t size) {
  constexpr std::array<uint8_t, 8> signature{137, 80, 78, 71, 13, 10, 26, 10};
  return data && size >= signature.size() && size <= kMaxClipboardImageBytes &&
         std::memcmp(data, signature.data(), signature.size()) == 0;
}

class Clipboard {
 public:
  using OnClipboardChanged = std::function<int(const char* data, size_t size)>;

  Clipboard() = default;
  ~Clipboard() = default;

  static std::string GetText();

  static bool SetText(const std::string& text);

  static bool HasText();

  // Main/UI thread only. File paths are UTF-8; a nonempty list takes precedence
  // over a file manager's accompanying text representation. No move/delete.
  static std::optional<std::vector<std::string>> GetFiles();
  static bool SetFiles(const std::vector<std::string>& paths);
  // 只在 UI 线程调用；同时存在文件列表时优先处理文件。
  static std::optional<std::vector<uint8_t>> GetImagePng();
  static bool SetImagePng(const uint8_t* data, size_t size);
  static uint64_t ChangeCount();
  // Publish metadata only. File contents are requested by an actual OS paste.
  // Keep enumerators distinct from X11 macros, including None and Success.
  enum class FileOfferError { NoError, UnavailableRuntime, MountFailed, PublishFailed };
  static bool SetFileOffer(std::shared_ptr<ClipboardFilePromise> offer,
                           FileOfferError* error = nullptr);
  static bool OwnsFileOffer(const std::shared_ptr<ClipboardFilePromise>& offer);
  static void ClearFileOffer();

  static void StartMonitoring(int check_interval_ms = 100,
                              OnClipboardChanged on_changed = nullptr);

  static void StopMonitoring();

  static bool IsMonitoring();
};

}  // namespace crossdesk

#endif
