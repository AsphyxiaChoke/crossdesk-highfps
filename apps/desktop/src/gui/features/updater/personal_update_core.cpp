#include "personal_update_core.h"

#include <charconv>
#include <fstream>
#include <memory>
#include <unordered_set>
#include <vector>

#include <nlohmann/json.hpp>
#include <openssl/evp.h>

namespace crossdesk::personal_update {
namespace {

bool Number(std::string_view text, uint64_t& result) {
  if (text.empty()) return false;
  const auto last = text.data() + text.size();
  const auto parsed = std::from_chars(text.data(), last, result);
  return parsed.ec == std::errc{} && parsed.ptr == last;
}

bool DigitsInRange(std::string_view text, uint64_t first, uint64_t last) {
  uint64_t number = 0;
  return Number(text, number) && number >= first && number <= last;
}

bool Date(std::string_view digits, uint64_t& date) {
  if (digits.size() != 8 || !Number(digits, date)) return false;
  const auto year = date / 10000;
  const auto month = (date / 100) % 100;
  const auto day = date % 100;
  constexpr int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (year == 0 || month == 0 || month > 12 || day == 0) return false;
  const bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
  return day <= static_cast<uint64_t>(days[month - 1] + (month == 2 && leap ? 1 : 0));
}

bool Timestamp(std::string_view text) {
  if (text.size() < 20 || text[4] != '-' || text[7] != '-' || text[10] != 'T' ||
      text[13] != ':' || text[16] != ':') return false;
  uint64_t date = 0;
  if (!Date(std::string(text.substr(0, 4)) + std::string(text.substr(5, 2)) +
                std::string(text.substr(8, 2)), date) ||
      !DigitsInRange(text.substr(11, 2), 0, 23) ||
      !DigitsInRange(text.substr(14, 2), 0, 59) ||
      !DigitsInRange(text.substr(17, 2), 0, 59)) return false;
  text.remove_prefix(19);
  if (text.front() == '.') {
    const auto zone = text.find_first_not_of("0123456789", 1);
    if (zone == 1 || zone == std::string_view::npos) return false;
    text.remove_prefix(zone);
  }
  return text == "Z" || (text.size() == 6 && (text[0] == '+' || text[0] == '-') &&
                        text[3] == ':' && DigitsInRange(text.substr(1, 2), 0, 23) &&
                        DigitsInRange(text.substr(4, 2), 0, 59));
}

std::optional<VersionKey> ReadVersion(std::string_view version, std::string_view build_id,
                                      bool legacy) {
  VersionKey key{};
  if (!version.empty() && (version.front() == 'v' || version.front() == 'V'))
    version.remove_prefix(1);
  const auto hyphen = version.find('-');
  auto parts = version.substr(0, hyphen);
  size_t count = 0;
  for (;;) {
    const auto dot = parts.find('.');
    if (count >= 3 || !Number(parts.substr(0, dot), key[count])) return std::nullopt;
    ++count;
    if (dot == std::string_view::npos) break;
    parts.remove_prefix(dot + 1);
  }
  if (!legacy && count != 3) return std::nullopt;
  if (hyphen != std::string_view::npos) {
    auto suffix = version.substr(hyphen + 1);
    const auto date_sep = suffix.find('-');
    if (legacy && suffix.size() == 8) {
      if (!Date(suffix, key[4])) return std::nullopt;
    } else {
      const auto hotfix = suffix.substr(0, date_sep);
      if (hotfix.size() > 4 || !Number(hotfix, key[3])) return std::nullopt;
      if (date_sep != std::string_view::npos &&
          (!legacy || !Date(suffix.substr(date_sep + 1), key[4]))) return std::nullopt;
    }
  }
  if (!build_id.empty()) {
    const auto dot = build_id.find('.');
    if (!Date(build_id.substr(0, dot), key[4]) ||
        (dot != std::string_view::npos && !Number(build_id.substr(dot + 1), key[5])))
      return std::nullopt;
  } else if (!legacy) {
    return std::nullopt;
  }
  return key;
}

bool LetterOrDigit(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
}

bool ValidSha256(std::string_view hash) {
  return hash.size() == 64 && hash.find_first_not_of("0123456789abcdef") == std::string_view::npos;
}

bool ReadString(const nlohmann::json& object, const char* key, std::string& value) {
  const auto item = object.find(key);
  if (item == object.end() || !item->is_string()) return false;
  value = item->get<std::string>();
  return true;
}

}  // namespace

bool ValidFileName(std::string_view name, Channel channel) {
  const std::string_view extension = channel == Channel::Installer ? ".exe" : ".zip";
  if (name.size() <= extension.size() || name.size() > 200 || !LetterOrDigit(name.front()) ||
      name.substr(name.size() - extension.size()) != extension ||
      name.find("..") != std::string_view::npos) return false;
  for (char c : name) {
    if (!LetterOrDigit(c) && c != '.' && c != '_' && c != '-') return false;
  }
  std::string stem(name.substr(0, name.find('.')));
  for (char& c : stem) {
    if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
  }
  // Windows 会把这些文件名解析为设备，即使它们带有扩展名。
  return stem != "CON" && stem != "PRN" && stem != "AUX" && stem != "NUL" &&
         !(stem.size() == 4 && (stem.compare(0, 3, "COM") == 0 ||
                               stem.compare(0, 3, "LPT") == 0) &&
           stem.back() >= '0' && stem.back() <= '9');
}

std::string ArtifactUrl(std::string_view name) {
  return std::string(kOrigin) + std::string(kReleasePath) + std::string(name);
}

std::optional<VersionKey> LocalVersion(std::string_view version, std::string_view build_id) {
  return ReadVersion(version, build_id, true);
}

bool ParseManifest(std::string_view body, Channel channel, std::optional<Artifact>& artifact) {
  artifact.reset();
  if (body.empty() || body.size() > kManifestLimit || body.substr(0, 3) == "\xef\xbb\xbf" ||
      body.find('\0') != std::string_view::npos) return false;
  using Json = nlohmann::json;
  using Event = Json::parse_event_t;
  struct InvalidObject {};
  std::vector<std::unordered_set<std::string>> keys;
  Json root;
  try {
    // 清单层级很浅；拒绝重复键，避免不同 JSON 解析器选择不同的值。
    root = Json::parse(body.begin(), body.end(), [&](int depth, Event event, Json& parsed) {
      if (depth > 16) throw InvalidObject{};
      if (event == Event::object_start) keys.emplace_back();
      if (event == Event::object_end) keys.pop_back();
      if (event == Event::key && !keys.back().insert(parsed.get<std::string>()).second)
        throw InvalidObject{};
      return true;
    }, false);
  } catch (const InvalidObject&) {
    return false;
  }
  if (!root.is_object()) return false;
  const auto schema = root.find("schema_version");
  std::string published_at;
  if (schema == root.end() || !schema->is_number_integer() || *schema != 1 ||
      !ReadString(root, "published_at", published_at) || !Timestamp(published_at)) return false;
  const auto entry = root.find(channel == Channel::Installer ? "windows_installer" : "windows_portable");
  if (entry == root.end() || entry->is_null()) return true;
  if (!entry->is_object()) return false;

  Artifact parsed;
  const auto size = entry->find("size");
  if (!ReadString(*entry, "version", parsed.version) ||
      !ReadString(*entry, "build_id", parsed.build_id) ||
      !ReadString(*entry, "file_name", parsed.file_name) ||
      !ReadString(*entry, "url", parsed.url) ||
      !ReadString(*entry, "sha256", parsed.sha256) ||
      !ReadString(*entry, "notes", parsed.notes) ||
      !ValidFileName(parsed.file_name, channel) || parsed.url != ArtifactUrl(parsed.file_name) ||
      !ValidSha256(parsed.sha256) || parsed.notes.size() > 4096 ||
      size == entry->end() || !size->is_number_unsigned()) return false;
  for (unsigned char c : parsed.notes) {
    if ((c < 32 && c != '\t' && c != '\n' && c != '\r') || c == 127) return false;
  }
  parsed.size = size->get<uint64_t>();
  const auto key = ReadVersion(parsed.version, parsed.build_id, false);
  if (parsed.size == 0 || parsed.size > kArtifactLimit || !key) return false;
  parsed.key = *key;
  artifact = std::move(parsed);
  return true;
}

Verification VerifyFile(const std::filesystem::path& file, const Artifact& artifact,
                        const std::atomic<bool>& cancelled) {
  std::ifstream stream(file, std::ios::binary);
  const std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> ctx(EVP_MD_CTX_new(), EVP_MD_CTX_free);
  if (!stream || !ctx || EVP_DigestInit_ex(ctx.get(), EVP_sha256(), nullptr) != 1)
    return Verification::FileError;

  std::array<char, 64 * 1024> buffer;
  uint64_t size = 0;
  while (!cancelled.load()) {
    stream.read(buffer.data(), buffer.size());
    const auto bytes = static_cast<size_t>(stream.gcount());
    size += bytes;
    if (size > artifact.size) return Verification::Mismatch;
    if (bytes && EVP_DigestUpdate(ctx.get(), buffer.data(), bytes) != 1)
      return Verification::FileError;
    if (stream.bad()) return Verification::FileError;
    if (stream.eof()) break;
    if (stream.fail()) return Verification::FileError;
  }
  if (cancelled.load()) return Verification::Cancelled;
  if (size != artifact.size) return Verification::Mismatch;
  std::array<unsigned char, EVP_MAX_MD_SIZE> digest;
  unsigned int length = 0;
  if (EVP_DigestFinal_ex(ctx.get(), digest.data(), &length) != 1 || length != 32)
    return Verification::FileError;
  constexpr char hex[] = "0123456789abcdef";
  std::string actual;
  actual.reserve(length * 2);
  for (unsigned int i = 0; i < length; ++i) {
    actual += hex[digest[i] >> 4];
    actual += hex[digest[i] & 0x0f];
  }
  return actual == artifact.sha256 ? Verification::Valid : Verification::Mismatch;
}

Verification VerifyDownloadedFile(const std::filesystem::path& part, const Artifact& artifact,
                                  const std::atomic<bool>& cancelled) {
  const auto result = VerifyFile(part, artifact, cancelled);
  if (result == Verification::Valid) return result;
  std::error_code error;
  std::filesystem::remove(part, error);
  return error ? Verification::FileError : result;
}

}  // namespace crossdesk::personal_update
