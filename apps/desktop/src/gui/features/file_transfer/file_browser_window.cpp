#include "features/file_transfer/file_browser_window.h"

#include <algorithm>
#include <any>
#include <cctype>
#include <climits>
#include <cstdio>
extern unsigned char fa_solid_900_ttf[];
extern unsigned int fa_solid_900_ttf_len;
#include "ui/model_update.h"
#include "localization.h"
#include "filesystem_utf8.h"
#include "application/window_geometry.h"
#include "application/window_presentation.h"
#if defined(__APPLE__)
#include "platform/window_drag.h"
#elif defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <ole2.h>
#include <shellapi.h>
#include <wrl/implements.h>
#undef CreateDirectory
#else
#include <SDL3/SDL.h>
#endif

namespace crossdesk {
namespace {
constexpr size_t kMaxVisibleTaskRows = 256;
slint::SharedString S(std::string_view value) { return slint::SharedString(value); }
std::string Size(uint64_t bytes) {
  const char* units[] = {"B", "KB", "MB", "GB", "TB"};
  double value = static_cast<double>(bytes); int unit = 0;
  while (value >= 1024 && unit < 4) { value /= 1024; ++unit; }
  char text[64]; std::snprintf(text, sizeof(text), unit ? "%.1f %s" : "%.0f %s", value, units[unit]);
  return text;
}
bool IsWindowsPath(const std::string& path) {
  return (path.size() > 1 && std::isalpha(static_cast<unsigned char>(path[0])) &&
          path[1] == ':') || path.starts_with("\\\\");
}
std::string Join(const std::string& parent, const std::string& name) {
  const bool windows = IsWindowsPath(parent);
  if (parent.empty() || parent.back() == '/' || (windows && parent.back() == '\\'))
    return parent + name;
  return parent + (windows ? "\\" : "/") + name;
}
std::string Name(const std::string& path) {
  const auto slash = path.find_last_of(IsWindowsPath(path) ? "/\\" : "/");
  return slash == std::string::npos || slash == path.size() - 1 ? path : path.substr(slash + 1);
}
bool Matches(const std::string& text, const std::string& filter) {
  return std::search(text.begin(), text.end(), filter.begin(), filter.end(),
      [](unsigned char a, unsigned char b) { return std::tolower(a) == std::tolower(b); }) != text.end();
}
std::string Utf8Path(const std::filesystem::path& path) {
  const auto utf8 = path.u8string();
  return {utf8.begin(), utf8.end()};
}
int HexDigit(unsigned char ch) {
  if (ch >= '0' && ch <= '9') return ch - '0';
  ch = static_cast<unsigned char>(std::tolower(ch));
  if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
  return -1;
}
bool AsciiEqual(std::string_view left, std::string_view right) {
  return std::equal(left.begin(), left.end(), right.begin(), right.end(),
      [](unsigned char a, unsigned char b) { return std::tolower(a) == std::tolower(b); });
}
std::string DecodeDropPath(std::string_view value) {
  if (value.empty() || value.front() == '#' || value.find('\0') != std::string_view::npos) return {};
  if (!AsciiEqual(value.substr(0, 7), "file://")) return std::string(value);
  value.remove_prefix(7);
  std::string path;
  if (!value.starts_with('/')) {
    const auto slash = value.find('/');
    if (slash == std::string_view::npos) return {};
    if (AsciiEqual(value.substr(0, slash), "localhost")) value.remove_prefix(slash);
    else {
#if defined(_WIN32)
      path = "//";
#else
      return {};
#endif
    }
  }
  for (size_t i = 0; i < value.size(); ++i) {
    if (value[i] != '%') { path += value[i]; continue; }
    if (value.size() - i < 3) return {};
    const auto high = HexDigit(static_cast<unsigned char>(value[i + 1]));
    const auto low = HexDigit(static_cast<unsigned char>(value[i + 2]));
    if (high < 0 || low < 0 || (!high && !low)) return {};
    path += static_cast<char>(high * 16 + low);
    i += 2;
  }
#if defined(_WIN32)
  if (path.size() > 3 && path[0] == '/' && path[2] == ':' && path[3] == '/')
    path.erase(0, 1);
#endif
  return path;
}
}
#if defined(_WIN32)
// Slint 1.17 的 winit 后端不把系统文件拖放转给 DropArea，只在本窗口接入 CF_HDROP。
struct FileBrowserWindow::WindowsDropRegistration {
  using ClassicCom = Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>;
  struct Target final : Microsoft::WRL::RuntimeClass<ClassicCom, IDropTarget> {
    Target(FileBrowserWindow& browser, HWND hwnd) : owner(&browser), window(hwnd) {}

    HRESULT STDMETHODCALLTYPE DragEnter(IDataObject* data, DWORD, POINTL point, DWORD* effect) override {
      auto format = FileFormat();
      file_drop = data && data->QueryGetData(&format) == S_OK;
      return DragOver(0, point, effect);
    }
    HRESULT STDMETHODCALLTYPE DragOver(DWORD, POINTL point, DWORD* effect) override {
      if (!effect) return E_POINTER;
      *effect = file_drop && Side(point) >= 0 ? *effect & DROPEFFECT_COPY : DROPEFFECT_NONE;
      return S_OK;
    }
    HRESULT STDMETHODCALLTYPE DragLeave() override {
      file_drop = false;
      return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Drop(IDataObject* data, DWORD, POINTL point, DWORD* effect) override {
      if (!effect) return E_POINTER;
      const auto copy_allowed = (*effect & DROPEFFECT_COPY) != 0;
      *effect = DROPEFFECT_NONE;
      file_drop = false;
      const auto side = Side(point);
      if (!copy_allowed || side < 0 || !data) return S_OK;
      try {
        auto format = FileFormat();
        STGMEDIUM storage{};
        if (FAILED(data->GetData(&format, &storage))) return S_OK;
        const std::unique_ptr<STGMEDIUM, decltype(&ReleaseStgMedium)> medium(&storage, &ReleaseStgMedium);
        if (storage.tymed != TYMED_HGLOBAL || !storage.hGlobal) return S_OK;
        const auto drop = reinterpret_cast<HDROP>(storage.hGlobal);
        const auto count = DragQueryFileW(drop, UINT_MAX, nullptr, 0);
        if (side == 1 && count > kMaxTransferTopLevelPaths) {
          if (owner) owner->Notice(owner->Error("too_many_drop_paths"), true);
          return S_OK;
        }
        std::vector<std::string> paths;
        const auto limit = (std::min)(count, static_cast<UINT>(kMaxTransferTopLevelPaths));
        paths.reserve(limit);
        for (UINT i = 0; i < limit; ++i) {
          const auto length = DragQueryFileW(drop, i, nullptr, 0);
          if (!length) continue;
          std::wstring filename(static_cast<size_t>(length) + 1, L'\0');
          if (!DragQueryFileW(drop, i, filename.data(), length + 1)) continue;
          filename.resize(length);
          paths.push_back(Utf8Path(std::filesystem::path(filename)));
        }
        if (owner && owner->DropExternalPaths(side == 1, paths)) *effect = DROPEFFECT_COPY;
      } catch (const std::exception&) {
        return E_FAIL;
      }
      return S_OK;
    }

    FileBrowserWindow* owner;

   private:
    static FORMATETC FileFormat() {
      return {CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL};
    }
    int Side(POINTL point) const {
      if (!owner || !owner->Visible()) return -1;
      POINT client{point.x, point.y};
      if (!ScreenToClient(window, &client)) return -1;
      const float scale = owner->window_->window().scale_factor();
      if (!(scale > 0.0f)) return -1;
      return owner->window_->invoke_external_drop_target(
          static_cast<float>(client.x) / scale, static_cast<float>(client.y) / scale);
    }
    HWND window;
    bool file_drop = false;
  };

  WindowsDropRegistration(FileBrowserWindow& owner, HWND hwnd) : window(hwnd) {
    if (FAILED(OleInitialize(nullptr))) return;
    ole_initialized = true;
    target = Microsoft::WRL::Make<Target>(owner, window);
    if (!target) return;
    auto result = RegisterDragDrop(window, target.Get());
    // winit 原生目标已注册，但其文件事件在 Slint 后端被忽略。
    if (result == DRAGDROP_E_ALREADYREGISTERED && SUCCEEDED(RevokeDragDrop(window)))
      result = RegisterDragDrop(window, target.Get());
    registered = SUCCEEDED(result);
  }
  ~WindowsDropRegistration() {
    if (target) target->owner = nullptr;
    if (registered) RevokeDragDrop(window);
    target.Reset();
    if (ole_initialized) OleUninitialize();
  }

  HWND window;
  Microsoft::WRL::ComPtr<Target> target;
  bool ole_initialized = false, registered = false;
};
#endif

std::string FileBrowserWindow::Tr(const char* chinese, const char* english) const { return chinese_ ? chinese : english; }
FileBrowserWindow::FileBrowserWindow(FileTransferManager& transfers, std::string remote,
    bool controller, int language)
    : transfers_(transfers), remote_(std::move(remote)),
      connection_generation_(transfers_.browser().Generation(remote_)),
      chinese_(language == 0 || language == 3) {
  transfers_.browser().TakeEvents(remote_);
  window_->window().window_handle().register_font_from_data(
      fa_solid_900_ttf, fa_solid_900_ttf_len);
  // Resolve the native frame at its final size while it is still hidden.
  // Otherwise show() applies the preferred size after we have centered it.
  window_->window().set_size(slint::LogicalSize({900, 620}));
  window_->set_chinese(chinese_);
  UpdateActionLabels(language);
  SetPeerName("");
  window_->set_local_role(S(controller ? Tr("控制端", "Controller") : Tr("被控端", "Host")));
  window_->set_remote_role(S(controller ? Tr("被控端", "Host") : Tr("控制端", "Controller")));
  window_->set_local_entries(panes_[0].rows); window_->set_local_tree(panes_[0].tree);
  window_->set_remote_entries(panes_[1].rows); window_->set_remote_tree(panes_[1].tree);
  window_->set_tasks(tasks_);
  window_->on_navigate([this](bool remote, slint::SharedString path) { Navigate(remote, std::string(path)); });
  window_->on_refresh([this](bool remote) { Navigate(remote, panes_[remote].path); });
  window_->on_up([this](bool remote) { Navigate(remote, panes_[remote].parent); });
  window_->on_filter([this](bool remote, slint::SharedString filter) {
    auto& pane = panes_[remote]; pane.filter = std::string(filter); pane.selected.clear(); UpdatePane(remote);
  });
  window_->on_sort([this](bool remote, int column) {
    auto& pane = panes_[remote];
    if (column < 0 || column > 2 || pane.busy || !pane.loaded ||
        !pane.error.empty() || window_->get_drag_active()) return;
    const auto sort_column = static_cast<SortColumn>(column);
    pane.sort_descending = pane.sort_column == sort_column ? !pane.sort_descending
        : sort_column != SortColumn::Name;
    pane.sort_column = sort_column;
    SortEntries(pane);
    UpdatePane(remote);
  });
  window_->on_toggle_hidden([this](bool remote) {
    auto& pane = panes_[remote]; pane.show_hidden = !pane.show_hidden;
    pane.selected.clear(); UpdatePane(remote); UpdateTree(remote);
  });
  window_->on_select_entry([this](bool remote, int index) {
    auto& pane = panes_[remote];
    if (index < 0 || index >= static_cast<int>(pane.rows->row_count())) return;
    auto row = *pane.rows->row_data(index);
    if (row.link) return;
    SelectSource(remote);
    const std::string path(row.path);
    if (!pane.selected.erase(path)) pane.selected.insert(path);
    UpdatePane(remote);
  });
  window_->on_select_all([this](bool remote) {
    SelectSource(remote);
    auto& pane = panes_[remote];
    bool all = true;
    for (size_t i = 0; i < pane.rows->row_count(); ++i) {
      const auto row = *pane.rows->row_data(i);
      if (!row.link && !pane.selected.count(std::string(row.path))) all = false;
    }
    for (size_t i = 0; i < pane.rows->row_count(); ++i) {
      const auto row = *pane.rows->row_data(i);
      if (all) pane.selected.erase(std::string(row.path));
      else if (!row.link) pane.selected.insert(std::string(row.path));
    }
    UpdatePane(remote);
  });
  window_->on_clear_selection([this] {
    if (window_->get_drag_active()) return;
    for (int side = 0; side < 2; ++side) {
      panes_[side].selected.clear();
      UpdatePane(side);
    }
  });
  window_->on_open_entry([this](bool remote, int index) {
    auto& pane = panes_[remote];
    if (index < 0 || index >= static_cast<int>(pane.rows->row_count())) return;
    const auto row = *pane.rows->row_data(index);
    if (row.directory) OpenDirectory(remote, std::string(row.path));
  });
  window_->on_open_directory([this](bool remote, slint::SharedString path) {
    OpenDirectory(remote, std::string(path));
  });
  window_->on_tree_open([this](bool remote, int index) {
    const auto& pane = panes_[remote];
    if (index >= 0 && index < static_cast<int>(pane.tree->row_count()))
      Navigate(remote, std::string(pane.tree->row_data(index)->path));
  });
  window_->on_tree_toggle([this](bool remote, int index) {
    auto& pane = panes_[remote];
    if (index < 0 || index >= static_cast<int>(pane.tree->row_count())) return;
    const std::string path(pane.tree->row_data(index)->path);
    if (!pane.expanded.erase(path)) {
      pane.expanded.insert(path);
      if (!pane.directories.count(path)) Navigate(remote, path, true);
    }
    UpdateTree(remote);
  });
  window_->on_drag_data([this](bool remote, slint::SharedString path, int) {
    return MakeDragData(remote, std::string(path));
  });
  window_->on_drag_state([this](const slint::DataTransfer& data, bool active) {
    if (!active) { CancelDrag(); return; }
    const auto value = data.user_data();
    const auto stored = std::any_cast<std::shared_ptr<DragPayload>>(&value);
    if (!stored || !*stored) return;
    const auto payload = DropPayload(!(*stored)->remote, data);
    if (!payload) return;
    window_->set_drag_active(true);
    window_->set_drag_count(static_cast<int>(payload->paths->size()));
    SelectSource(payload->remote);
    panes_[payload->remote].selected = {payload->paths->begin(), payload->paths->end()};
    UpdatePane(payload->remote);
  });
  window_->on_can_drop([this](bool remote, const slint::DataTransfer& data) {
    return static_cast<bool>(DropPayload(remote, data));
  });
  window_->on_dropped([this](bool remote, const slint::DataTransfer& data) {
    const auto payload = DropPayload(remote, data);
    if (!payload) return false;
    // The drag owns a snapshot of both directories and its selected paths.
    // Consume before queueing so repeated release events cannot send twice.
    payload->consumed = true;
    return QueueTransfer(payload->remote, *payload->paths, payload->target_directory);
  });
  window_->on_cancel_drag([this] { CancelDrag(); });
  window_->on_operation([this](bool remote, Operation kind, slint::SharedString path) {
    OpenOperation(remote, kind, std::string(path));
  });
  window_->on_submit_operation([this](slint::SharedString name) { SubmitOperation(std::string(name)); });
  window_->on_cancel_operation([this] { CancelOperation(); });
  window_->on_send_entry([this](bool remote, slint::SharedString path) {
    TransferEntry(remote, std::string(path));
  });
  window_->on_accept_external_drop([](const slint::DataTransfer& data) {
    return !data.has_user_data() && data.has_plain_text();
  });
  window_->on_external_drop([this](bool remote, const slint::DataTransfer& data) {
    return DropExternalText(remote, data);
  });
  window_->on_transfer([this](bool download) { Transfer(download); });
  window_->on_toggle_task([this](int row) {
    const auto id = static_cast<uint32_t>(row);
    if (!expanded_tasks_.erase(id)) expanded_tasks_.insert(id);
    next_sync_ = {};
  });
  window_->on_cancel_task([this](int id) { transfers_.CancelBrowserTransfer(remote_, static_cast<uint32_t>(id)); });
  window_->on_clear_finished([this] {
    using Status = FileTransferManager::FileTransferState::FileTransferStatus;
    for (const auto& [id, task] : history_)
      if (task.status == Status::Completed || task.status == Status::Failed || task.status == Status::Cancelled) {
        if (task.parent_id && history_.count(task.parent_id)) continue;
        dismissed_.insert(id);
        expanded_tasks_.erase(id);
      }
    next_sync_ = {};
  });
  window_->window().on_close_requested([this] {
    show_pending_ = false;
    CancelOperation();
    CancelDrag();
#if defined(_WIN32)
    windows_drop_.reset();
#endif
    window_->hide(); return slint::CloseRequestResponse::KeepWindowShown;
  });
  Navigate(false, ""); Navigate(true, "");
}
FileBrowserWindow::~FileBrowserWindow() {
#if defined(_WIN32)
  windows_drop_.reset();
#endif
}

void FileBrowserWindow::SetPeerName(const std::string& name) {
  const auto text = S(name.empty() ? Tr("远端设备", "Remote device") : name);
  if (window_->get_peer_name() != text) window_->set_peer_name(text);
}
void FileBrowserWindow::UpdateActionLabels(int language) {
  window_->set_send_local_text(S(localization::Literal("发送到本机", language)));
  window_->set_send_remote_text(S(localization::Literal("发送到远端", language)));
  window_->set_clear_completed_text(S(localization::Literal("清除已完成", language)));
  window_->set_open_directory_text(S(localization::Literal("打开目录", language)));
}
bool FileBrowserWindow::PresentsResult(uint32_t id,
    FileTransferManager::FileTransferState::FileTransferStatus status) const {
  using Status = FileTransferManager::FileTransferState::FileTransferStatus;
  if (!PresentsTransfers() ||
      (status != Status::Completed && status != Status::Failed && status != Status::Cancelled))
    return false;
  const auto task = history_.find(id);
  if (task == history_.end() || task->second.status != status) return false;
  if (dismissed_.count(id)) return true;
  if (!window_->get_tasks_expanded()) return false;
  for (size_t row = 0; row < tasks_->row_count(); ++row)
    if (tasks_->row_data(row)->id == static_cast<int>(id)) return true;
  return false;
}
bool FileBrowserWindow::CenterOnScreen() {
  auto& window = window_->window();
  if (window.is_fullscreen() || window.is_maximized()) return true;
#if defined(__APPLE__)
  return CenterNativeWindowOnScreen(window.appkit_view());
#elif defined(_WIN32)
  const HWND hwnd = window.win32_hwnd();
  if (!hwnd) return false;
  MONITORINFO monitor{sizeof(MONITORINFO)};
  RECT frame{};
  if (!GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &monitor) ||
      !GetWindowRect(hwnd, &frame)) return false;
  const auto& bounds = monitor.rcWork;
  const auto target = window_geometry::CenteredPosition(
      {static_cast<int>(bounds.left), static_cast<int>(bounds.top),
       static_cast<int>(bounds.right - bounds.left),
       static_cast<int>(bounds.bottom - bounds.top)},
      {static_cast<int>(frame.right - frame.left),
       static_cast<int>(frame.bottom - frame.top)});
  return SetWindowPos(hwnd, nullptr, target.x, target.y, 0, 0,
      SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE) != 0;
#else
#if defined(__linux__) && !defined(__OHOS__)
  // Native Wayland placement belongs to the compositor.
  if (window.wayland_surface()) return true;
#endif
  const auto position = window.position();
  const auto size = window.size();
  if (!size.width || !size.height) return false;
  const SDL_Point center{position.x + static_cast<int>(size.width / 2),
                         position.y + static_cast<int>(size.height / 2)};
  SDL_DisplayID display = SDL_GetDisplayForPoint(&center);
  if (!display) display = SDL_GetPrimaryDisplay();
  SDL_Rect bounds{};
  if (!display || !SDL_GetDisplayUsableBounds(display, &bounds)) return false;
  const auto target = window_geometry::CenteredPosition(
      {bounds.x, bounds.y, bounds.w, bounds.h},
      {static_cast<int>(size.width), static_cast<int>(size.height)});
  window.set_position(slint::PhysicalPosition({target.x, target.y}));
  return true;
#endif
}
void FileBrowserWindow::Show(bool expand_tasks) {
  if (expand_tasks) window_->set_tasks_expanded(true);
  if (!Tick()) return;
  if (Visible()) {
    window_->window().set_minimized(false);
  } else {
    show_pending_ = true;
    ShowWhenReady();
  }
  if (!panes_[1].busy && !panes_[1].error.empty()) Navigate(true, panes_[1].path);
}
void FileBrowserWindow::ShowWhenReady() {
  if (!show_pending_ || !NativeWindowReady(window_->window())) return;
#if defined(__APPLE__)
  if (!ConfigureWhiteWindowChrome(window_->window().appkit_view())) return;
#endif
  if (!CenterOnScreen()) return;
#if defined(_WIN32)
  windows_drop_ = std::make_unique<WindowsDropRegistration>(*this, window_->window().win32_hwnd());
#endif
  show_pending_ = false;
  window_->show();
}
void FileBrowserWindow::OpenDirectory(bool remote, const std::string& path) {
  const auto& pane = panes_[remote];
  if (!SessionConnected() || !pane.loaded || pane.busy || pane.operation_request ||
      !pane.error.empty() || window_->get_drag_active() || operation_dialog_) return;
  // Resolve the menu target by path, never by a row index that can change.
  const auto entry = std::find_if(pane.entries.begin(), pane.entries.end(), [&](const auto& item) {
    return item.row.directory && std::string_view(item.row.path) == path;
  });
  if (entry != pane.entries.end()) Navigate(remote, path);
}
void FileBrowserWindow::Navigate(bool remote, const std::string& path, bool tree) {
  if (window_->get_drag_active()) CancelDrag();
  if (remote && !transfers_.BrowserConnected(remote_)) { Notice(Error("disconnected"), true); return; }
  auto& pane = panes_[remote];
  if (pane.operation_request) return;
  for (auto it = requests_.begin(); it != requests_.end();) {
    if (it->second.remote == remote && it->second.tree == tree &&
        (!tree || it->second.path == path)) {
      transfers_.browser().CancelList(remote_, it->first);
      it = requests_.erase(it);
    } else ++it;
  }
  const auto id = transfers_.browser().List(remote_, path, !remote);
  requests_[id] = {remote, tree, path};
  if (!tree) {
    pane.request = id; pane.busy = true; pane.error.clear(); pane.loading.clear();
    pane.select_after_list.clear(); pane.selected.clear(); UpdatePane(remote);
  }
}
void FileBrowserWindow::SortEntries(Pane& pane) {
  std::sort(pane.entries.begin(), pane.entries.end(), [&](const Entry& a, const Entry& b) {
    // Folder grouping and unknown dates stay consistent in either direction.
    if (a.row.directory != b.row.directory) return a.row.directory;
    int order = 0;
    if (pane.sort_column == SortColumn::Modified) {
      const bool a_known = a.modified_ms.has_value() || !a.modified.empty();
      const bool b_known = b.modified_ms.has_value() || !b.modified.empty();
      if (a_known != b_known) return a_known;
      if (a.modified_ms && b.modified_ms)
        order = *a.modified_ms < *b.modified_ms ? -1 : *a.modified_ms > *b.modified_ms ? 1 : 0;
      else order = a.modified.compare(b.modified);
    } else if (pane.sort_column == SortColumn::Size && !a.row.directory) {
      order = a.bytes < b.bytes ? -1 : a.bytes > b.bytes ? 1 : 0;
    }
    if (!order) order = a.name_key.compare(b.name_key);
    if (!order) order = std::string_view(a.row.name).compare(std::string_view(b.row.name));
    if (!order) order = std::string_view(a.row.path).compare(std::string_view(b.row.path));
    return pane.sort_descending ? order > 0 : order < 0;
  });
}
void FileBrowserWindow::UpdatePane(bool remote) {
  auto& pane = panes_[remote];
  std::vector<ui::BrowserEntry> rows;
  size_t selectable = 0;
  rows.reserve(pane.entries.size());
  for (const auto& item : pane.entries) {
    auto entry = item.row;
    if (!pane.show_hidden && std::string(entry.name).starts_with('.')) continue;
    if (!Matches(std::string(entry.name), pane.filter)) continue;
    entry.selected = pane.selected.count(std::string(entry.path));
    if (!entry.link) ++selectable;
    rows.push_back(std::move(entry));
  }
  ui::UpdateModelRows(*pane.rows, std::move(rows));
  const bool busy = pane.busy || pane.operation_request != 0;
  const auto summary = pane.operation_request ? Tr("正在处理…", "Applying changes…")
      : pane.busy ? (pane.loading.empty() ? Tr("正在读取目录…", "Loading folder…") : pane.loading)
      : std::to_string(pane.rows->row_count()) + Tr(" 项", " items");
  const bool up = pane.loaded && !pane.parent.empty() && pane.path != pane.parent;
  const bool all = selectable > 0 && pane.selected.size() == selectable;
  if (remote) {
    window_->set_remote_sort_column(static_cast<int>(pane.sort_column));
    window_->set_remote_sort_descending(pane.sort_descending);
    window_->set_remote_current_path(S(pane.path));
    window_->set_remote_filter(S(pane.filter));
    window_->set_remote_hidden(pane.show_hidden);
    window_->set_remote_busy(busy); window_->set_remote_status(S(summary));
    window_->set_remote_error(S(pane.error)); window_->set_remote_up(up);
    window_->set_remote_selected(static_cast<int>(pane.selected.size())); window_->set_remote_all(all);
  } else {
    window_->set_local_sort_column(static_cast<int>(pane.sort_column));
    window_->set_local_sort_descending(pane.sort_descending);
    window_->set_local_current_path(S(pane.path));
    window_->set_local_filter(S(pane.filter));
    window_->set_local_hidden(pane.show_hidden);
    window_->set_local_busy(busy); window_->set_local_status(S(summary));
    window_->set_local_error(S(pane.error)); window_->set_local_up(up);
    window_->set_local_selected(static_cast<int>(pane.selected.size())); window_->set_local_all(all);
  }
  UpdateAvailability();
}

void FileBrowserWindow::UpdateTree(bool remote) {
  auto& pane = panes_[remote];
  std::vector<ui::BrowserTreeEntry> rows;
  const auto append = [&](auto&& self, const std::string& path, const std::string& name, int depth) -> void {
    if (depth > 24) return;
    const bool expanded = pane.expanded.count(path);
    rows.push_back({S(name), S(path), depth, expanded, pane.path == path});
    if (expanded) {
      const auto it = pane.directories.find(path);
      if (it != pane.directories.end())
        for (const auto& entry : it->second)
          if (entry.directory && !entry.link && (pane.show_hidden || !std::string(entry.name).starts_with('.')))
            self(self, std::string(entry.path), std::string(entry.name), depth + 1);
    }
  };
  if (!pane.home.empty()) append(append, pane.home, Tr("主目录", "Home"), 0);
  append(append, "@roots", Tr("磁盘", "Drives"), 0);
  if (pane.loaded && pane.path != "@roots" && pane.path != pane.home &&
      std::none_of(rows.begin(), rows.end(), [&](const auto& row) { return std::string(row.path) == pane.path; }))
    append(append, pane.path, Name(pane.path), 0);
  ui::UpdateModelRows(*pane.tree, std::move(rows));
}
bool FileBrowserWindow::DirectoryReady(bool remote) const {
  const auto& pane = panes_[remote];
  const auto input = remote ? window_->get_remote_path() : window_->get_local_path();
  return pane.loaded && !pane.busy && !pane.operation_request && pane.error.empty() &&
      !pane.path.empty() && pane.path != "@roots" && std::string_view(input) == pane.path;
}
bool FileBrowserWindow::TransferReady() const {
  return window_->get_connected() && !operation_dialog_ && DirectoryReady(false) && DirectoryReady(true);
}
bool FileBrowserWindow::SessionConnected() const {
  // A peer can reconnect with the same ID between UI ticks. Its old window
  // must still close, even if the new connection is already usable.
  return !disconnected_ && transfers_.BrowserConnected(remote_) &&
      connection_generation_ == transfers_.browser().Generation(remote_);
}
void FileBrowserWindow::UpdateAvailability() {
  const bool ready = TransferReady();
  window_->set_transfer_ready(ready);
  window_->set_can_upload(ready && !panes_[0].selected.empty());
  window_->set_can_download(ready && !panes_[1].selected.empty());
  // All selected rows share one immutable list, so selecting a large folder
  // doesn't allocate a copy of the entire selection for every draggable row.
  for (int side = 0; side < 2; ++side)
    drag_selection_[side] = std::make_shared<const std::vector<std::string>>(
        panes_[side].selected.begin(), panes_[side].selected.end());
  // Callback bindings don't track C++ container mutations. Refresh the drag
  // payload only when its selection/directory state changes, never every tick.
  const int revision = window_->get_selection_revision();
  window_->set_selection_revision(revision == INT_MAX ? 0 : revision + 1);
}
void FileBrowserWindow::SelectSource(bool remote) {
  window_->set_source_remote(remote);
  if (!panes_[!remote].selected.empty()) {
    panes_[!remote].selected.clear(); UpdatePane(!remote);
  }
}
slint::DataTransfer FileBrowserWindow::MakeDragData(bool remote, const std::string& path) const {
  slint::DataTransfer result;
  if (!TransferReady()) return result;
  const auto& source = panes_[remote]; const auto& target = panes_[!remote];
  const auto found = std::find_if(source.entries.begin(), source.entries.end(),
      [&](const auto& entry) { return !entry.row.link && std::string(entry.row.path) == path; });
  if (found == source.entries.end()) return result;
  auto payload = std::make_shared<DragPayload>();
  payload->owner = drag_owner_; payload->epoch = drag_epoch_; payload->remote = remote;
  payload->source_request = source.request; payload->target_request = target.request;
  payload->source_directory = source.path; payload->target_directory = target.path;
  if (source.selected.count(path)) payload->paths = drag_selection_[remote];
  else payload->paths = std::make_shared<const std::vector<std::string>>(std::initializer_list<std::string>{path});
  // Opaque application data: a remote path must never masquerade as a local
  // file URL when the pointer leaves this window or enters another session.
  result.set_user_data(std::move(payload));
  return result;
}
std::shared_ptr<FileBrowserWindow::DragPayload> FileBrowserWindow::DropPayload(
    bool remote, const slint::DataTransfer& data) const {
  const auto value = data.user_data();
  const auto stored = std::any_cast<std::shared_ptr<DragPayload>>(&value);
  if (!stored || !*stored) return {};
  const auto& payload = *stored;
  if (payload->owner.lock() != drag_owner_ || payload->epoch != drag_epoch_ ||
      payload->consumed || payload->remote == remote || !payload->paths || payload->paths->empty() ||
      !TransferReady() || !SessionConnected()) return {};
  const auto& source = panes_[payload->remote]; const auto& target = panes_[remote];
  if (source.request != payload->source_request || target.request != payload->target_request ||
      source.path != payload->source_directory || target.path != payload->target_directory) return {};
  return payload;
}
void FileBrowserWindow::CancelDrag() {
  ++drag_epoch_;
  window_->set_drag_active(false); window_->set_drag_count(0);
  UpdateAvailability();
}
bool FileBrowserWindow::QueueTransfer(bool download, const std::vector<std::string>& paths,
                                      const std::string& destination) {
  if (paths.empty() || !DirectoryReady(!download) || destination != panes_[!download].path ||
      !SessionConnected() || operation_dialog_) return false;
  if (!transfers_.Copy(remote_, paths, destination, download)) return false;
  next_sync_ = {};
  window_->set_tasks_expanded(true);
  Notice(Tr("正在准备传输 → ", "Preparing transfer → ") + destination, false);
  panes_[download].selected.clear(); UpdatePane(download);
  return true;
}
void FileBrowserWindow::Transfer(bool download) {
  if (!TransferReady()) return;
  auto& source = panes_[download];
  const std::vector<std::string> paths(source.selected.begin(), source.selected.end());
  QueueTransfer(download, paths, panes_[!download].path);
}
void FileBrowserWindow::TransferEntry(bool remote, const std::string& path) {
  if (!TransferReady()) return;
  const auto& source = panes_[remote];
  const auto row = std::find_if(source.entries.begin(), source.entries.end(), [&](const auto& entry) {
    return !entry.row.link && std::string_view(entry.row.path) == path;
  });
  if (row == source.entries.end()) return;
  if (source.selected.contains(path)) Transfer(remote);
  else QueueTransfer(remote, {path}, panes_[!remote].path);
}
void FileBrowserWindow::OpenOperation(bool remote, Operation kind, const std::string& path) {
  if (operation_dialog_ || window_->get_drag_active() || !DirectoryReady(remote) || !SessionConnected()) return;
  const auto& pane = panes_[remote];
  EntryOperation action{kind, remote, pane.path, {}};
  std::string item_name;
  if (kind != Operation::NewFolder) {
    if (!path.empty() && (kind == Operation::Rename || !pane.selected.contains(path)))
      action.paths.push_back(path);
    else action.paths.assign(pane.selected.begin(), pane.selected.end());
    if (action.paths.empty() || (kind == Operation::Rename && action.paths.size() != 1)) return;
    if (action.paths.size() > kMaxRemoveEntries) { Notice(Error("too_many_remove_entries"), true); return; }
    if (action.paths.size() == 1) {
      const auto entry = std::find_if(pane.entries.begin(), pane.entries.end(), [&](const auto& item) {
        return !item.row.link && std::string_view(item.row.path) == action.paths.front();
      });
      if (entry == pane.entries.end()) return;
      item_name = std::string(entry->row.name);
    }
  }
  const bool removing = kind == Operation::Remove;
  std::string detail;
  if (removing) {
    const auto object = action.paths.size() == 1
        ? Tr("“", "\"") + item_name + Tr("”", "\"")
        : std::to_string(action.paths.size()) + Tr(" 项", " items");
    if (remote) detail = Tr("将删除远端", "Delete ") + object +
        Tr("。", " from the remote computer?");
    else detail = Tr("将删除本机", "Delete ") + object +
        Tr("。", " from this computer?");
  }
  operation_dialog_ = std::move(action);
  window_->set_operation_name(S(kind == Operation::Rename ? item_name : ""));
  window_->set_operation_detail(S(detail));
  window_->set_operation_delete(removing);
  window_->set_operation_title(S(removing ? Tr("确认删除", "Confirm deletion")
      : kind == Operation::Rename ? Tr("重命名", "Rename") : Tr("新建文件夹", "New folder")));
  window_->invoke_focus_operation();
  UpdateAvailability();
}
void FileBrowserWindow::SubmitOperation(const std::string& name) {
  if (!operation_dialog_ || (operation_dialog_->kind != Operation::Remove && name.empty())) return;
  auto action = std::move(*operation_dialog_);
  CancelOperation();
  if (!SessionConnected() || !DirectoryReady(action.remote) || panes_[action.remote].path != action.directory) {
    Notice(Error("directory_unavailable"), true);
    return;
  }
  auto& browser = transfers_.browser();
  auto& pane = panes_[action.remote];
  const bool local = !action.remote;
  switch (action.kind) {
    case Operation::NewFolder:
      pane.operation_request = browser.CreateDirectory(remote_, action.directory, name, local);
      break;
    case Operation::Rename:
      pane.operation_request = browser.RenameEntry(remote_, action.paths.front(), name, local);
      break;
    case Operation::Remove:
      pane.operation_request = browser.RemoveEntries(remote_, action.paths, local);
      break;
  }
  pane.operation = action.kind;
  UpdatePane(action.remote);
}
void FileBrowserWindow::CancelOperation() {
  if (!operation_dialog_) return;
  operation_dialog_.reset();
  window_->set_operation_title(S(""));
  window_->invoke_focus_browser();
  UpdateAvailability();
}
bool FileBrowserWindow::DropExternalText(bool remote, const slint::DataTransfer& data) {
  if (data.has_user_data()) return false;
  const auto text = data.plain_text();
  if (!text) return false;
  std::string_view remaining(*text);
  if (remaining.starts_with("\xEF\xBB\xBF")) remaining.remove_prefix(3);
  std::vector<std::string> paths;
  while (!remaining.empty()) {
    const auto newline = remaining.find('\n');
    auto line = remaining.substr(0, newline);
    if (line.ends_with('\r')) line.remove_suffix(1);
    auto path = DecodeDropPath(line);
    if (!path.empty()) paths.push_back(std::move(path));
    if (newline == std::string_view::npos) break;
    remaining.remove_prefix(newline + 1);
  }
  return DropExternalPaths(remote, paths);
}
bool FileBrowserWindow::DropExternalPaths(bool remote, const std::vector<std::string>& paths) {
  if (!SessionConnected() || operation_dialog_ || window_->get_drag_active() ||
      (remote && !DirectoryReady(true)) || (!remote && panes_[0].operation_request)) return false;
  std::vector<std::string> sources;
  for (const auto& text : paths) {
    if (text.empty() || text.find('\0') != std::string::npos) continue;
    std::filesystem::path path;
    try { path = PathFromUtf8(text); } catch (const std::exception&) { continue; }
    if (!path.is_absolute()) continue;
    std::error_code ec;
    const auto status = std::filesystem::status(path, ec);
    if (ec || (!std::filesystem::is_directory(status) && !std::filesystem::is_regular_file(status))) continue;
    if (remote) {
      sources.push_back(text);
      if (sources.size() > kMaxTransferTopLevelPaths) {
        Notice(Error("too_many_drop_paths"), true);
        return false;
      }
    } else {
      path = std::filesystem::canonical(path, ec);
      if (ec) continue;
      SelectSource(false);
      if (std::filesystem::is_directory(status)) Navigate(false, Utf8Path(path));
      else {
        Navigate(false, Utf8Path(path.parent_path()));
        panes_[0].select_after_list = Utf8Path(path.filename());
      }
      window_->invoke_focus_browser();
      return true;
    }
  }
  return remote && QueueTransfer(false, sources, panes_[1].path);
}
void FileBrowserWindow::Notice(const std::string& message, bool error) {
  window_->set_notice(S(message)); window_->set_notice_error(error);
  window_->invoke_show_notice();
}
std::string FileBrowserWindow::Error(const std::string& code) const {
  if (code == "timeout") return Tr("远端未响应，请确认两端已更新至支持文件浏览的版本后重试。", "Peer did not respond. Update both ends to a version that supports file browsing, then retry.");
  if (code == "disconnected") return Tr("连接已断开，请重新连接后打开文件管理器。", "Disconnected. Reconnect and reopen the file manager.");
  if (code == "browser_not_open") return Tr("请先在控制端打开本连接的文件管理器，再浏览控制端目录。", "Open this connection's file manager on the controller to enable browsing its folders.");
  if (code == "directory_unavailable") return Tr("无法打开目录，请检查路径和访问权限后刷新。", "Cannot open folder. Check the path and access permissions, then refresh.");
  if (code == "pagination_unsupported") return Tr("远端版本无法完整读取此目录，请更新远端后重试。", "Update the remote app to load every item in this folder.");
  if (code == "invalid_listing" || code == "listing_expired") return Tr("目录列表未能完整加载，请刷新重试。", "The folder listing could not be fully loaded. Refresh to retry.");
  if (code == "directory_not_writable") return Tr("目标目录不可写，请选择其他目录。", "Cannot write to the destination. Choose another folder.");
  if (code == "symbolic_link") return Tr("所选内容包含符号链接，请选择实际文件或目录。", "Selection contains a symbolic link. Select the original files or folders.");
  if (code == "too_many_files") return Tr("单次最多传输 100000 个文件与目录，请分批选择。", "Select at most 100000 files and folders per transfer.");
  if (code == "file_unreadable") return Tr("文件无法读取，可能已移动或无访问权限。", "Cannot read a file. It may have moved or access was denied.");
  if (code == "busy") return Tr("请求较多，请稍后重试。", "Too many pending requests. Try again shortly.");
  if (code == "already_finished") return Tr("任务已结束，无需取消。", "This transfer has already finished.");
  if (code == "invalid_name") return Tr("名称无效，请输入不含特殊符号且不以空格或句点结尾的名称。", "Enter a valid name without reserved characters or trailing spaces or periods.");
  if (code == "already_exists") return Tr("目标位置已有同名文件或文件夹。", "A file or folder with that name already exists.");
  if (code == "protected_path") return Tr("无法修改受保护的目录。", "This directory is protected.");
  if (code == "create_directory_failed") return Tr("无法新建文件夹，请检查目标目录权限。", "Cannot create the folder. Check the destination permissions.");
  if (code == "rename_failed") return Tr("无法重命名，项目可能已移动、被占用或无修改权限。", "Cannot rename the item. It may have moved, be in use, or be protected.");
  if (code == "remove_failed") return Tr("无法删除全部所选项。目录将刷新，请查看剩余项目。", "Some selected items could not be deleted. Refreshing the folder to show what remains.");
  if (code == "too_many_remove_entries") return Tr("每次最多删除 256 项，请减少选择。", "Select at most 256 items to delete at a time.");
  if (code == "too_many_drop_paths") return Tr("每次最多拖入 4096 项，请分批拖入。", "Drop at most 4096 items at a time.");
  if (code == "unsupported") return Tr("远端版本暂不支持此文件管理操作，请更新远端版本。", "The remote version does not support this file operation. Update the remote app.");
  return Tr("操作失败，请检查所选路径与文件权限后重试。", "Operation failed. Check the paths and file permissions, then retry.");
}
ui::BrowserTask FileBrowserWindow::TaskRow(const FileInfo& task) const {
  using Status = FileTransferManager::FileTransferState::FileTransferStatus;
  ui::BrowserTask row{};
  row.id = static_cast<int>(task.file_id); row.name = S(task.file_name); row.receiving = task.receiving;
  row.size = S(Size(task.file_size));
  row.active = task.status == Status::Queued || task.status == Status::Sending || task.status == Status::Receiving || task.status == Status::Cancelling;
  row.failed = task.status == Status::Failed;
  row.can_cancel = !task.batch && (task.status == Status::Queued || task.status == Status::Sending || task.status == Status::Receiving);
  row.progress = task.status == Status::Completed ? 1.f : task.file_size ? std::clamp(float(task.sent_bytes) / task.file_size, 0.f, 1.f) : 0.f;
  const auto detail = Tr("已传输 ", "Transferred ") + Size(task.sent_bytes) +
      (task.rate_bps ? "  ·  " + Size(task.rate_bps / 8) + "/s" : "");
  row.detail = S(detail);
  switch (task.status) {
    case Status::Queued: row.status = S(Tr("排队中", "Queued")); break;
    case Status::Sending: row.status = S(Tr("发送中 ", "Sending ") + std::to_string(int(row.progress * 100)) + "%"); break;
    case Status::Receiving: row.status = S(Tr("接收中 ", "Receiving ") + std::to_string(int(row.progress * 100)) + "%"); break;
    case Status::Completed: row.status = S(Tr("已完成", "Completed")); break;
    case Status::Failed: row.status = S(Tr("失败 · 请重试", "Failed · Retry")); break;
    case Status::Cancelling: row.status = S(Tr("正在取消", "Cancelling")); break;
    case Status::Cancelled: row.status = S(Tr("已取消", "Cancelled")); break;
  }
  if (task.batch) {
    const auto& batch = *task.batch;
    row.group = true;
    row.expanded = expanded_tasks_.count(task.file_id);
    std::string counts = std::to_string(batch.completed) + " / " +
        std::to_string(batch.files) + Tr(" 个文件", " files");
    if (batch.failed) counts += " · " + std::to_string(batch.failed) + Tr(" 个失败", " failed");
    if (batch.cancelled) counts += " · " + std::to_string(batch.cancelled) + Tr(" 个已取消", " cancelled");
    row.detail = S(counts + " · " + Size(task.sent_bytes) + " / " + Size(task.file_size));
    if (!batch.error.empty()) row.detail = S(std::string(row.detail) + " · " + Error(batch.error));
    if (task.status == Status::Queued) row.status = S(Tr("正在准备", "Preparing"));
  }
  row.child = task.parent_id != 0;
  return row;
}

void FileBrowserWindow::UpdateTasks(std::chrono::steady_clock::time_point now) {
  using Status = FileTransferManager::FileTransferState::FileTransferStatus;
  std::set<uint32_t> groups;
  for (auto& task : transfers_.TransferTasks(remote_)) {
    if (task.batch) groups.insert(task.file_id);
    if (!task.parent_id && (!task.receiving || task.notify_locally) && !history_.count(task.file_id))
      window_->set_tasks_expanded(true);
    if (task.status == Status::Completed && completed_.insert(task.file_id).second)
      refresh_at_ = now + std::chrono::milliseconds(500);
    history_.insert_or_assign(task.file_id, std::move(task));
  }
  std::erase_if(history_, [&](const auto& item) { return item.second.batch && !groups.count(item.first); });

  struct Selection {
    std::vector<const FileInfo*> priority, recent;
  };
  const auto active = [](const FileInfo& file) {
    return file.status == Status::Queued || file.status == Status::Sending ||
        file.status == Status::Receiving || file.status == Status::Cancelling;
  };
  const auto offer = [&](Selection& selection, const FileInfo& file, size_t limit) {
    auto& rows = active(file) || file.status == Status::Failed ? selection.priority : selection.recent;
    if (rows.size() < limit) rows.push_back(&file);
  };
  const auto fill = [](Selection& selection, size_t limit) {
    for (const auto* file : selection.recent) {
      if (selection.priority.size() == limit) break;
      selection.priority.push_back(file);
    }
  };

  Selection top;
  size_t count = 0, active_count = 0, failed = 0;
  for (auto it = history_.rbegin(); it != history_.rend(); ++it) {
    const auto& [id, task] = *it;
    if ((task.parent_id && groups.count(task.parent_id)) ||
        (task.receiving && !task.notify_locally) || dismissed_.count(id)) continue;
    ++count;
    active_count += active(task);
    failed += task.status == Status::Failed;
    offer(top, task, kMaxVisibleTaskRows);
  }
  fill(top, kMaxVisibleTaskRows);

  // 展开的组共用一份子行预算，多个大批次同时展开也不会生成大量控件。
  std::map<uint32_t, Selection> children;
  for (const auto* task : top.priority)
    if (task->batch && expanded_tasks_.count(task->file_id)) children.try_emplace(task->file_id);
  if (!children.empty()) {
    const auto limit = kMaxVisibleTaskRows / children.size();
    for (auto it = history_.rbegin(); it != history_.rend(); ++it) {
      const auto found = children.find(it->second.parent_id);
      if (found != children.end()) offer(found->second, it->second, limit);
    }
    for (auto& [_, child] : children) fill(child, limit);
  }

  std::vector<ui::BrowserTask> rows;
  rows.reserve(top.priority.size() + (children.empty() ? 0 : kMaxVisibleTaskRows));
  for (const auto* task : top.priority) {
    auto row = TaskRow(*task);
    row.child = false;
    rows.push_back(std::move(row));
    const auto child = children.find(task->file_id);
    if (child != children.end())
      for (const auto* file : child->second.priority) rows.push_back(TaskRow(*file));
  }
  const auto summary = std::to_string(count) + Tr(" 项", " items") +
      (active_count ? " · " + std::to_string(active_count) + Tr(" 项进行中", " active") : "") +
      (failed ? " · " + std::to_string(failed) + Tr(" 项失败", " failed") : "");
  window_->set_task_summary(S(summary));
  ui::UpdateModelRows(*tasks_, std::move(rows));
}

bool FileBrowserWindow::Tick() {
  using Status = FileTransferManager::FileTransferState::FileTransferStatus;
  // Connection lifetime is checked every UI tick, outside the throttled
  // directory/progress refresh. All native window operations stay on this thread.
  if (!SessionConnected()) {
    disconnected_ = true;
    show_pending_ = false;
    window_->set_connected(false);
    CancelOperation();
    CancelDrag();
    requests_.clear();
#if defined(_WIN32)
    windows_drop_.reset();
#endif
    window_->hide();
    return false;
  }
  ShowWhenReady();
  const auto now = std::chrono::steady_clock::now();
  if (now < next_sync_) return true;
  next_sync_ = now + std::chrono::milliseconds(150);
  for (auto& event : transfers_.browser().TakeEvents(remote_)) {
    if (!event.id) {
      const bool ok = event.result.value("ok", false);
      if (!ok || !window_->get_notice_error())
        Notice(ok ? event.result.value("message", "") == "cancelling"
                    ? Tr("正在取消传输…", "Cancelling transfer…")
                    : Tr("已加入传输队列", "Added to transfer queue")
                  : Error(event.result.value("error", "unknown")), !ok);
      if (ok) refresh_at_ = now + std::chrono::seconds(1);
      continue;
    }
    if (event.id == panes_[0].operation_request || event.id == panes_[1].operation_request) {
      const bool remote = event.id == panes_[1].operation_request;
      auto& pane = panes_[remote];
      pane.operation_request = 0;
      const bool ok = event.result.value("ok", false);
      const auto error = event.result.value("error", "");
      if (ok || (pane.operation == Operation::Remove && error != "unsupported")) {
        Navigate(remote, pane.path);
      } else UpdatePane(remote);
      if (ok) {
        if (pane.operation == Operation::NewFolder) Notice(Tr("已新建文件夹", "Folder created"), false);
        else if (pane.operation == Operation::Rename) Notice(Tr("已重命名", "Item renamed"), false);
        else Notice(Tr("已删除所选项", "Selected items deleted"), false);
      } else Notice(Error(error), true);
      continue;
    }
    const auto found = requests_.find(event.id);
    if (found == requests_.end()) continue;
    const auto request = found->second;
    auto& pane = panes_[request.remote];
    if (!request.tree && pane.request != event.id) continue;
    if (event.result.value("loading", false)) {
      if (!request.tree) {
        pane.loading = Tr("正在加载 ", "Loading ") + std::to_string(event.result.value("loaded", size_t{})) +
            " / " + std::to_string(event.result.value("total", size_t{})) + Tr(" 项…", " items…");
        if (request.remote) window_->set_remote_status(S(pane.loading));
        else window_->set_local_status(S(pane.loading));
      }
      continue;
    }
    requests_.erase(found);
    if (!request.tree) pane.busy = false;
    if (!event.result.value("ok", false)) {
      pane.error = Error(event.result.value("error", "unknown"));
      if (request.tree) pane.expanded.erase(request.path);
    } else {
      try {
        const auto path = event.result.at("path").get<std::string>();
        const auto& entries = event.result.at("entries");
        if (!entries.is_array()) throw std::runtime_error("invalid");
        std::vector<ui::BrowserEntry> rows;
        rows.reserve(entries.size());
        std::vector<Entry> sortable;
        if (!request.tree) sortable.reserve(entries.size());
        for (const auto& entry : entries) {
          ui::BrowserEntry row{};
          const auto name = entry.at("name").get<std::string>();
          if (name.empty() || name == "." || name == "..") continue;
          // Paths from a different operating system are opaque to this UI.
          row.name = S(name); row.path = S(path == "@roots" ? entry.at("path").get<std::string>() : Join(path, name));
          row.directory = entry.at("directory").get<bool>(); row.link = entry.value("link", false);
          const auto bytes = entry.at("size").get<uint64_t>();
          const auto timestamp = entry.at("modified").get<std::string>();
          row.size = S(Size(bytes));
          auto modified = timestamp.substr(0, 10);
          std::replace(modified.begin(), modified.end(), '-', '/');
          row.modified = S(modified);
          if (!request.tree) {
            Entry item{row, name, timestamp, bytes, std::nullopt};
            std::transform(item.name_key.begin(), item.name_key.end(), item.name_key.begin(),
                [](unsigned char c) { return std::tolower(c); });
            if (entry.contains("modified_ms") && entry["modified_ms"].is_number_integer())
              item.modified_ms = entry["modified_ms"].get<int64_t>();
            sortable.push_back(std::move(item));
          }
          rows.push_back(std::move(row));
        }
        pane.directories[path] = rows;
        if (!request.tree) {
          // A name filter belongs to the open folder. Preserve it on refresh,
          // but don't silently hide entries after navigating somewhere else.
          if (pane.path != path) pane.filter.clear();
          pane.path = path; pane.parent = event.result.at("parent").get<std::string>();
          if (request.path.empty()) pane.home = path;
          pane.entries = std::move(sortable); pane.error.clear(); pane.loaded = true;
          if (!pane.select_after_list.empty()) {
            const auto found_entry = std::find_if(pane.entries.begin(), pane.entries.end(), [&](const auto& entry) {
              return !entry.row.link && std::string_view(entry.row.name) == pane.select_after_list;
            });
            if (found_entry != pane.entries.end()) {
              pane.filter.clear();
              if (pane.select_after_list.starts_with('.')) pane.show_hidden = true;
              pane.selected.insert(std::string(found_entry->row.path));
            }
            pane.select_after_list.clear();
          }
          SortEntries(pane);
          pane.expanded.insert(path);
        }
      } catch (...) { pane.error = Error("unknown"); }
    }
    if (!request.tree) {
      if (request.remote) window_->set_remote_path(S(pane.path)); else window_->set_local_path(S(pane.path));
    }
    UpdatePane(request.remote); UpdateTree(request.remote);
  }
  UpdateTasks(now);
  if (!operation_dialog_ && !window_->get_drag_active() &&
      refresh_at_ != std::chrono::steady_clock::time_point{} && now >= refresh_at_) {
    refresh_at_ = {};
    for (int side = 0; side < 2; ++side)
      if (panes_[side].loaded && !panes_[side].busy && panes_[side].selected.empty() &&
          std::string(side ? window_->get_remote_path() : window_->get_local_path()) == panes_[side].path)
        Navigate(side, panes_[side].path);
  }
  const bool ready = TransferReady();
  if (window_->get_transfer_ready() != ready) UpdateAvailability();
  return true;
}

}  // namespace crossdesk
