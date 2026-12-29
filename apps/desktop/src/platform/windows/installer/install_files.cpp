/*
 * @Author: DI JUNKUN
 * @Date: 2026-12-15
 * Copyright (c) 2026 by DI JUNKUN, All Rights Reserved.
 */

#include <windows.h>
#include <objbase.h>

#include "install_snapshot.h"

#include <algorithm>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
namespace fs = std::filesystem;

// 由 NSIS 在服务验证后决定提交或撤回；失败时保留不完整恢复的备份。
constexpr int kInstallFailed = 43;
constexpr int kRestoreFailed = 44;

struct File {
  fs::path source, target, staged, backup;
  bool existed = false;
  bool saved = false;
  bool installed = false;
};

bool Retryable(DWORD error) {
  return error == ERROR_SHARING_VIOLATION || error == ERROR_LOCK_VIOLATION ||
         error == ERROR_ACCESS_DENIED;
}

bool Report(const wchar_t* operation, const fs::path& file, DWORD error) {
  std::wcerr << operation << L" " << file << L" (Win32 " << error << L")\n";
  return false;
}

// Check for open handles as well as mapped executables. Windows may allow
// renaming a running image even though it cannot be opened for writing.
bool Preflight(std::vector<File>& files) {
  const auto deadline = GetTickCount64() + 3000;
  for (auto& file : files) {
    for (;;) {
      const HANDLE handle = CreateFileW(file.target.c_str(), GENERIC_WRITE | DELETE,
          0, nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
      if (handle != INVALID_HANDLE_VALUE) {
        CloseHandle(handle);
        file.existed = true;
        break;
      }
      const DWORD error = GetLastError();
      if (error == ERROR_FILE_NOT_FOUND) break;
      if (!Retryable(error) || GetTickCount64() >= deadline)
        return Report(L"Cannot replace", file.target, error);
      Sleep(100);
    }
  }
  return true;
}

bool Move(const fs::path& from, const fs::path& to) {
  // Never overwrite a file that appeared after preflight.
  const auto deadline = GetTickCount64() + 1000;
  for (;;) {
    if (MoveFileW(from.c_str(), to.c_str())) return true;
    const DWORD error = GetLastError();
    if (!Retryable(error) || GetTickCount64() >= deadline)
      return Report(L"Cannot move", from, error);
    Sleep(100);
  }
}

bool Replace(std::vector<File>& files) {
  // Take the GUI out of circulation first. Do not publish any new binary
  // until all originals have been saved, then publish the GUI last.
  for (auto& file : files) {
    if (!file.existed) continue;
    if (!Move(file.target, file.backup)) return false;
    file.saved = true;
  }
  for (auto it = files.rbegin(); it != files.rend(); ++it) {
    if (!Move(it->staged, it->target)) return false;
    it->installed = true;
  }
  return true;
}

bool Restore(const std::vector<File>& files) {
  bool restored = true;
  for (const auto& file : files) {
    if (file.installed && !Move(file.target, file.staged)) restored = false;
  }
  for (auto it = files.rbegin(); it != files.rend(); ++it) {
    // Leave the old GUI in the backup if a dependency could not be restored.
    if (!restored && it + 1 == files.rend()) break;
    if (it->saved && !Move(it->backup, it->target)) restored = false;
  }
  return restored;
}

template <typename Verify>
int Install(const fs::path& payload, const fs::path& root, Verify verify) {
  GUID id{};
  wchar_t uuid[40]{};
  if (FAILED(CoCreateGuid(&id)) || !StringFromGUID2(id, uuid, 40)) return kInstallFailed;
  if (GetFileAttributesW(root.c_str()) & FILE_ATTRIBUTE_REPARSE_POINT)
    throw std::runtime_error("Invalid installation directory");
  const auto work = root / (std::wstring(L".crossdesk-update-") + uuid);
  std::vector<File> files;
  for (const auto& entry : fs::recursive_directory_iterator(payload)) {
    const auto relative = entry.path().lexically_relative(payload);
    const auto target = root / relative;
    if (GetFileAttributesW(entry.path().c_str()) & FILE_ATTRIBUTE_REPARSE_POINT)
      throw std::runtime_error("Invalid payload entry");
    if (entry.is_directory()) {
      fs::create_directory(target);
      if (GetFileAttributesW(target.c_str()) & FILE_ATTRIBUTE_REPARSE_POINT)
        throw std::runtime_error("Invalid installation subdirectory");
      continue;
    }
    const auto index = std::to_wstring(files.size());
    files.push_back({entry.path(), target, work / (index + L".new"),
                     work / (relative.filename().wstring() + L"." + index + L".old")});
  }
  const auto gui = std::find_if(files.begin(), files.end(), [&](const File& file) {
    return file.target == root / L"CrossDesk.exe";
  });
  if (gui == files.end() || !fs::is_regular_file(payload / L"slint_cpp.dll"))
    throw std::runtime_error("Incomplete application payload");
  std::iter_swap(files.begin(), gui);

  // NSIS may be running from a different volume. Finish copying all bytes
  // before touching any existing file. Only same-volume renames follow.
  if (!fs::create_directory(work)) return kInstallFailed;
  int result = 0;
  for (const auto& file : files) {
    if (!CopyFileW(file.source.c_str(), file.staged.c_str(), TRUE)) {
      Report(L"Cannot stage", file.target, GetLastError());
      result = kInstallFailed;
      break;
    }
  }
  if (!result && (!Preflight(files) || !Replace(files) || (result = verify()) != 0)) {
    if (!Restore(files) || result == kRestoreFailed) {
      std::wcerr << L"Installation recovery files: " << work << L'\n';
      return kRestoreFailed;
    }
    result = kInstallFailed;
  }
  for (const auto& file : files) {
    if (file.saved && !result) DeleteFileW(file.backup.c_str());
    if (result) DeleteFileW(file.staged.c_str());
  }
  if (!RemoveDirectoryW(work.c_str())) Report(L"Cannot clean up", work, GetLastError());
  return result;
}
}  // namespace

#ifndef CROSSDESK_INSTALL_FIXTURE
int wmain(int argc, wchar_t** argv) {
  if (argc == 2 && std::wstring_view(argv[1]) == L"--same-user") return SameDesktopUser() ? 0 : 1;
  if (argc != 8 || !fs::path(argv[1]).is_absolute()) return kInstallFailed;
  // 只复制本次安装器进程中的匿名事件，避免同名事件抢占与磁盘事务清单篡改。
  HANDLE parent = OpenProcess(SYNCHRONIZE | PROCESS_DUP_HANDLE, FALSE, wcstoul(argv[2], nullptr, 10));
  if (!parent) return kInstallFailed;
  HANDLE signals[5]{};
  for (int i = 0; i < 5; ++i) {
    HANDLE source = reinterpret_cast<HANDLE>(wcstoull(argv[i + 3], nullptr, 10));
    if (!DuplicateHandle(parent, source, GetCurrentProcess(), &signals[i], 0, FALSE, DUPLICATE_SAME_ACCESS))
      return kInstallFailed;
  }
  auto [ready, commit, rollback, done, failed] = signals;
  int result = kInstallFailed;
  try {
    InstallSnapshot snapshot;
    if (snapshot.Save()) {
      result = Install(fs::path(argv[0]).parent_path() / L"payload", argv[1], [&] {
        HANDLE waiting[] = {rollback, parent, commit};
        if (SetEvent(ready) && WaitForMultipleObjects(3, waiting, FALSE, INFINITE) == WAIT_OBJECT_0 + 2)
          return 0;
        return snapshot.Rollback() ? kInstallFailed : kRestoreFailed;
      });
    }
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    result = kRestoreFailed;
  }
  SetEvent(result == kRestoreFailed ? failed : done);
  return result;
}
#endif
