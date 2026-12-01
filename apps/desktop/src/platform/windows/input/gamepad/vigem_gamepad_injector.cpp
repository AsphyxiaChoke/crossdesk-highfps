#include "vigem_gamepad_injector.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <vector>

#include "rd_log.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <setupapi.h>
#include <winioctl.h>

#include <initguid.h>

namespace crossdesk {
namespace {

DEFINE_GUID(kVigemBusInterfaceGuid, 0x96e42b22, 0xf5e9, 0x42f8, 0xb0, 0x43,
            0xed, 0x0f, 0x93, 0x2f, 0x01, 0x4f);

constexpr ULONG kVigemCommonVersion = 0x0001;
constexpr ULONG kVigemIoctlBase = 0x801;
constexpr ULONG kFileDeviceBusEnum = FILE_DEVICE_BUS_EXTENDER;

#define CROSSDESK_BUSENUM_W_IOCTL(index) \
  CTL_CODE(kFileDeviceBusEnum, index, METHOD_BUFFERED, FILE_WRITE_DATA)
#define CROSSDESK_VIGEM_PLUGIN_TARGET \
  CROSSDESK_BUSENUM_W_IOCTL(kVigemIoctlBase + 0x000)
#define CROSSDESK_VIGEM_UNPLUG_TARGET \
  CROSSDESK_BUSENUM_W_IOCTL(kVigemIoctlBase + 0x001)
#define CROSSDESK_VIGEM_CHECK_VERSION \
  CROSSDESK_BUSENUM_W_IOCTL(kVigemIoctlBase + 0x002)
#define CROSSDESK_XUSB_SUBMIT_REPORT \
  CROSSDESK_BUSENUM_W_IOCTL(kVigemIoctlBase + 0x201)

enum VigemTargetType : ULONG { kXbox360Wired = 0 };

struct VigemPluginTarget {
  ULONG size;
  ULONG serial_number;
  ULONG target_type;
  USHORT vendor_id;
  USHORT product_id;
};

struct VigemUnplugTarget {
  ULONG size;
  ULONG serial_number;
};

struct VigemCheckVersion {
  ULONG size;
  ULONG version;
};

struct XusbReport {
  USHORT buttons;
  UCHAR left_trigger;
  UCHAR right_trigger;
  SHORT left_x;
  SHORT left_y;
  SHORT right_x;
  SHORT right_y;
};

struct XusbSubmitReport {
  ULONG size;
  ULONG serial_number;
  XusbReport report;
};

static_assert(sizeof(VigemPluginTarget) == 16,
              "ViGEm plugin payload layout changed");
static_assert(sizeof(VigemUnplugTarget) == 8,
              "ViGEm unplug payload layout changed");
static_assert(sizeof(VigemCheckVersion) == 8,
              "ViGEm version payload layout changed");
static_assert(sizeof(XusbReport) == 12,
              "XUSB report layout changed");
static_assert(sizeof(XusbSubmitReport) == 20,
              "ViGEm XUSB payload layout changed");

HANDLE OpenVigemBus() {
  HDEVINFO device_info = SetupDiGetClassDevsW(
      &kVigemBusInterfaceGuid, nullptr, nullptr,
      DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
  if (device_info == INVALID_HANDLE_VALUE) return INVALID_HANDLE_VALUE;

  HANDLE result = INVALID_HANDLE_VALUE;
  SP_DEVICE_INTERFACE_DATA interface_data{};
  interface_data.cbSize = sizeof(interface_data);
  for (DWORD index = 0;
       SetupDiEnumDeviceInterfaces(device_info, nullptr,
                                   &kVigemBusInterfaceGuid, index,
                                   &interface_data);
       ++index) {
    DWORD required = 0;
    SetupDiGetDeviceInterfaceDetailW(device_info, &interface_data, nullptr, 0,
                                     &required, nullptr);
    if (required == 0) continue;
    std::vector<uint8_t> buffer(required);
    auto* detail =
        reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(buffer.data());
    detail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);
    if (!SetupDiGetDeviceInterfaceDetailW(
            device_info, &interface_data, detail, required, nullptr, nullptr)) {
      continue;
    }
    result = CreateFileW(detail->DevicePath, GENERIC_READ | GENERIC_WRITE,
                         FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                         OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (result != INVALID_HANDLE_VALUE) break;
  }
  SetupDiDestroyDeviceInfoList(device_info);
  return result;
}

}  // namespace
#endif

struct VigemGamepadInjector::Impl {
#ifdef _WIN32
  HANDLE bus = INVALID_HANDLE_VALUE;
  bool unsupported_logged = false;
#endif
};

VigemGamepadInjector::VigemGamepadInjector() : impl_(new Impl()) {}

VigemGamepadInjector::~VigemGamepadInjector() {
  UnplugAll();
#ifdef _WIN32
  if (impl_->bus != INVALID_HANDLE_VALUE) CloseHandle(impl_->bus);
#endif
}

#ifdef _WIN32
bool VigemGamepadInjector::EnsureBus() {
  if (impl_->bus != INVALID_HANDLE_VALUE) return true;
  impl_->bus = OpenVigemBus();
  if (impl_->bus == INVALID_HANDLE_VALUE) {
    if (!impl_->unsupported_logged) {
      impl_->unsupported_logged = true;
      LOG_DEBUG("ViGEmBus is unavailable; virtual gamepad injection disabled");
    }
    return false;
  }
  VigemCheckVersion request{sizeof(request), kVigemCommonVersion};
  DWORD transferred = 0;
  if (!DeviceIoControl(impl_->bus, CROSSDESK_VIGEM_CHECK_VERSION, &request,
                       sizeof(request), nullptr, 0, &transferred, nullptr)) {
    CloseHandle(impl_->bus);
    impl_->bus = INVALID_HANDLE_VALUE;
    if (!impl_->unsupported_logged) {
      impl_->unsupported_logged = true;
      LOG_DEBUG("ViGEmBus version check failed; virtual gamepad injection disabled");
    }
    return false;
  }
  return true;
}

bool VigemGamepadInjector::Plug(uint8_t serial) {
  VigemPluginTarget request{sizeof(request), serial, kXbox360Wired, 0, 0};
  DWORD transferred = 0;
  return DeviceIoControl(impl_->bus, CROSSDESK_VIGEM_PLUGIN_TARGET, &request,
                         sizeof(request), nullptr, 0, &transferred, nullptr) !=
         FALSE;
}

void VigemGamepadInjector::Unplug(uint8_t serial) {
  VigemUnplugTarget request{sizeof(request), serial};
  DWORD transferred = 0;
  DeviceIoControl(impl_->bus, CROSSDESK_VIGEM_UNPLUG_TARGET, &request,
                  sizeof(request), nullptr, 0, &transferred, nullptr);
}
#endif

bool VigemGamepadInjector::IsDriverAvailable() {
#ifdef _WIN32
  std::lock_guard lock(mutex_);
  return EnsureBus();
#else
  return false;
#endif
}

bool VigemGamepadInjector::Submit(uint64_t controller_id,
                                  uint8_t gamepad_index,
                                  const GamepadState& state) {
  if (gamepad_index > 3 || state.index != gamepad_index) return false;
#ifdef _WIN32
  std::lock_guard lock(mutex_);
  if (!EnsureBus()) return false;
  const SlotKey key{controller_id, gamepad_index};
  auto slot = slots_.find(key);
  if (!state.connected) {
    if (slot != slots_.end()) {
      Unplug(slot->second);
      slots_.erase(slot);
    }
    return true;
  }
  uint8_t serial = 0;
  bool newly_plugged = false;
  if (slot != slots_.end()) {
    serial = slot->second;
  } else {
    for (uint8_t candidate = 1; candidate <= 4; ++candidate) {
      const bool occupied = std::any_of(
          slots_.begin(), slots_.end(),
          [candidate](const auto& entry) { return entry.second == candidate; });
      if (!occupied) {
        serial = candidate;
        break;
      }
    }
    if (serial == 0 || !Plug(serial)) return false;
    slots_.emplace(key, serial);
    newly_plugged = true;
  }
  XusbSubmitReport request{};
  request.size = sizeof(request);
  request.serial_number = serial;
  request.report.buttons = state.buttons;
  request.report.left_trigger = state.left_trigger;
  request.report.right_trigger = state.right_trigger;
  request.report.left_x = state.left_x;
  request.report.left_y = state.left_y;
  request.report.right_x = state.right_x;
  request.report.right_y = state.right_y;
  DWORD transferred = 0;
  const bool submitted = DeviceIoControl(
                             impl_->bus, CROSSDESK_XUSB_SUBMIT_REPORT, &request,
                             sizeof(request), nullptr, 0, &transferred, nullptr) !=
                         FALSE;
  if (!submitted && newly_plugged) {
    Unplug(serial);
    slots_.erase(key);
  }
  return submitted;
#else
  (void)controller_id;
  return false;
#endif
}

void VigemGamepadInjector::UnplugController(uint64_t controller_id) {
#ifdef _WIN32
  std::lock_guard lock(mutex_);
  for (auto it = slots_.begin(); it != slots_.end();) {
    if (it->first.first != controller_id) {
      ++it;
      continue;
    }
    if (impl_->bus != INVALID_HANDLE_VALUE) Unplug(it->second);
    it = slots_.erase(it);
  }
#else
  std::lock_guard lock(mutex_);
  for (auto it = slots_.begin(); it != slots_.end();) {
    if (it->first.first == controller_id)
      it = slots_.erase(it);
    else
      ++it;
  }
#endif
}

void VigemGamepadInjector::UnplugAll() {
#ifdef _WIN32
  {
    std::lock_guard lock(mutex_);
    if (impl_->bus != INVALID_HANDLE_VALUE) {
      for (const auto& entry : slots_) Unplug(entry.second);
    }
    slots_.clear();
  }
#else
  std::lock_guard lock(mutex_);
  slots_.clear();
#endif
}

}  // namespace crossdesk
