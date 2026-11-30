#include "clipboard.h"

#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <string>
#include <cstring>
#include <memory>
#include <type_traits>

#include "platform/clipboard_backend.h"
#include "rd_log.h"
#include "filesystem_utf8.h"

namespace crossdesk {
namespace {

using Microsoft::WRL::ComPtr;
using ClipboardMemory = std::unique_ptr<std::remove_pointer_t<HGLOBAL>, decltype(&GlobalFree)>;

constexpr size_t kMaxBitmapBytes = 128 * 1024 * 1024;

struct WicFactory {
  const HRESULT apartment = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  ComPtr<IWICImagingFactory> factory;

  WicFactory() {
    if (SUCCEEDED(apartment) || apartment == RPC_E_CHANGED_MODE) {
      const HRESULT created = CoCreateInstance(
          CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
          IID_PPV_ARGS(factory.GetAddressOf()));
      if (FAILED(created)) factory.Reset();
    }
  }

  ~WicFactory() {
    factory.Reset();
    if (SUCCEEDED(apartment)) CoUninitialize();
  }
};

struct ClipboardReader {
  const bool open = OpenClipboard(nullptr) != FALSE;
  ~ClipboardReader() { if (open) CloseClipboard(); }
};

UINT PngClipboardFormat() {
  static const UINT format = RegisterClipboardFormatW(L"PNG");
  return format;
}

ComPtr<IWICBitmapSource> DecodeBitmap(IWICImagingFactory* factory,
                                     const uint8_t* bytes, size_t size) {
  ComPtr<IStream> stream;
  stream.Attach(SHCreateMemStream(bytes, static_cast<UINT>(size)));
  ComPtr<IWICBitmapDecoder> decoder;
  ComPtr<IWICBitmapFrameDecode> frame;
  ComPtr<IWICBitmapSource> source;
  if (stream &&
      SUCCEEDED(factory->CreateDecoderFromStream(stream.Get(), nullptr,
          WICDecodeMetadataCacheOnDemand, decoder.GetAddressOf())) &&
      SUCCEEDED(decoder->GetFrame(0, frame.GetAddressOf()))) {
    source = frame;
  }
  return source;
}

bool BitmapSizeAllowed(UINT width, UINT height) {
  return width && height && width <= kMaxBitmapBytes / 4 / height;
}

ComPtr<IWICBitmapSource> ReadDib(IWICImagingFactory* factory, UINT format) {
  const auto memory = static_cast<HGLOBAL>(GetClipboardData(format));
  const size_t size = GlobalSize(memory);
  if (size < sizeof(BITMAPINFOHEADER) || size > kMaxBitmapBytes + 64 * 1024)
    return {};
  const auto* bytes = static_cast<const uint8_t*>(GlobalLock(memory));
  if (!bytes) return {};
  BITMAPINFOHEADER info{};
  std::memcpy(&info, bytes, sizeof(info));
  size_t masks = 0;
  if (info.biCompression == BI_BITFIELDS && info.biSize == sizeof(info))
    masks = 3 * sizeof(DWORD);
  const size_t palette = info.biClrUsed ? info.biClrUsed :
      (info.biBitCount && info.biBitCount <= 8 ? size_t{1} << info.biBitCount : 0);
  const uint64_t pixel_offset = static_cast<uint64_t>(info.biSize) + masks +
      static_cast<uint64_t>(palette) * sizeof(RGBQUAD);
  const auto height = static_cast<UINT>(info.biHeight < 0 ?
      -static_cast<int64_t>(info.biHeight) : info.biHeight);
  const auto width = info.biWidth > 0 ? static_cast<UINT>(info.biWidth) : 0;
  const uint64_t stride = (static_cast<uint64_t>(width) * info.biBitCount + 31) / 32 * 4;
  if (info.biSize < sizeof(info) || pixel_offset >= size ||
      !BitmapSizeAllowed(width, height) || !stride ||
      stride > (size - pixel_offset) / height ||
      (info.biCompression != BI_RGB && info.biCompression != BI_BITFIELDS)) {
    GlobalUnlock(memory);
    return {};
  }
  // WIC 使用 BMP 文件头定位像素，原有 DIB 头、掩码和调色板保持原样。
  BITMAPFILEHEADER file{};
  file.bfType = 0x4d42;
  file.bfSize = static_cast<DWORD>(sizeof(file) + size);
  file.bfOffBits = static_cast<DWORD>(sizeof(file) + pixel_offset);
  std::vector<uint8_t> bmp(file.bfSize);
  std::memcpy(bmp.data(), &file, sizeof(file));
  std::memcpy(bmp.data() + sizeof(file), bytes, size);
  GlobalUnlock(memory);
  return DecodeBitmap(factory, bmp.data(), bmp.size());
}

std::optional<std::vector<uint8_t>> EncodePng(IWICImagingFactory* factory,
                                             IWICBitmapSource* source) {
  UINT width = 0, height = 0;
  if (FAILED(source->GetSize(&width, &height)) || !BitmapSizeAllowed(width, height))
    return std::nullopt;

  ComPtr<IStream> stream;
  ComPtr<IWICBitmapEncoder> encoder;
  ComPtr<IWICBitmapFrameEncode> frame;
  ComPtr<IPropertyBag2> options;
  if (FAILED(CreateStreamOnHGlobal(nullptr, TRUE, stream.GetAddressOf())) ||
      FAILED(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, encoder.GetAddressOf())) ||
      FAILED(encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache)) ||
      FAILED(encoder->CreateNewFrame(frame.GetAddressOf(), options.GetAddressOf())) ||
      FAILED(frame->Initialize(options.Get())) ||
      FAILED(frame->WriteSource(source, nullptr)) || FAILED(frame->Commit()) ||
      FAILED(encoder->Commit())) return std::nullopt;

  STATSTG stat{};
  if (FAILED(stream->Stat(&stat, STATFLAG_NONAME)) ||
      stat.cbSize.QuadPart == 0 || stat.cbSize.QuadPart > kMaxClipboardImageBytes ||
      FAILED(stream->Seek(LARGE_INTEGER{}, STREAM_SEEK_SET, nullptr)))
    return std::nullopt;
  std::vector<uint8_t> png(static_cast<size_t>(stat.cbSize.QuadPart));
  ULONG read = 0;
  if (FAILED(stream->Read(png.data(), static_cast<ULONG>(png.size()), &read)) ||
      read != png.size()) return std::nullopt;
  return png;
}

HWND g_clipboard_window = nullptr;
constexpr const char* kClipboardWindowClass = "CrossDeskClipboardMonitor";

LRESULT CALLBACK ClipboardWindowProc(HWND window, UINT message, WPARAM wparam,
                                     LPARAM lparam) {
  if (message == WM_CLIPBOARDUPDATE) {
    platform::HandleClipboardChange();
    return 0;
  }
  return DefWindowProc(window, message, wparam, lparam);
}

}  // namespace

std::string Clipboard::GetText() {
  if (!OpenClipboard(nullptr)) {
    LOG_ERROR("Clipboard::GetText: failed to open clipboard");
    return {};
  }

  std::string result;
  HANDLE data = GetClipboardData(CF_UNICODETEXT);
  if (data) {
    const wchar_t* text = static_cast<const wchar_t*>(GlobalLock(data));
    if (text) {
      const int size =
          WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);
      if (size > 1) {
        result.resize(static_cast<size_t>(size));
        WideCharToMultiByte(CP_UTF8, 0, text, -1, result.data(), size,
                            nullptr, nullptr);
        result.resize(static_cast<size_t>(size - 1));
      }
      GlobalUnlock(data);
    }
  }
  CloseClipboard();
  return result;
}

bool Clipboard::SetText(const std::string& text) {
  if (!OpenClipboard(nullptr)) {
    LOG_ERROR("Clipboard::SetText: failed to open clipboard");
    return false;
  }
  if (!EmptyClipboard()) {
    LOG_ERROR("Clipboard::SetText: failed to empty clipboard");
    CloseClipboard();
    return false;
  }

  const int size =
      MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);
  HGLOBAL memory =
      size > 0 ? GlobalAlloc(GMEM_MOVEABLE, size * sizeof(wchar_t)) : nullptr;
  if (!memory) {
    LOG_ERROR("Clipboard::SetText: failed to allocate memory");
    CloseClipboard();
    return false;
  }

  wchar_t* output = static_cast<wchar_t*>(GlobalLock(memory));
  if (!output) {
    GlobalFree(memory);
    CloseClipboard();
    return false;
  }
  MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, output, size);
  GlobalUnlock(memory);
  if (!SetClipboardData(CF_UNICODETEXT, memory)) {
    GlobalFree(memory);
    CloseClipboard();
    return false;
  }
  CloseClipboard();
  return true;
}

bool Clipboard::HasText() {
  if (!OpenClipboard(nullptr)) return false;
  const bool result = IsClipboardFormatAvailable(CF_UNICODETEXT) ||
                      IsClipboardFormatAvailable(CF_TEXT);
  CloseClipboard();
  return result;
}

std::optional<std::vector<std::string>> Clipboard::GetFiles() {
  if (!IsClipboardFormatAvailable(CF_HDROP)) return std::vector<std::string>{};
  // Preserve file precedence when another process briefly holds the clipboard.
  if (!OpenClipboard(nullptr)) return std::nullopt;
  const auto drop = static_cast<HDROP>(GetClipboardData(CF_HDROP));
  std::vector<std::string> paths;
  const UINT count = drop ? DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0) : 0;
  if (count <= 128) for (UINT i = 0; i < count; ++i) {
    const UINT size = DragQueryFileW(drop, i, nullptr, 0);
    std::wstring path(size + 1, L'\0');
    if (!size || !DragQueryFileW(drop, i, path.data(), size + 1)) break;
    path.resize(size);
    const auto utf8 = std::filesystem::path(path).u8string();
    paths.emplace_back(utf8.begin(), utf8.end());
  }
  CloseClipboard();
  if (!count || paths.size() != count) return std::nullopt;
  return paths;
}

std::optional<std::vector<uint8_t>> Clipboard::GetImagePng() {
  const UINT png_format = PngClipboardFormat();
  if (IsClipboardFormatAvailable(CF_HDROP) ||
      (!(png_format && IsClipboardFormatAvailable(png_format)) &&
       !IsClipboardFormatAvailable(CF_DIBV5) && !IsClipboardFormatAvailable(CF_DIB) &&
       !IsClipboardFormatAvailable(CF_BITMAP))) return std::nullopt;

  ClipboardReader clipboard;
  if (!clipboard.open || IsClipboardFormatAvailable(CF_HDROP)) return std::nullopt;
  if (png_format) {
    const auto memory = static_cast<HGLOBAL>(GetClipboardData(png_format));
    const size_t size = GlobalSize(memory);
    if (size <= kMaxClipboardImageBytes) {
      const auto* data = static_cast<const uint8_t*>(GlobalLock(memory));
      if (data) {
        std::optional<std::vector<uint8_t>> png;
        if (IsClipboardPng(data, size)) png.emplace(data, data + size);
        GlobalUnlock(memory);
        if (png) return png;
      }
    }
  }

  WicFactory wic;
  if (!wic.factory) return std::nullopt;
  auto source = ReadDib(wic.factory.Get(), CF_DIBV5);
  if (!source) source = ReadDib(wic.factory.Get(), CF_DIB);
  if (!source) {
    const auto bitmap = static_cast<HBITMAP>(GetClipboardData(CF_BITMAP));
    ComPtr<IWICBitmap> copy;
    if (bitmap && SUCCEEDED(wic.factory->CreateBitmapFromHBITMAP(
        bitmap, nullptr, WICBitmapIgnoreAlpha, copy.GetAddressOf()))) source = copy;
  }
  return source ? EncodePng(wic.factory.Get(), source.Get()) : std::nullopt;
}

bool Clipboard::SetImagePng(const uint8_t* data, size_t size) {
  const UINT png_format = PngClipboardFormat();
  if (!png_format || !IsClipboardPng(data, size)) return false;
  WicFactory wic;
  if (!wic.factory) return false;
  const auto source = DecodeBitmap(wic.factory.Get(), data, size);
  UINT width = 0, height = 0;
  if (!source || FAILED(source->GetSize(&width, &height)) ||
      !BitmapSizeAllowed(width, height)) return false;

  ComPtr<IWICFormatConverter> converter;
  if (FAILED(wic.factory->CreateFormatConverter(converter.GetAddressOf())) ||
      FAILED(converter->Initialize(source.Get(), GUID_WICPixelFormat32bppBGRA,
          WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom))) return false;

  const UINT stride = width * 4;
  const UINT pixel_bytes = stride * height;
  ClipboardMemory dib(GlobalAlloc(GMEM_MOVEABLE, sizeof(BITMAPINFOHEADER) + pixel_bytes), GlobalFree);
  ClipboardMemory png(GlobalAlloc(GMEM_MOVEABLE, size), GlobalFree);
  if (!dib || !png) return false;

  auto* dib_header = static_cast<BITMAPINFOHEADER*>(GlobalLock(dib.get()));
  if (!dib_header) return false;
  *dib_header = BITMAPINFOHEADER{};
  dib_header->biSize = sizeof(BITMAPINFOHEADER);
  dib_header->biWidth = static_cast<LONG>(width);
  dib_header->biHeight = -static_cast<LONG>(height);
  dib_header->biPlanes = 1;
  dib_header->biBitCount = 32;
  dib_header->biCompression = BI_RGB;
  dib_header->biSizeImage = pixel_bytes;
  const HRESULT copied = converter->CopyPixels(nullptr, stride, pixel_bytes,
      reinterpret_cast<BYTE*>(dib_header + 1));
  GlobalUnlock(dib.get());
  if (FAILED(copied)) return false;

  void* png_data = GlobalLock(png.get());
  if (!png_data) return false;
  std::memcpy(png_data, data, size);
  GlobalUnlock(png.get());

  static HWND owner = CreateWindowExW(0, L"STATIC", L"CrossDesk image clipboard",
      0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, GetModuleHandleW(nullptr), nullptr);
  if (!owner || !OpenClipboard(owner)) return false;
  bool ok = false;
  if (EmptyClipboard() && SetClipboardData(CF_DIB, dib.get())) {
    (void)dib.release();
    if (SetClipboardData(png_format, png.get())) {
      (void)png.release();
      ok = true;
    } else {
      EmptyClipboard();
    }
  }
  CloseClipboard();
  return ok;
}

uint64_t Clipboard::ChangeCount() { return GetClipboardSequenceNumber(); }

bool Clipboard::SetFiles(const std::vector<std::string>& paths) {
  if (paths.empty()) return false;
  std::wstring list;
  for (const auto& path : paths) {
    const auto native = PathFromUtf8(path);
    if (!native.is_absolute()) return false;
    list.append(native.native()); list.push_back(L'\0');
  }
  list.push_back(L'\0');
  HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT,
                               sizeof(DROPFILES) + list.size() * sizeof(wchar_t));
  if (!memory) return false;
  auto* drop = static_cast<DROPFILES*>(GlobalLock(memory));
  if (!drop) { GlobalFree(memory); return false; }
  drop->pFiles = sizeof(DROPFILES); drop->fWide = TRUE;
  memcpy(reinterpret_cast<char*>(drop) + sizeof(DROPFILES), list.data(),
         list.size() * sizeof(wchar_t));
  GlobalUnlock(memory);
  // OpenClipboard(NULL) cannot own a clipboard after EmptyClipboard().
  static HWND owner = CreateWindowExW(0, L"STATIC", L"CrossDesk file clipboard",
      0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, GetModuleHandleW(nullptr), nullptr);
  if (!owner || !OpenClipboard(owner)) { GlobalFree(memory); return false; }
  const bool ok = EmptyClipboard() && SetClipboardData(CF_HDROP, memory);
  if (!ok) GlobalFree(memory);
  if (ok) {
    // Explorer must copy these temporary files, even if the source used Cut.
    HGLOBAL effect = GlobalAlloc(GMEM_MOVEABLE, sizeof(DWORD));
    if (effect) {
      auto* value = static_cast<DWORD*>(GlobalLock(effect));
      if (value) {
        *value = DROPEFFECT_COPY; GlobalUnlock(effect);
        if (!SetClipboardData(RegisterClipboardFormatW(L"Preferred DropEffect"), effect))
          GlobalFree(effect);
      } else GlobalFree(effect);
    }
  }
  CloseClipboard();
  return ok;
}

namespace platform {

void RunClipboardMonitor(int) {
  WNDCLASSA window_class = {};
  window_class.lpfnWndProc = ClipboardWindowProc;
  window_class.hInstance = GetModuleHandle(nullptr);
  window_class.lpszClassName = kClipboardWindowClass;
  RegisterClassA(&window_class);

  g_clipboard_window = CreateWindowA(
      kClipboardWindowClass, nullptr, 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr,
      nullptr, nullptr);
  if (!g_clipboard_window ||
      !AddClipboardFormatListener(g_clipboard_window)) {
    LOG_ERROR("Failed to initialize clipboard monitor window");
    if (g_clipboard_window) DestroyWindow(g_clipboard_window);
    g_clipboard_window = nullptr;
    return;
  }

  LOG_INFO("Clipboard event monitoring started (Windows)");
  MSG message = {};
  while (ClipboardMonitoring()) {
    const BOOL result = GetMessage(&message, nullptr, 0, 0);
    if (result == 0 || result == -1) break;
    TranslateMessage(&message);
    DispatchMessage(&message);
  }

  RemoveClipboardFormatListener(g_clipboard_window);
  DestroyWindow(g_clipboard_window);
  g_clipboard_window = nullptr;
  UnregisterClassA(kClipboardWindowClass, GetModuleHandle(nullptr));
}

void WakeClipboardMonitor() {
  if (g_clipboard_window) PostMessage(g_clipboard_window, WM_QUIT, 0, 0);
}

}  // namespace platform
}  // namespace crossdesk
