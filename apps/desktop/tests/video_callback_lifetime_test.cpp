#ifdef _WIN32
#include <windows.h>
#include "../src/platform/windows/screen_capturer/wgc_native_frame.h"
#endif
#include <array>
#include <atomic>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

namespace {

bool IsRepoRoot(const std::filesystem::path& dir) {
  return !dir.empty() && std::filesystem::exists(dir / "xmake.lua") &&
         std::filesystem::exists(
             dir / "deps/submodules/minirtc/src/transport/ice_transport_controller.cpp");
}

std::filesystem::path ReadWorkspaceEnv() {
#ifdef _WIN32
  const DWORD needed = GetEnvironmentVariableW(L"GITHUB_WORKSPACE", nullptr, 0);
  if (needed == 0) return {};
  std::wstring value(needed, L'\0');
  const DWORD copied =
      GetEnvironmentVariableW(L"GITHUB_WORKSPACE", value.data(), needed);
  if (copied == 0 || copied >= needed) return {};
  value.resize(copied);
  return std::filesystem::path(value);
#else
  if (const char* workspace = std::getenv("GITHUB_WORKSPACE");
      workspace && *workspace) {
    return std::filesystem::path(workspace);
  }
  return {};
#endif
}

std::filesystem::path FindRepoRoot() {
  const auto workspace = ReadWorkspaceEnv();
  if (IsRepoRoot(workspace)) {
    return workspace;
  }
  std::filesystem::path current = std::filesystem::current_path();
  while (!current.empty()) {
    if (IsRepoRoot(current)) {
      return current;
    }
    const auto parent = current.parent_path();
    if (parent == current) {
      break;
    }
    current = parent;
  }
  return {};
}

std::string ReadFile(const std::filesystem::path& path) {
  std::ifstream file(path, std::ios::binary);
  if (!file) {
    return {};
  }

  std::ostringstream stream;
  stream << file.rdbuf();
  return stream.str();
}

std::string ExtractSection(const std::string& source, const std::string& begin,
                           const std::string& end) {
  const size_t begin_pos = source.find(begin);
  if (begin_pos == std::string::npos) {
    return {};
  }
  const size_t end_pos = source.find(end, begin_pos + begin.size());
  if (end_pos == std::string::npos) {
    return {};
  }
  return source.substr(begin_pos, end_pos - begin_pos);
}

bool ExpectContains(const char* name, const std::string& value,
                    const std::string& expected) {
  if (value.find(expected) != std::string::npos) {
    return true;
  }

  std::cerr << name << " missing expected text: " << expected << "\n";
  return false;
}

bool ExpectNotContains(const char* name, const std::string& value,
                       const std::string& unexpected) {
  if (value.find(unexpected) == std::string::npos) {
    return true;
  }

  std::cerr << name << " contains unsafe text: " << unexpected << "\n";
  return false;
}

}  // namespace

int main() {
  const std::filesystem::path repo_root = FindRepoRoot();
  if (repo_root.empty()) {
    std::cerr << "failed to locate repository root\n";
    return 1;
  }

  const std::string controller = ReadFile(
      repo_root /
      "deps/submodules/minirtc/src/transport/ice_transport_controller.cpp");
  const std::string destroy = ExtractSection(
      controller, "void IceTransportController::Destroy()",
      "uint32_t IceTransportController::AddVideoSendChannel");
  const std::string send_video = ExtractSection(
      controller, "int IceTransportController::SendVideo(",
      "void IceTransportController::MaybeDegradeResolutionOnEncodeTime");
  const std::string on_video_encoded = ExtractSection(
      controller, "int IceTransportController::OnVideoEncoded(",
      "int IceTransportController::SendAudio(");

  bool ok = true;
  ok &= ExpectContains("Destroy", destroy,
                       "std::unique_lock lock(stream_senders_mutex_);");
  ok &= ExpectContains("Destroy", destroy,
                       "senders.swap(stream_senders_);");
  ok &= ExpectContains("Destroy", destroy,
                       "codecs.push_back(std::move(context->codec));");
  ok &= ExpectContains("Destroy", destroy, "senders.clear();");
  ok &= ExpectContains("Destroy", destroy, "codecs.clear();");
  ok &= ExpectNotContains("Destroy", destroy,
                          "std::shared_lock lock(stream_senders_mutex_);");

  ok &= ExpectContains("SendVideo", send_video,
                       "std::weak_ptr<IceTransportController> weak_self");
  ok &= ExpectContains("SendVideo", send_video,
                       "std::weak_ptr<StreamContext> weak_context");
  ok &= ExpectContains(
      "SendVideo", send_video,
      "[weak_self, weak_context, channel_name, queue_delay_ms");
  ok &= ExpectContains("SendVideo", send_video,
                       "return self->OnVideoEncoded(");
  ok &= ExpectNotContains("SendVideo", send_video,
                          "[this, channel_name, context");

  ok &= ExpectContains("OnVideoEncoded", on_video_encoded,
                       "if (!is_running_.load())");
  ok &= ExpectContains("OnVideoEncoded", on_video_encoded,
                       "std::shared_lock lock(stream_senders_mutex_);");
  ok &= ExpectContains("OnVideoEncoded", on_video_encoded,
                       "it->second != context");

  const std::string wgc_header = ReadFile(
      repo_root /
      "apps/desktop/src/platform/windows/screen_capturer/screen_capturer_wgc.h");
  const std::string wgc_convert = ExtractSection(
      wgc_header, "WgcNativeFrame Convert(", "void ClearFrame() override;");
  const size_t clear_pos = wgc_convert.find("ClearFrame();");
  const size_t convert_pos = wgc_convert.find("converter_(");
  ok &= ExpectContains("ScreenCapturerWgc::Convert", wgc_convert,
                       "ClearFrame();");
  ok &= ExpectContains("ScreenCapturerWgc::Convert", wgc_convert,
                       "converter_(");
  if (clear_pos == std::string::npos || convert_pos == std::string::npos ||
      clear_pos >= convert_pos) {
    std::cerr << "ScreenCapturerWgc::Convert must call ClearFrame() before converter_()\n";
    ok = false;
  }

  const std::string dxgi_nv12_header = ReadFile(
      repo_root /
      "apps/desktop/src/platform/windows/screen_capturer/dxgi_nv12_frames.h");
  ok &= ExpectContains("DxgiNv12Frames", dxgi_nv12_header,
                       "static constexpr size_t kSlotCount = 4;");
  ok &= ExpectContains(
      "DxgiNv12Frames", dxgi_nv12_header,
      "std::array<Microsoft::WRL::ComPtr<DxgiNv12Frame>, kSlotCount> slots_;");

  const std::string wgc_session_impl = ReadFile(
      repo_root /
      "apps/desktop/src/platform/windows/screen_capturer/wgc_session_impl.cpp");
  const std::string wgc_repeat_branch =
      ExtractSection(wgc_session_impl, "if (!frame) {", "} else {");
  ok &= ExpectContains("WgcSessionImpl::Sample(!frame)", wgc_repeat_branch,
                       "RepeatFrame(id_);");
  ok &= ExpectNotContains("WgcSessionImpl::Sample(!frame)", wgc_repeat_branch,
                          "ClearFrame()");
  ok &= ExpectNotContains("WgcSessionImpl::Sample(!frame)", wgc_repeat_branch,
                          "Convert(");

#ifdef _WIN32
  // 模拟编码队列留帧：插件缓存先释放，卸载后仍可回读并释放最后一份引用。
  HMODULE plugin = LoadLibraryW(L"wgc_plugin.dll");
  if (!plugin || !GetProcAddress(plugin, "CrossDeskSetWgcNv12ConverterV1")) return 2;
  unsigned references = 1;
  MiniRtcNativeVideoFrame descriptor{};
  descriptor.type = MiniRtcNativeVideoFrameD3D11Nv12;
  descriptor.owner = &references;
  descriptor.retain = [](void* owner) { ++*static_cast<unsigned*>(owner); };
  descriptor.release = [](void* owner) { --*static_cast<unsigned*>(owner); };
  descriptor.copy_to_nv12 = [](void* owner, uint8_t*, size_t) {
    return *static_cast<unsigned*>(owner) == 1 ? 0 : -1;
  };
  crossdesk::WgcNativeFrame queued;
  {
    crossdesk::WgcNativeFrame converted(&descriptor);
    descriptor.retain(descriptor.owner);
    crossdesk::WgcNativeFrame repeat(converted.get());
    repeat->retain(repeat->owner);
    queued.reset(repeat.get());
  }
  if (!FreeLibrary(plugin) || references != 1 || queued->copy_to_nv12(queued->owner, nullptr, 0)) return 3;
  queued.reset();
  if (references) return 4;

  // 模拟 4 槽共享纹理池并发持有（detail_refresh + encoding + queued_frame + cached_native）：
  // 重复帧不清空 cached_native；新帧在 Convert() 前先释放 cached_native，4 槽池不耗尽。
  struct MockSlot {
    std::atomic<unsigned> refs{1};  // 1 表示仅池自身持有（空闲可复用）
    MiniRtcNativeVideoFrame desc{};
  };
  std::array<MockSlot, 4> pool;
  for (auto& slot : pool) {
    slot.desc.type = MiniRtcNativeVideoFrameD3D11Nv12;
    slot.desc.owner = &slot;
    slot.desc.retain = [](void* owner) {
      static_cast<MockSlot*>(owner)->refs.fetch_add(1, std::memory_order_relaxed);
    };
    slot.desc.release = [](void* owner) {
      static_cast<MockSlot*>(owner)->refs.fetch_sub(1, std::memory_order_acq_rel);
    };
  }
  const auto has_available = [&pool] {
    for (const auto& slot : pool) {
      if (slot.refs.load(std::memory_order_acquire) == 1) return true;
    }
    return false;
  };
  const auto acquire_slot = [&pool]() -> crossdesk::WgcNativeFrame {
    for (auto& slot : pool) {
      if (slot.refs.load(std::memory_order_acquire) == 1) {
        slot.refs.fetch_add(1, std::memory_order_relaxed);
        return crossdesk::WgcNativeFrame(&slot.desc);
      }
    }
    return {};
  };
  const auto retain_copy = [](const crossdesk::WgcNativeFrame& src) {
    src->retain(src->owner);
    return crossdesk::WgcNativeFrame(src.get());
  };

  crossdesk::WgcNativeFrame cached_native;
  const auto convert_with_pre_clear = [&]() -> crossdesk::WgcNativeFrame {
    cached_native.reset();
    return acquire_slot();
  };

  // 连续投递 4 帧，前 3 帧分别驻留在 detail_refresh / encoding / queued_frame。
  cached_native = convert_with_pre_clear();
  if (!cached_native) return 5;
  auto detail_refresh = retain_copy(cached_native);
  cached_native = convert_with_pre_clear();
  if (!cached_native) return 6;
  auto encoding = retain_copy(cached_native);
  cached_native = convert_with_pre_clear();
  if (!cached_native) return 7;
  auto queued_frame = retain_copy(cached_native);
  cached_native = convert_with_pre_clear();
  if (!cached_native) return 8;

  // 此时 4 个槽位全部 refs > 1：重复帧可继续复用 cached_native，
  // 若不先清空 cached_native 则池已满（has_available == false）。
  if (has_available() || !cached_native) return 9;
  const auto* repeated = cached_native.get();
  if (repeated != &pool[3].desc) return 10;

  // 第 5 帧到来时先释放 cached_native 再申请槽位：槽 3 归还并成功复用，无需回退 CPU。
  cached_native = convert_with_pre_clear();
  if (!cached_native || cached_native.get() != &pool[3].desc) return 11;

  cached_native.reset();
  queued_frame.reset();
  encoding.reset();
  detail_refresh.reset();
  for (const auto& slot : pool) {
    if (slot.refs.load(std::memory_order_acquire) != 1) return 12;
  }
#endif
  return ok ? 0 : 1;
}
