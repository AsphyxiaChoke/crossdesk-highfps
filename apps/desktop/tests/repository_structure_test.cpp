#include <array>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>

namespace {

std::filesystem::path FindRepoRoot() {
  std::filesystem::path current = std::filesystem::current_path();
  while (!current.empty()) {
    if (std::filesystem::exists(current / "xmake.lua") &&
        std::filesystem::exists(
            current /
            "libs/wire/include/remote_action.h") &&
        std::filesystem::exists(
            current / "apps/desktop/xmake/targets.lua")) {
      return current;
    }
    const auto parent = current.parent_path();
    if (parent == current) break;
    current = parent;
  }
  return {};
}

std::string ReadFile(const std::filesystem::path& path) {
  std::ifstream file(path, std::ios::binary);
  if (!file) {
    return {};
  }
  std::ostringstream contents;
  contents << file.rdbuf();
  return contents.str();
}

bool IsCheckedWireFile(const std::filesystem::path& path) {
  static constexpr std::array<std::string_view, 8> kExtensions = {
      ".h", ".hpp", ".c", ".cc", ".cpp", ".m", ".mm", ".lua"};
  const std::string extension = path.extension().string();
  for (std::string_view candidate : kExtensions) {
    if (extension == candidate) {
      return true;
    }
  }
  return false;
}

bool CheckWireBoundary(const std::filesystem::path& repo_root) {
  static constexpr std::array<std::string_view, 12> kForbiddenReferences = {
      "apps/desktop", "../desktop", "platform/common", "<windows.h>",
      "<Windows.h>",      "<AppKit/",     "<Cocoa/",       "<CoreGraphics/",
      "<X11/",            "<wayland-",    "<linux/",       "<d3d"};

  bool ok = true;
  const std::filesystem::path wire_root = repo_root / "libs/wire";
  for (const auto& entry :
       std::filesystem::recursive_directory_iterator(wire_root)) {
    if (!entry.is_regular_file() || !IsCheckedWireFile(entry.path())) {
      continue;
    }
    const std::string contents = ReadFile(entry.path());
    for (std::string_view forbidden : kForbiddenReferences) {
      if (contents.find(forbidden) == std::string::npos) {
        continue;
      }
      std::cerr << entry.path().lexically_relative(repo_root).string()
                << " crosses the wire/app boundary with: " << forbidden
                << '\n';
      ok = false;
    }
  }
  return ok;
}

bool CheckPlatformIncludesArePrivate(
    const std::filesystem::path& repo_root) {
  const std::filesystem::path targets_path =
      repo_root / "apps/desktop/xmake/targets.lua";
  const std::string targets = ReadFile(targets_path);
  if (targets.empty()) {
    std::cerr << "failed to read "
              << targets_path.lexically_relative(repo_root).string() << '\n';
    return false;
  }

  bool ok = true;
  std::size_t cursor = 0;
  constexpr std::string_view kCall = "add_includedirs(";
  constexpr std::string_view kPlatformPath =
      "apps/desktop/src/platform/";
  while ((cursor = targets.find(kCall, cursor)) != std::string::npos) {
    const std::size_t call_end = targets.find(')', cursor + kCall.size());
    if (call_end == std::string::npos) {
      std::cerr << "unterminated add_includedirs call in "
                << targets_path.lexically_relative(repo_root).string() << '\n';
      return false;
    }

    const std::string_view call(targets.data() + cursor,
                                call_end - cursor + 1);
    std::string compact_call;
    compact_call.reserve(call.size());
    for (char character : call) {
      if (!std::isspace(static_cast<unsigned char>(character))) {
        compact_call.push_back(character);
      }
    }
    if (call.find(kPlatformPath) != std::string_view::npos &&
        compact_call.find("public=true") != std::string::npos) {
      std::cerr << "platform implementation include directory is public: "
                << call << '\n';
      ok = false;
    }
    cursor = call_end + 1;
  }
  return ok;
}

bool CheckWireLayout(const std::filesystem::path& repo_root) {
  static constexpr std::array<std::string_view, 5> kForbiddenPaths = {
      "libs/wire/include/crossdesk", "libs/wire/xmake.lua", "libs/wire/.xmake",
      "xmake.protocol.lua", "xmake.wire.lua"};
  bool ok = true;
  for (std::string_view relative_path : kForbiddenPaths) {
    if (!std::filesystem::exists(repo_root / relative_path)) {
      continue;
    }
    std::cerr << "forbidden legacy layer, standalone project, or wire cache: "
              << relative_path << '\n';
    ok = false;
  }
  return ok;
}

bool CheckDesktopProductSurface(const std::filesystem::path& repo_root) {
  const auto desktop = repo_root / "apps/desktop";
  constexpr std::array<std::string_view, 11> removed = {
      "version.crossdesk.cn", "downloads.crossdesk.cn", "hualongai", "zhenapi",
      "afdian", "kofi", "MiniRtcSetAnnouncementCacheDirectory", "announcements_list",
      "gallery_view.slint", "gallery_presence_ids_", "ui_->wall"};
  bool ok = true;
  for (const auto& root : {desktop / "src/app", desktop / "src/gui", desktop / "src/platform"}) {
    for (const auto& entry : std::filesystem::recursive_directory_iterator(root)) {
      if (!entry.is_regular_file() ||
          (!IsCheckedWireFile(entry.path()) && entry.path().extension() != ".slint")) continue;
      const auto source = ReadFile(entry.path());
      for (const auto marker : removed) {
        if (source.find(marker) == std::string::npos) continue;
        std::cerr << entry.path().lexically_relative(repo_root).string()
                  << " still references a removed desktop feature: " << marker << '\n';
        ok = false;
      }
    }
  }
  const auto ui = desktop / "src/gui/ui";
  for (const auto* path : {"gallery_view.slint", "gallery_settings.slint",
                          "gallery_network_dialog.slint", "message_panel.slint",
                          "sponsor_strip.slint", "icons/sponsors"}) {
    if (!std::filesystem::exists(ui / path)) continue;
    std::cerr << "Removed desktop resource still exists: " << path << '\n';
    ok = false;
  }
  const auto nsis = ReadFile(desktop / "scripts/windows/nsis_script.nsi");
  std::istringstream lines(nsis);
  for (std::string line; std::getline(lines, line);) {
    const auto op = line.find_first_not_of(" \t");
    if (op == std::string::npos || line.compare(op, 5, "File ") != 0 ||
        line.find("crossdesk_updater") == std::string::npos) continue;
    std::cerr << "Installer still bundles the legacy updater\n";
    ok = false;
  }
  return ok;
}

bool CheckPersonalUpdaterSecurity(const std::filesystem::path& repo_root) {
  const auto desktop = repo_root / "apps/desktop";
  bool ok = true;
  constexpr std::array<std::string_view, 6> kForbiddenUpdaterMarkers = {
      "crossdesk.cn",
      "SECURITY_FLAG_IGNORE_",
      "WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS",
      "SSL_VERIFY_NONE",
      "http://",
      "crossdesk_updater"};

  const auto check_file = [&](const std::filesystem::path& path) {
    const auto source = ReadFile(path);
    if (source.empty()) {
      std::cerr << "failed to read personal updater source: "
                << path.lexically_relative(repo_root).string() << '\n';
      ok = false;
      return;
    }
    for (const auto marker : kForbiddenUpdaterMarkers) {
      if (source.find(marker) == std::string::npos) continue;
      std::cerr << path.lexically_relative(repo_root).string()
                << " violates personal OTA security guard: " << marker << '\n';
      ok = false;
    }
  };

  const auto updater_dir = desktop / "src/gui/features/updater";
  if (!std::filesystem::exists(updater_dir)) {
    std::cerr << "missing personal updater directory\n";
    return false;
  }
  for (const auto& entry :
       std::filesystem::recursive_directory_iterator(updater_dir)) {
    if (!entry.is_regular_file() || !IsCheckedWireFile(entry.path())) continue;
    check_file(entry.path());
  }

  const auto platform_path =
      desktop / "src/platform/windows/gui/personal_update_platform.cpp";
  check_file(platform_path);

  const auto core_header = ReadFile(updater_dir / "personal_update_core.h");
  if (core_header.find("\"https://8.138.201.116\"") == std::string::npos ||
      core_header.find("\"/crossdesk-releases/\"") == std::string::npos) {
    std::cerr << "personal_update_core.h must pin https://8.138.201.116/crossdesk-releases/\n";
    ok = false;
  }
  const auto platform_source = ReadFile(platform_path);
  if (platform_source.find("WINHTTP_OPTION_REDIRECT_POLICY_NEVER") ==
          std::string::npos ||
      platform_source.find("WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2") ==
          std::string::npos) {
    std::cerr << "personal_update_platform.cpp must enforce TLS 1.2+ and disable redirects\n";
    ok = false;
  }
  return ok;
}

}  // namespace

int main() {
  const std::filesystem::path repo_root = FindRepoRoot();
  if (repo_root.empty()) {
    std::cerr << "failed to locate repository root\n";
    return 1;
  }

  bool ok = true;
  static constexpr std::array<std::string_view, 10> kLegacyRootDirectories = {
      "src",    "ios",       "icons", "tests",      "xmake",
      "shared", "platforms", "wire",  "submodules", "thirdparty"};
  for (std::string_view directory : kLegacyRootDirectories) {
    if (!std::filesystem::exists(repo_root / directory)) {
      continue;
    }
    std::cerr << "legacy root directory still exists: " << directory << '\n';
    ok = false;
  }

  ok &= CheckWireBoundary(repo_root);
  ok &= CheckPlatformIncludesArePrivate(repo_root);
  ok &= CheckWireLayout(repo_root);
  ok &= CheckDesktopProductSurface(repo_root);
  ok &= CheckPersonalUpdaterSecurity(repo_root);
  return ok ? 0 : 1;
}
