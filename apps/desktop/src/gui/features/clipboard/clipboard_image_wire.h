#pragma once

#include <algorithm>
#include <chrono>
#include <string>
#include <string_view>
#include <utility>

#include "clipboard.h"

namespace crossdesk::clipboard_image {

inline constexpr std::string_view kMagic = "CDIM";
inline constexpr size_t kHeaderBytes = 20;
inline constexpr size_t kChunkBytes = 32 * 1024;

inline bool IsFrame(const char* data, size_t size) {
  return data && size >= kMagic.size() &&
      std::memcmp(data, kMagic.data(), kMagic.size()) == 0;
}

// 线上整数使用小端序，避免依赖 C++ 结构体布局。
inline void Write32(char* output, uint32_t value) {
  for (unsigned i = 0; i < 4; ++i)
    output[i] = static_cast<char>((value >> (8 * i)) & 0xff);
}

inline uint32_t Read32(const char* input) {
  uint32_t value = 0;
  for (unsigned i = 0; i < 4; ++i)
    value |= static_cast<uint32_t>(static_cast<unsigned char>(input[i])) << (8 * i);
  return value;
}

template <typename Send>
bool SendPng(const std::vector<uint8_t>& png, uint32_t token, Send send) {
  if (!token || !IsClipboardPng(png.data(), png.size())) return false;
  std::string packet(kMagic);
  packet.resize(kHeaderBytes + kChunkBytes);
  Write32(packet.data() + 4, token);
  Write32(packet.data() + 8, static_cast<uint32_t>(png.size()));
  for (size_t offset = 0; offset < png.size();) {
    const size_t chunk = std::min(kChunkBytes, png.size() - offset);
    Write32(packet.data() + 12, static_cast<uint32_t>(offset));
    Write32(packet.data() + 16, static_cast<uint32_t>(chunk));
    std::memcpy(packet.data() + kHeaderBytes, png.data() + offset, chunk);
    if (!send(std::string_view(packet.data(), kHeaderBytes + chunk))) return false;
    offset += chunk;
  }
  return true;
}

inline uint64_t Hash(const std::vector<uint8_t>& png) {
  uint64_t hash = 14695981039346656037ULL;
  for (const uint8_t byte : png) {
    hash ^= byte;
    hash *= 1099511628211ULL;
  }
  return hash;
}

struct Image {
  std::vector<uint8_t> png;
  uint64_t revision = 0;
};

class Assembler {
 public:
  std::optional<Image> Receive(const char* data, size_t size, uint64_t revision) {
    if (size < kHeaderBytes || !IsFrame(data, size)) return std::nullopt;
    const auto token = Read32(data + 4);
    const auto total = Read32(data + 8);
    const auto offset = Read32(data + 12);
    const auto chunk = Read32(data + 16);
    if (!token || !total || total > kMaxClipboardImageBytes || offset >= total ||
        !chunk || chunk > kChunkBytes || chunk > total - offset ||
        chunk != size - kHeaderBytes) return std::nullopt;
    const auto now = std::chrono::steady_clock::now();
    if (offset == 0) {
      image_ = {{}, revision};
      token_ = token;
      total_ = total;
    } else if (token != token_ || total != total_ || offset != image_.png.size()) {
      return std::nullopt;
    } else if (now - last_chunk_ > std::chrono::seconds(30) ||
               image_.revision != revision) {
      image_ = {};
      token_ = 0;
      return std::nullopt;
    }
    const auto* bytes = reinterpret_cast<const uint8_t*>(data + kHeaderBytes);
    image_.png.insert(image_.png.end(), bytes, bytes + chunk);
    last_chunk_ = now;
    if (image_.png.size() != total_) return std::nullopt;
    Image complete = std::exchange(image_, {});
    token_ = 0;
    if (!IsClipboardPng(complete.png.data(), complete.png.size())) return std::nullopt;
    return complete;
  }

 private:
  Image image_;
  uint32_t token_ = 0;
  uint32_t total_ = 0;
  std::chrono::steady_clock::time_point last_chunk_{};
};

}  // namespace crossdesk::clipboard_image
