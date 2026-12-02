#include "window_taskbar.h"

#include <commctrl.h>
#include <dwmapi.h>
#include <propkey.h>
#include <propsys.h>
#include <propvarutil.h>
#include <shellapi.h>
#include <wrl/client.h>

namespace crossdesk {
namespace {

constexpr wchar_t kStreamAppId[] = L"CrossDesk.RemoteControl";
constexpr UINT_PTR kTaskbarSubclassId = 1;
constexpr DWORD kDwmwaUseImmersiveDarkMode = 20;
constexpr DWORD kDwmwaUseImmersiveDarkModeLegacy = 19;
constexpr DWORD kDwmwaCaptionColor = 35;
constexpr DWORD kDwmwaTextColor = 36;

void ApplyWindowsStreamDarkTitlebar(HWND window) {
  const BOOL dark = TRUE;
  if (FAILED(DwmSetWindowAttribute(window, kDwmwaUseImmersiveDarkMode, &dark,
                                   sizeof(dark)))) {
    DwmSetWindowAttribute(window, kDwmwaUseImmersiveDarkModeLegacy, &dark,
                          sizeof(dark));
  }
  // Match UU dark stream theme (#111520 caption, #e2e8f0 text) on Win11+;
  // ignored safely on Windows 10.
  const COLORREF caption_color = RGB(17, 21, 32);
  const COLORREF text_color = RGB(226, 232, 240);
  DwmSetWindowAttribute(window, kDwmwaCaptionColor, &caption_color,
                        sizeof(caption_color));
  DwmSetWindowAttribute(window, kDwmwaTextColor, &text_color,
                        sizeof(text_color));
}

void ClearTaskbarProperties(IPropertyStore* properties) {
  const PROPVARIANT empty{};
  properties->SetValue(PKEY_AppUserModel_ID, empty);
  properties->SetValue(PKEY_AppUserModel_PreventPinning, empty);
}

LRESULT CALLBACK TaskbarSubclassProc(HWND window, UINT message, WPARAM wparam,
                                     LPARAM lparam, UINT_PTR subclass_id,
                                     DWORD_PTR reference_data) {
  auto* properties = reinterpret_cast<IPropertyStore*>(reference_data);
  if (message == WM_DESTROY) {
    // Window property stores require explicit clearing before destruction.
    ClearTaskbarProperties(properties);
  }
  if (message == WM_NCDESTROY) {
    RemoveWindowSubclass(window, TaskbarSubclassProc, subclass_id);
    properties->Release();
  }
  return DefSubclassProc(window, message, wparam, lparam);
}

}  // namespace

bool ConfigureWindowsStreamTaskbar(HWND window) {
  if (!window || !IsWindow(window)) return false;
  DWORD_PTR existing = 0;
  if (GetWindowSubclass(window, TaskbarSubclassProc, kTaskbarSubclassId,
                        &existing)) {
    return true;
  }
  ApplyWindowsStreamDarkTitlebar(window);

  Microsoft::WRL::ComPtr<IPropertyStore> properties;
  if (FAILED(SHGetPropertyStoreForWindow(window, IID_PPV_ARGS(&properties)))) {
    return false;
  }
  if (!SetWindowSubclass(window, TaskbarSubclassProc, kTaskbarSubclassId,
                         reinterpret_cast<DWORD_PTR>(properties.Get()))) {
    return false;
  }

  // A live session cannot be recreated by launching the executable. Keep
  // pinning on the main application's button instead of creating a shortcut
  // that claims to reopen a remote session but only opens the connection page.
  PROPVARIANT prevent_pinning{};
  InitPropVariantFromBoolean(TRUE, &prevent_pinning);
  HRESULT result = properties->SetValue(PKEY_AppUserModel_PreventPinning,
                                        prevent_pinning);
  PROPVARIANT app_id{};
  if (SUCCEEDED(result)) result = InitPropVariantFromString(kStreamAppId, &app_id);
  if (SUCCEEDED(result)) result = properties->SetValue(PKEY_AppUserModel_ID, app_id);
  PropVariantClear(&app_id);
  if (FAILED(result)) {
    ClearTaskbarProperties(properties.Get());
    RemoveWindowSubclass(window, TaskbarSubclassProc, kTaskbarSubclassId);
    return false;
  }
  // SetValue applies immediately; this store does not require Commit(). The
  // subclass retains the store until this HWND is destroyed, even if Slint
  // later creates a new native window for the same component.
  properties.Detach();
  return true;
}

}  // namespace crossdesk
