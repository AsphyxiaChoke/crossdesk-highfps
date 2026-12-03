#ifndef CROSSDESK_WINDOWS_CURSOR_VISIBILITY_H
#define CROSSDESK_WINDOWS_CURSOR_VISIBILITY_H

#include <windows.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <vector>

#include "../windows_thread_dpi.h"

namespace crossdesk {

inline bool IsBlankWindowsCursor(HCURSOR cursor) {
  if (!cursor) return true;
  // 通用系统指针无需读取位图。缓存只在采样线程内使用，限制句柄复用的影响。
  static const HCURSOR system_cursors[] = {
      LoadCursor(nullptr, IDC_ARROW), LoadCursor(nullptr, IDC_IBEAM),
      LoadCursor(nullptr, IDC_WAIT), LoadCursor(nullptr, IDC_CROSS),
      LoadCursor(nullptr, IDC_UPARROW), LoadCursor(nullptr, IDC_SIZENWSE),
      LoadCursor(nullptr, IDC_SIZENESW), LoadCursor(nullptr, IDC_SIZEWE),
      LoadCursor(nullptr, IDC_SIZENS), LoadCursor(nullptr, IDC_SIZEALL),
      LoadCursor(nullptr, IDC_NO), LoadCursor(nullptr, IDC_HAND),
      LoadCursor(nullptr, IDC_APPSTARTING), LoadCursor(nullptr, IDC_HELP)};
  for (const auto standard : system_cursors)
    if (cursor == standard) return false;

  struct Sample {
    HCURSOR cursor = nullptr;
    std::chrono::steady_clock::time_point expires{};
    bool blank = false;
  };
  thread_local Sample previous;
  const auto now = std::chrono::steady_clock::now();
  if (previous.cursor == cursor && now < previous.expires) return previous.blank;

  const auto read = [](HCURSOR handle) {
    struct IconBitmaps {
      ICONINFO icon{};
      ~IconBitmaps() {
        if (icon.hbmColor) DeleteObject(icon.hbmColor);
        if (icon.hbmMask) DeleteObject(icon.hbmMask);
      }
    } bitmaps;
    if (!GetIconInfo(handle, &bitmaps.icon)) return false;
    struct ScreenDc {
      HDC dc = GetDC(nullptr);
      ~ScreenDc() { if (dc) ReleaseDC(nullptr, dc); }
    } screen;
    if (!screen.dc) return false;
    const auto pixels = [&](HBITMAP bitmap, BITMAP& dimensions) {
      std::vector<uint32_t> data;
      if (!bitmap || !GetObjectW(bitmap, sizeof(dimensions), &dimensions) ||
          dimensions.bmWidth <= 0 || dimensions.bmWidth > 256 ||
          dimensions.bmHeight <= 0 || dimensions.bmHeight > 512) return data;
      const auto height = static_cast<UINT>(dimensions.bmHeight);
      BITMAPINFO format{};
      format.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
      format.bmiHeader.biWidth = dimensions.bmWidth;
      format.bmiHeader.biHeight = -dimensions.bmHeight;
      format.bmiHeader.biPlanes = 1;
      format.bmiHeader.biBitCount = 32;
      format.bmiHeader.biCompression = BI_RGB;
      data.resize(static_cast<size_t>(dimensions.bmWidth) * height);
      if (GetDIBits(screen.dc, bitmap, 0, height, data.data(), &format,
                    DIB_RGB_COLORS) != static_cast<int>(height)) data.clear();
      return data;
    };

    BITMAP color_size{}, mask_size{};
    const auto mask = pixels(bitmaps.icon.hbmMask, mask_size);
    if (mask.empty()) return false;
    const auto white = [](uint32_t pixel) { return (pixel & 0x00ffffff) == 0x00ffffff; };
    const auto black = [](uint32_t pixel) { return (pixel & 0x00ffffff) == 0; };
    if (bitmaps.icon.hbmColor) {
      const auto color = pixels(bitmaps.icon.hbmColor, color_size);
      // 传统彩色指针也可能全为零 alpha，仍会按 AND 掩码绘制。
      return color_size.bmWidth == mask_size.bmWidth &&
             color_size.bmHeight == mask_size.bmHeight && color_size.bmHeight <= 256 &&
             !color.empty() &&
             std::all_of(color.begin(), color.end(), [](uint32_t pixel) { return pixel == 0; }) &&
             std::all_of(mask.begin(), mask.end(), white);
    }
    if (mask_size.bmHeight % 2 != 0) return false;
    const auto xor_begin = mask.begin() + static_cast<std::ptrdiff_t>(mask.size() / 2);
    return std::all_of(mask.begin(), xor_begin, white) &&
           std::all_of(xor_begin, mask.end(), black);
  };
  previous = {cursor, now + std::chrono::seconds(1), read(cursor)};
  return previous.blank;
}

struct HostClipCursorState {
  bool locked = false;
  bool confined = false;
};

inline HostClipCursorState ClassifyHostClipCursor(const RECT& clip, const RECT& desktop) {
  if (IsRectEmpty(&clip) || IsRectEmpty(&desktop) || EqualRect(&clip, &desktop) ||
      clip.left < desktop.left || clip.top < desktop.top ||
      clip.right > desktop.right || clip.bottom > desktop.bottom) return {};
  const bool locked = clip.right - clip.left <= 4 && clip.bottom - clip.top <= 4;
  return {locked, !locked};
}

inline HostClipCursorState QueryHostClipCursorState() {
  ScopedWindowsPhysicalCoordinates physical_coordinates;
  RECT clip{};
  if (!GetClipCursor(&clip)) return {};
  const LONG x = GetSystemMetrics(SM_XVIRTUALSCREEN);
  const LONG y = GetSystemMetrics(SM_YVIRTUALSCREEN);
  const RECT desktop{x, y, x + GetSystemMetrics(SM_CXVIRTUALSCREEN),
                     y + GetSystemMetrics(SM_CYVIRTUALSCREEN)};
  return ClassifyHostClipCursor(clip, desktop);
}

}  // namespace crossdesk

#endif
