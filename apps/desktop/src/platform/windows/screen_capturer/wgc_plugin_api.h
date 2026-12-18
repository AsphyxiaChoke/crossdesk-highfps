/*
 * @Author: DI JUNKUN
 * @Date: 2026-03-20
 * Copyright (c) 2026 by DI JUNKUN, All Rights Reserved.
 */

#ifndef _WGC_PLUGIN_API_H_
#define _WGC_PLUGIN_API_H_

#include "screen_capturer.h"

namespace crossdesk {
class ScreenCapturer;
}

#if defined(_WIN32) && defined(CROSSDESK_WGC_PLUGIN_BUILD)
#define CROSSDESK_WGC_PLUGIN_API __declspec(dllexport)
#else
#define CROSSDESK_WGC_PLUGIN_API
#endif

struct ID3D11Texture2D;
extern "C" {
// 纹理仅在同步调用期间有效。成功时将一份由 EXE 管理的引用交给插件。
using CrossDeskWgcNv12ConverterV1 = const MiniRtcNativeVideoFrame* (*)(
    void* context, int monitor, ID3D11Texture2D* texture);
CROSSDESK_WGC_PLUGIN_API int CrossDeskSetWgcNv12ConverterV1(
    crossdesk::ScreenCapturer* capturer, CrossDeskWgcNv12ConverterV1 converter, void* context);
using CrossDeskWgcReadFrameRate = int (*)(const void* context);
CROSSDESK_WGC_PLUGIN_API crossdesk::ScreenCapturer*
CrossDeskCreateWgcCapturer();
CROSSDESK_WGC_PLUGIN_API void CrossDeskDestroyWgcCapturer(
    crossdesk::ScreenCapturer* capturer);
// Optional extensions; they do not change ScreenCapturer's virtual ABI.
CROSSDESK_WGC_PLUGIN_API crossdesk::ScreenCapturer*
CrossDeskCreateWgcCapturerWithFrameRate(CrossDeskWgcReadFrameRate read_rate,
                                        const void* context);
CROSSDESK_WGC_PLUGIN_API int CrossDeskSetWgcCursorCapture(
    crossdesk::ScreenCapturer* capturer, bool enabled);
CROSSDESK_WGC_PLUGIN_API bool CrossDeskWgcFrameCapturesCursor();
CROSSDESK_WGC_PLUGIN_API bool CrossDeskWgcFrameIsRepeat();
CROSSDESK_WGC_PLUGIN_API void CrossDeskSetWgcPointerRefresh(
    crossdesk::ScreenCapturer* capturer, bool enabled);
}

#endif
