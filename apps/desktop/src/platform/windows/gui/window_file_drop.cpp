#include "window_file_drop.h"

#include <ole2.h>
#include <shellapi.h>
#include <wrl/client.h>
#include <wrl/implements.h>

#include <algorithm>
#include <filesystem>
#include <system_error>
#include <utility>

namespace crossdesk {
namespace {

constexpr size_t kMaxDroppedFiles = 64;

std::string PathToUtf8(const std::filesystem::path& path) {
  const auto utf8 = path.u8string();
  return std::string(reinterpret_cast<const char*>(utf8.data()), utf8.size());
}

FORMATETC DropFileFormat() {
  return {CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL};
}

int QueryDroppedItemCount(IDataObject* data) {
  if (!data) return 0;
  auto format = DropFileFormat();
  STGMEDIUM storage{};
  if (FAILED(data->GetData(&format, &storage))) return 0;
  const std::unique_ptr<STGMEDIUM, decltype(&ReleaseStgMedium)> medium(
      &storage, &ReleaseStgMedium);
  if (storage.tymed != TYMED_HGLOBAL || !storage.hGlobal) return 0;
  const auto drop = reinterpret_cast<HDROP>(storage.hGlobal);
  return static_cast<int>(DragQueryFileW(drop, UINT_MAX, nullptr, 0));
}

void CollectRegularFiles(const std::filesystem::path& entry,
                         std::vector<std::string>& out) {
  if (out.size() >= kMaxDroppedFiles) return;
  std::error_code ec;
  if (std::filesystem::is_regular_file(entry, ec)) {
    out.push_back(PathToUtf8(entry));
    return;
  }
  if (!std::filesystem::is_directory(entry, ec)) return;
  auto options = std::filesystem::directory_options::skip_permission_denied;
  for (std::filesystem::recursive_directory_iterator it(entry, options, ec), end;
       !ec && it != end && out.size() < kMaxDroppedFiles; it.increment(ec)) {
    std::error_code item_ec;
    if (it->is_regular_file(item_ec)) {
      out.push_back(PathToUtf8(it->path()));
    }
  }
}

class StreamDropTarget final
    : public Microsoft::WRL::RuntimeClass<
          Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
          IDropTarget> {
 public:
  StreamDropTarget(WindowsFileDropTarget::CanAcceptCallback can_accept,
                   WindowsFileDropTarget::HoverCallback on_hover,
                   WindowsFileDropTarget::DropCallback on_drop)
      : can_accept_(std::move(can_accept)),
        on_hover_(std::move(on_hover)),
        on_drop_(std::move(on_drop)) {}

  void Invalidate() {
    SetHover(false, 0);
    alive_ = false;
    can_accept_ = {};
    on_hover_ = {};
    on_drop_ = {};
  }

  HRESULT STDMETHODCALLTYPE DragEnter(IDataObject* data, DWORD, POINTL,
                                      DWORD* effect) override {
    if (!effect) return E_POINTER;
    auto format = DropFileFormat();
    has_files_ = alive_ && data && data->QueryGetData(&format) == S_OK;
    drag_count_ = has_files_ ? QueryDroppedItemCount(data) : 0;
    const bool accept = CanAcceptNow();
    *effect = accept ? (*effect & DROPEFFECT_COPY) : DROPEFFECT_NONE;
    SetHover(accept, drag_count_);
    return S_OK;
  }

  HRESULT STDMETHODCALLTYPE DragOver(DWORD, POINTL, DWORD* effect) override {
    if (!effect) return E_POINTER;
    const bool accept = CanAcceptNow();
    *effect = accept ? (*effect & DROPEFFECT_COPY) : DROPEFFECT_NONE;
    SetHover(accept, drag_count_);
    return S_OK;
  }

  HRESULT STDMETHODCALLTYPE DragLeave() override {
    has_files_ = false;
    drag_count_ = 0;
    SetHover(false, 0);
    return S_OK;
  }

  HRESULT STDMETHODCALLTYPE Drop(IDataObject* data, DWORD, POINTL,
                                 DWORD* effect) override {
    if (!effect) return E_POINTER;
    const bool copy_allowed = (*effect & DROPEFFECT_COPY) != 0;
    *effect = DROPEFFECT_NONE;
    const bool accept = copy_allowed && CanAcceptNow() && data;
    has_files_ = false;
    drag_count_ = 0;
    SetHover(false, 0);
    if (!accept) return S_OK;
    try {
      auto format = DropFileFormat();
      STGMEDIUM storage{};
      if (FAILED(data->GetData(&format, &storage))) return S_OK;
      const std::unique_ptr<STGMEDIUM, decltype(&ReleaseStgMedium)> medium(
          &storage, &ReleaseStgMedium);
      if (storage.tymed != TYMED_HGLOBAL || !storage.hGlobal) return S_OK;
      const auto drop = reinterpret_cast<HDROP>(storage.hGlobal);
      const UINT count = DragQueryFileW(drop, UINT_MAX, nullptr, 0);
      std::vector<std::string> files;
      files.reserve((std::min)(static_cast<size_t>(count), kMaxDroppedFiles));
      for (UINT i = 0; i < count && files.size() < kMaxDroppedFiles; ++i) {
        const UINT length = DragQueryFileW(drop, i, nullptr, 0);
        if (!length) continue;
        std::wstring filename(static_cast<size_t>(length) + 1, L'\0');
        if (!DragQueryFileW(drop, i, filename.data(), length + 1)) continue;
        filename.resize(length);
        CollectRegularFiles(std::filesystem::path(filename), files);
      }
      if (!files.empty() && alive_ && on_drop_) {
        on_drop_(std::move(files));
        *effect = DROPEFFECT_COPY;
      }
    } catch (const std::exception&) {
      return E_FAIL;
    }
    return S_OK;
  }

 private:
  bool CanAcceptNow() const {
    return alive_ && has_files_ && (!can_accept_ || can_accept_());
  }

  void SetHover(bool active, int count) {
    if (hover_active_ == active && hover_count_ == count) return;
    hover_active_ = active;
    hover_count_ = count;
    if (alive_ && on_hover_) on_hover_(active, count);
  }

  bool alive_ = true;
  bool has_files_ = false;
  bool hover_active_ = false;
  int drag_count_ = 0;
  int hover_count_ = 0;
  WindowsFileDropTarget::CanAcceptCallback can_accept_;
  WindowsFileDropTarget::HoverCallback on_hover_;
  WindowsFileDropTarget::DropCallback on_drop_;
};

}  // namespace

struct WindowsFileDropTarget::Impl {
  HWND window = nullptr;
  Microsoft::WRL::ComPtr<StreamDropTarget> target;
  bool ole_initialized = false;
  bool registered = false;

  ~Impl() { Reset(); }

  void Reset() {
    if (target) target->Invalidate();
    if (registered && window && IsWindow(window)) {
      RevokeDragDrop(window);
    }
    registered = false;
    window = nullptr;
    target.Reset();
    if (ole_initialized) {
      OleUninitialize();
      ole_initialized = false;
    }
  }
};

WindowsFileDropTarget::WindowsFileDropTarget() = default;
WindowsFileDropTarget::~WindowsFileDropTarget() = default;

bool WindowsFileDropTarget::Attach(HWND window, CanAcceptCallback can_accept,
                                   HoverCallback on_hover,
                                   DropCallback on_drop) {
  if (!window || !IsWindow(window)) return false;
  if (impl_ && impl_->registered && impl_->window == window) return true;
  Detach();
  auto impl = std::make_unique<Impl>();
  const HRESULT ole = OleInitialize(nullptr);
  if (FAILED(ole)) return false;
  impl->ole_initialized = true;
  impl->window = window;
  impl->target = Microsoft::WRL::Make<StreamDropTarget>(
      std::move(can_accept), std::move(on_hover), std::move(on_drop));
  if (!impl->target) return false;
  HRESULT result = RegisterDragDrop(window, impl->target.Get());
  if (result == DRAGDROP_E_ALREADYREGISTERED &&
      SUCCEEDED(RevokeDragDrop(window))) {
    result = RegisterDragDrop(window, impl->target.Get());
  }
  if (FAILED(result)) return false;
  impl->registered = true;
  impl_ = std::move(impl);
  return true;
}

void WindowsFileDropTarget::Detach() {
  if (impl_) impl_->Reset();
  impl_.reset();
}

}  // namespace crossdesk
