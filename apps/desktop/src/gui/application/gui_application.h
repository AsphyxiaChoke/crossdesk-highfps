/*
 * @Author: DI JUNKUN
 * @Date: 2026-09-04
 * Copyright (c) 2026 by DI JUNKUN, All Rights Reserved.
 */

#ifndef _GUI_APPLICATION_H_
#define _GUI_APPLICATION_H_

#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>

#include <remote_action.h>

#include "application/signal_connection_indicator.h"
#include "features/input/gamepad_controller.h"
#include "rendering/video_geometry.h"
#include "runtime/cursor_state_provider.h"
#include "runtime/gui_runtime.h"

namespace crossdesk {

#ifdef _WIN32
namespace personal_update { class Controller; }
#endif

// Slint application shell. GuiRuntime remains the owner of transport, media,
// device, clipboard, transfer and settings behavior.
class GuiApplication final : private GuiRuntime {
public:
  explicit GuiApplication(std::unique_ptr<ConfigCenter> config = nullptr);
  ~GuiApplication();

  int Run(bool login_launch = false);
#ifdef _WIN32
  int RunUnattended(void* stop_event, void* heartbeat);
#endif

private:
  struct SlintUi;
  struct StreamView;
  StreamView* FindStreamViewByKey(const std::string& key);
  StreamView* FindMainStreamView(const std::string& id);
  StreamView* FindFocusedStreamView();
  std::vector<StreamView*> FindSessionStreamViews(const std::string& id);
  void BindDisplaySlot(StreamView& view, int display);
  void SwitchStreamDisplay(StreamView& view, int display);
  void FocusStreamView(StreamView& view);
  void DetachDisplayWindow(StreamView& source, int display, bool at_pointer);
  void DockDisplayWindow(const std::string& remote_id, int display);
  void QueueDockDisplay(const StreamView& view, int display);
  void HandleDockDrag(const std::string& key, int x, int y, bool finished);
  void SyncSessionDisplaySubscriptions(RemoteSession& session);
  int PointerDisplayId();
  struct CursorDeliveryState {
    CursorState last_sent{};
    bool has_sent = false;
    bool feedback_pending = false;
    std::chrono::steady_clock::time_point last_sent_time{};
  };

  void InitializeLogger();
  bool InitializeSettings();
  void LoadHistoryWorkspace();
  bool InitializeSDL();
  void InitializeModules();
  void InitializeUi();
  void InitializeSystemTray();
  void PresentInitialMainWindow();
  void ShowMainWindow(const std::string& activation_token = {});
  bool MinimizeMainWindowToTray();
  void BindMainCallbacks();
  void BindTrustedDeviceCallbacks();
  void BindStreamCallbacks(StreamView& view);
  bool SaveStreamPreferences(const RemoteSession& session,
      const std::function<void(ConfigCenter::StreamPreferences&)>& update);
  void RequestStreamResolution(StreamView& view, int index, bool remember);
  void Tick();
  void UpdateTickInterval();
#ifdef _WIN32
  void TickLocalHost();
  void PollPersonalUpdate();
  std::unique_ptr<personal_update::Controller> personal_updater_;
  void PollHostPresence(uint64_t now);
  std::unique_ptr<ServiceQueryWorker> host_presence_worker_;
  uint64_t next_host_presence_query_ = 0;
  std::optional<bool> service_host_online_;
  bool service_host_in_other_session_ = false;
#endif
  void ExportDiagnosticLogs();
  void PollDiagnosticExport();
  void ShareLocalCursorState();
  bool RequestPasswordChange(const std::string &password);
  void HandlePasswordChangeResult();
  void HandleCredentialRecovery();
  void SyncMainWindow();
  void RestoreWindowGeometry(bool before_show = false);
  void SyncWindowGeometry();
  void SyncPresentation();
  void SyncVideoSubscriptions();
  void DeviceGroupAction(const std::string& action, const std::string& value);
  bool SaveDeviceGroups(const std::string& new_group);
  bool RenameGroup(const std::string& old_name, const std::string& new_name);
  bool DeleteGroup(const std::string& name);
  void ReleasePressedInput(bool preserve_local_ui = false);
  void ReleasePressedMouseButtons();
  void ReleaseControl(bool preserve_local_ui = false);
  void SyncAudioPlayback();
  void SaveConnectionWindowPosition();
  void SyncConnectionDialog();
  void SyncPlatformDialogs();
  void SyncStreamWindows();
  void InitializeStreamWindow(StreamView& view);
  void SyncStreamWindow(StreamView& view);
#ifdef _WIN32
  void SyncGameMouseCapture(StreamView& view);
  void SyncSessionCursorCapture(RemoteSession& session);
  void RequestGameMouseSync();
  void FlushGameMouseMovement(StreamView& view);
  std::atomic<bool> game_mouse_sync_queued_{false};
#endif
  void ShowStreamWindow(const std::shared_ptr<RemoteSession>& session);
#if defined(__APPLE__)
  void ShowWindowForDockReopen();
#endif
  void SyncStreamVideoFrame(StreamView& view, std::optional<double> timer_lateness_ms);
  void SyncSessionVideoStats();
  void ScheduleNextVideoFrame();
  void PresentPendingVideoFrame(std::optional<double> timer_lateness_ms = std::nullopt);
  // Posted from a decoder thread when a frame becomes presentable. Coalesces
  // multiple wakeups into one event-loop task so a busy UI cannot queue work
  // faster than it drains it.
  void RequestVideoPresent();
  void UpdateVideoFrameScheduler();
  void SyncStreamKeyboardFocus();
  bool RequestWindowFullscreen(StreamView& view);
  bool WindowFullscreenKeyDown();
  void SetStreamKeyboardFocus(StreamView& view, bool focused);
  bool AcceptStreamInput(StreamView& view);
  void SyncIncomingControllers();
  void SyncTrustedDevices();
  void SyncFileTransferNotifications();
  void SyncClipboardFileNotification();
  void OpenFileManager(const std::string& remote, bool expand_tasks = false);
  std::string SessionDisplayName(const std::string& remote);
  void CancelFileTransfer(uint32_t file_id);
#if (defined(__linux__) && !defined(__OHOS__)) && !defined(__APPLE__)
  void SyncXWaylandWindowActivation();
#endif
  void UpdateLocalization();
  void ResetSettingsUi();
  void SyncMacosModifierSwapSetting();
  bool ValidateSelfHostedSettingsFromUi();
  bool SaveSettingsFromUi();
  bool PersistSettingsFromUi();
  void ApplySettingsFromConfig(bool reconnect);
#if _WIN32 && CROSSDESK_PORTABLE
  void CheckPortableWindowsService();
  void StartPortableWindowsServiceInstall();
  void JoinPortableWindowsServiceInstallThread();
#endif
  void ConnectFromUi(const std::string& raw_id, bool file_only = false);
  void DisconnectSession(const std::string &remote_id);
  void CloseDisconnectedSessions();
  void ResetPointerMotion();
  std::optional<VideoPoint> MapRemotePointer(float x, float y);
  void SyncPointerShift(bool shift);
  void SendPointerInput(int button, int kind, float x, float y, bool shift,
                        bool relative = false);
  void SendScrollInput(float delta_x, float delta_y, float x, float y,
                       bool shift, bool relative = false);
  void SendKeyInput(const std::string &text, bool pressed, bool control,
                    bool alt, bool shift, bool meta);
  void Cleanup();

  void OpenFileDialog(const std::string& title,
                      std::function<void(std::string)> completion);
#if _WIN32
  void PollReceiveFolderDialog();
  void CancelReceiveFolderDialog();
#endif

  std::unique_ptr<SlintUi> ui_;
  std::string controlled_view_key_;
  CursorStateProvider cursor_state_provider_;
  std::unordered_map<std::string, CursorDeliveryState>
      cursor_delivery_states_;
  uint32_t cursor_state_sequence_ = 0;
  std::chrono::steady_clock::time_point next_video_frame_time_{};
  std::chrono::steady_clock::time_point last_video_frame_gap_log_time_{};
  std::atomic<bool> video_present_queued_{false};
  std::atomic<bool> video_present_enabled_{false};
  GamepadController gamepad_controller_;
  bool gamepad_subsystem_available_ = false;
  SignalConnectionIndicator signal_connection_indicator_;
#if (defined(__linux__) && !defined(__OHOS__)) && !defined(__APPLE__)
  bool use_xwayland_gui_ = false;
  bool use_x11_custom_titlebar_ = false;
#endif
};

} // namespace crossdesk

#endif
