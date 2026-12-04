/*
 * @Author: DI JUNKUN
 * @Date: 2026-10-12
 * Copyright (c) 2026 by DI JUNKUN, All Rights Reserved.
 */

#ifndef _GALLERY_WORKSPACE_H_
#define _GALLERY_WORKSPACE_H_

#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "gallery_storage.h"
#include "thumbnail.h"

namespace crossdesk::gallery {
struct Member {
  std::string id;
  std::string group;
};

// 历史分组沿用 deskhub.json。旧版布局元数据按原样保留。
struct Workspace {
  std::vector<Member> members;
  std::vector<std::string> groups;

  static std::string NormalizeId(const std::string &input) {
    std::string result;
    for (size_t i = 0; i < input.size();) {
      const auto ch = static_cast<unsigned char>(input[i]);
      if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') {
        ++i;
        continue;
      }
      if (i + 2 < input.size() && ch == 0xEF &&
          static_cast<unsigned char>(input[i + 1]) == 0xBC &&
          static_cast<unsigned char>(input[i + 2]) >= 0x90 &&
          static_cast<unsigned char>(input[i + 2]) <= 0x99) {
        result += char('0' + static_cast<unsigned char>(input[i + 2]) - 0x90);
        i += 3;
      } else if (input.compare(i, 3, "\xe3\x80\x80") == 0)
        i += 3;
      else
        result += input[i++];
    }
    return result;
  }
  static bool ValidId(const std::string &id) {
    return id.size() == 9 &&
           std::all_of(id.begin(), id.end(),
                       [](unsigned char c) { return c >= '0' && c <= '9'; });
  }
  static bool ValidMemberId(const std::string &id) {
    return ValidId(id) || Thumbnail::IsLanRecordId(id);
  }
  bool Contains(const std::string &id) const {
    return wall_ids_.count(id) != 0;
  }
  // nullopt 表示全部设备，空字符串表示未分组。
  bool MatchesGroup(const std::string &id,
                    const std::optional<std::string> &group) const {
    if (!group)
      return true;
    if (group->empty())
      return std::none_of(members.begin(), members.end(), [&](const auto &m) {
        return m.id == id && !m.group.empty();
      });
    return std::any_of(members.begin(), members.end(), [&](const auto &m) {
      return m.id == id && m.group == *group;
    });
  }
  // 更新分组时沿用该设备在 members 中的原始位置。
  bool SetGroups(const std::string &id, const std::vector<std::string> &names) {
    if (!ValidMemberId(id))
      return false;
    std::vector<Member> replacements;
    std::set<std::string> seen;
    for (const auto &name : names)
      if (!name.empty() && seen.insert(name).second)
        replacements.push_back({id, name});
    if (replacements.empty())
      replacements.push_back({id, ""});
    std::vector<Member> updated;
    bool inserted = false;
    for (const auto &member : members) {
      if (member.id != id) {
        updated.push_back(member);
      } else if (!inserted) {
        updated.insert(updated.end(), replacements.begin(), replacements.end());
        inserted = true;
      }
    }
    if (!inserted)
      updated.insert(updated.end(), replacements.begin(), replacements.end());
    members = std::move(updated);
    for (const auto &member : replacements)
      if (!member.group.empty() &&
          std::find(groups.begin(), groups.end(), member.group) == groups.end())
        groups.push_back(member.group);
    PruneGroups();
    return true;
  }
  bool HasAssignments(const std::string &id) const {
    return std::any_of(members.begin(), members.end(),
                       [&](const auto &m) { return m.id == id; });
  }
  static constexpr size_t kMaxGroupNameLength = 64;

  enum class GroupNameError {
    kOk,
    kEmpty,
    kTooLong,
    kReserved,
    kNotFound,
    kDuplicate,
  };

  static std::string TrimGroupName(std::string_view input) {
    // UTF-8 encodings of the Unicode White_Space property, independent of locale.
    static constexpr auto spaces = std::to_array<std::string_view>({
        " ", "\t", "\n", "\v", "\f", "\r", "\u0085", "\u00a0", "\u1680",
        "\u2000", "\u2001", "\u2002", "\u2003", "\u2004", "\u2005", "\u2006",
        "\u2007", "\u2008", "\u2009", "\u200a", "\u2028", "\u2029", "\u202f",
        "\u205f", "\u3000"});
    while (!input.empty()) {
      const auto space = std::find_if(spaces.begin(), spaces.end(),
          [&](auto s) { return input.starts_with(s); });
      if (space == spaces.end()) break;
      input.remove_prefix(space->size());
    }
    while (!input.empty()) {
      const auto space = std::find_if(spaces.begin(), spaces.end(),
          [&](auto s) { return input.ends_with(s); });
      if (space == spaces.end()) break;
      input.remove_suffix(space->size());
    }
    return std::string(input);
  }
  static size_t GroupNameLength(std::string_view name) {
    size_t count = 0;
    for (unsigned char ch : name)
      if ((ch & 0xC0) != 0x80)
        ++count;
    return count;
  }
  static bool HasControlCharacters(std::string_view name) {
    return std::any_of(name.begin(), name.end(), [](unsigned char ch) {
      return ch < 0x20 || ch == 0x7F;
    });
  }
  static bool IsReservedGroupName(
      std::string_view name,
      const std::vector<std::string> &extra_reserved = {}) {
    if (name == "全部设备" || name == "未分组" ||
        name == "All devices" || name == "Ungrouped")
      return true;
    return std::any_of(extra_reserved.begin(), extra_reserved.end(),
                       [&](const auto &reserved) {
                         return !reserved.empty() && name == reserved;
                       });
  }
  GroupNameError ValidateGroupName(
      std::string_view candidate,
      const std::vector<std::string> &extra_reserved = {}) const {
    const auto trimmed = TrimGroupName(candidate);
    if (trimmed.empty() || HasControlCharacters(trimmed))
      return GroupNameError::kEmpty;
    if (GroupNameLength(trimmed) > kMaxGroupNameLength)
      return GroupNameError::kTooLong;
    if (IsReservedGroupName(trimmed, extra_reserved))
      return GroupNameError::kReserved;
    return GroupNameError::kOk;
  }
  bool HasGroup(std::string_view name) const {
    return std::find(groups.begin(), groups.end(), name) != groups.end();
  }
  GroupNameError ResolveAssignmentGroup(
      std::string &name, const std::vector<std::string> &extra_reserved) const {
    // Reuse persisted names verbatim, including names accepted by older clients.
    if (name.empty() || HasGroup(name)) return GroupNameError::kOk;
    name = TrimGroupName(name);
    if (HasGroup(name)) return GroupNameError::kOk;
    return ValidateGroupName(name, extra_reserved);
  }
  GroupNameError ValidateRenameGroup(
      const std::string &old_name, const std::string &new_name,
      const std::vector<std::string> &extra_reserved = {}) const {
    if (old_name.empty() || !HasGroup(old_name))
      return GroupNameError::kNotFound;
    const auto name_error = ValidateGroupName(new_name, extra_reserved);
    if (name_error != GroupNameError::kOk)
      return name_error;
    const auto trimmed = TrimGroupName(new_name);
    if (trimmed != old_name && HasGroup(trimmed))
      return GroupNameError::kDuplicate;
    return GroupNameError::kOk;
  }
  bool RenameGroup(std::string old_name, const std::string &new_name) {
    if (ValidateRenameGroup(old_name, new_name) != GroupNameError::kOk)
      return false;
    const auto trimmed = TrimGroupName(new_name);
    if (trimmed == old_name)
      return true;
    const auto group_it = std::find(groups.begin(), groups.end(), old_name);
    *group_it = trimmed;
    std::vector<Member> updated;
    updated.reserve(members.size());
    std::set<std::string> seen_renamed;
    for (auto &member : members) {
      if (member.group == old_name)
        member.group = trimmed;
      if (member.group == trimmed && !seen_renamed.insert(member.id).second)
        continue;
      updated.push_back(std::move(member));
    }
    members = std::move(updated);
    return true;
  }
  bool DeleteGroup(std::string name) {
    if (name.empty() || !std::erase(groups, name)) return false;
    // 保留设备第一条分组记录的位置，兼容旧版的排序方式。
    std::vector<Member> remaining;
    std::set<std::string> seen, empty_assignments;
    for (auto &member : members) {
      const bool first = seen.insert(member.id).second;
      if (member.group == name) {
        if (!first) continue;
        member.group.clear();
      }
      if (member.group.empty() && !empty_assignments.insert(member.id).second) continue;
      remaining.push_back(std::move(member));
    }
    members = std::move(remaining);
    return true;
  }
  void Forget(const std::string& id) {
    std::erase_if(members, [&](const auto& member) { return member.id == id; });
    PruneGroups();
  }
  bool Load(const std::filesystem::path &path) {
    *this = {};
    try {
      if (!std::filesystem::exists(path)) return true;
      std::ifstream file(path);
      auto doc = nlohmann::json::parse(file);
      const int version = doc.at("version").get<int>();
      if ((version != 1 && version != 2) || !doc.at("members").is_array())
        return false;
      if (version == 2 && !doc.at("wall_ids").is_array())
        return false;
      Workspace loaded;
      for (const auto &member : doc.at("members")) {
        const auto id = member.at("id").get<std::string>();
        loaded.AddAssignment(id, member.value("group", ""));
        if (version == 1 && ValidId(id)) loaded.wall_ids_.insert(id);
      }
      if (version == 2)
        for (const auto &id : doc.at("wall_ids"))
          loaded.wall_ids_.insert(id.get<std::string>());
      loaded.original_ = std::move(doc);
      *this = std::move(loaded);
      return true;
    } catch (...) {
      return false;
    }
  }

  bool Save(const std::filesystem::path &path) {
    try {
      // 读取失败时不允许用空的工作区覆盖用户现有文件。
      if (original_.is_null() && std::filesystem::exists(path)) return false;
      auto doc = original_;
      if (doc.is_null() || doc.at("version") == 1) {
        // 旧格式把所有成员隐式加入墙，转为显式列表后新增分组不会改变它。
        doc["version"] = 2;
        doc["wall_ids"] = wall_ids_;
      }
      doc["members"] = nlohmann::json::array();
      for (const auto &m : members)
        doc["members"].push_back({{"id", m.id}, {"group", m.group}});
      if (!WriteAtomically(path, doc.dump(2))) return false;
      original_ = std::move(doc);
      return true;
    } catch (...) {
      return false;
    }
  }

private:
  std::set<std::string> wall_ids_;
  nlohmann::json original_;

  bool AddAssignment(const std::string &id, const std::string &group) {
    if (!ValidMemberId(id))
      return false;
    if (std::any_of(members.begin(), members.end(), [&](const auto &m) {
          return m.id == id && m.group == group;
        }))
      return false;
    if (!group.empty() &&
        std::find(groups.begin(), groups.end(), group) == groups.end())
      groups.push_back(group);
    members.push_back({id, group});
    return true;
  }
  void PruneGroups() {
    groups.erase(std::remove_if(groups.begin(), groups.end(),
                                [&](const auto &name) {
                                  return std::none_of(members.begin(),
                                                      members.end(),
                                                      [&](const auto &m) {
                                                        return m.group == name;
                                                      });
                                }),
                 groups.end());
  }
};
} // namespace crossdesk::gallery

#endif
