#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace crossdesk::personal_update {

inline constexpr std::string_view kOrigin = "https://8.138.201.116";
inline constexpr std::string_view kReleasePath = "/crossdesk-releases/";
inline constexpr std::string_view kManifestName = "version.json";
inline constexpr size_t kManifestLimit = 64 * 1024;
inline constexpr uint64_t kArtifactLimit = 512ULL * 1024 * 1024;

enum class Channel { Installer, Portable };
using VersionKey = std::array<uint64_t, 6>;

struct Artifact {
  std::string version;
  std::string build_id;
  std::string file_name;
  std::string url;
  std::string sha256;
  uint64_t size = 0;
  std::string notes;
  VersionKey key{};
};

bool ValidFileName(std::string_view name, Channel channel);
std::string ArtifactUrl(std::string_view name);
std::optional<VersionKey> LocalVersion(std::string_view version, std::string_view build_id);
bool ParseManifest(std::string_view body, Channel channel, std::optional<Artifact>& artifact);

enum class Verification { Valid, Mismatch, FileError, Cancelled };
Verification VerifyFile(const std::filesystem::path& file, const Artifact& artifact,
                        const std::atomic<bool>& cancelled);
Verification VerifyDownloadedFile(const std::filesystem::path& part, const Artifact& artifact,
                                  const std::atomic<bool>& cancelled);

}  // namespace crossdesk::personal_update
