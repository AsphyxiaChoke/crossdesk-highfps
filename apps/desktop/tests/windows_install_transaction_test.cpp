#define CROSSDESK_INSTALL_FIXTURE
#include "../src/platform/windows/installer/install_files.cpp"
#include <fstream>

int main() {
  const auto base = fs::temp_directory_path() / (L"CrossDesk install " + std::to_wstring(GetCurrentProcessId()));
  const auto payload = base / L"payload", root = base / L"old version";
  if (!fs::create_directory(base) || !fs::create_directory(payload) || !fs::create_directory(root)) return 1;
  const auto gui = root / L"CrossDesk.exe", dll = root / L"slint_cpp.dll";
  for (auto name : {L"CrossDesk.exe", L"slint_cpp.dll", L"uninstall.exe", L"Repair-CrossDesk-Service.cmd"}) {
    std::ofstream(payload / name) << "new";
    std::ofstream(root / name) << "old";
  }
  std::ofstream(payload / "extra.dll") << "new";
  auto consistent = [&](const char* expected) {
    for (auto name : {L"CrossDesk.exe", L"slint_cpp.dll", L"uninstall.exe", L"Repair-CrossDesk-Service.cmd"}) {
      std::string value;
      std::ifstream(root / name) >> value;
      if (value != expected) return false;
    }
    return true;
  };
  bool checked = false;
  auto result = Install(payload, root, [&] {
    checked = consistent("new") && fs::exists(root / "extra.dll");
    return kInstallFailed;
  });
  if (result != kInstallFailed || !checked || !consistent("old") || fs::exists(root / "extra.dll")) return 2;
  HANDLE held = CreateFileW(dll.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
  if (held == INVALID_HANDLE_VALUE) return 3;
  result = Install(payload, root, [] { return 0; });
  CloseHandle(held);
  if (result != kInstallFailed || !consistent("old")) return 4;
  if (Install(payload, root, [] { return 0; }) != 0 || !consistent("new")) return 5;
  for (const auto& entry : fs::directory_iterator(root)) if (entry.is_directory()) return 6;
  for (const auto& entry : fs::directory_iterator(payload)) {
    fs::remove(root / entry.path().filename());
    fs::remove(entry.path());
  }
  fs::remove(payload);
  fs::remove(root);
  fs::remove(base);
  std::cout << "Install transaction passed\n";
}
