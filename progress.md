
## 2026-12-14 - Task: C1 Windows 纯净入口与自建默认配置

### What was done

首次启动且无配置文件时使用 8.138.201.116:9099，已有配置继续按原服务器和身份加载。该端点的设备 ID 临时密码提示不可用，固定密码和 IP 临时邀请分别按正常流程处理。主窗保留近期 IP 分组、仅观看、主题、诊断及普通会话；移除桌面墙窗口、后台预览调度、官方更新与公告入口。

### Testing

官方基线 x64 Release 主程序链接通过；本轮 Slint 1.19.1 生成通过，MSVC 已编译修改后的会话单元并进入链接。核对无 wall_managed_、后台预览队列、公告及官方检查调用，ICE 路径缓存和直连邀请保留。git diff --cached --check 通过。首次安装、存量身份和试验服联调待实机验证。

### Notes

- `apps/desktop/src/config_center/config_center.cpp`：更新Windows 纯净入口与自建默认配置相关的本地配置。
- `apps/desktop/src/config_center/config_center.h`：更新Windows 纯净入口与自建默认配置相关的本地配置。
- `apps/desktop/src/gui/application/gui_application.cpp`：更新Windows 纯净入口与自建默认配置相关的界面状态与交互。
- `apps/desktop/src/gui/application/gui_application.h`：更新Windows 纯净入口与自建默认配置相关的界面状态与交互。
- `apps/desktop/src/gui/features/settings/settings_manager.cpp`：更新Windows 纯净入口与自建默认配置相关的历史记录保存。
- `apps/desktop/src/gui/runtime/connection_runtime.cpp`：更新Windows 纯净入口与自建默认配置相关的会话建立与清理。
- `apps/desktop/src/gui/runtime/gui_runtime.cpp`：更新Windows 纯净入口与自建默认配置相关的运行时状态与接线。
- `apps/desktop/src/gui/runtime/gui_runtime.h`：更新Windows 纯净入口与自建默认配置相关的运行时状态与接线。
- `apps/desktop/src/gui/runtime/lan_runtime.cpp`：更新Windows 纯净入口与自建默认配置相关的直连会话。
- `apps/desktop/src/gui/runtime/peer_event_handler.cpp`：更新Windows 纯净入口与自建默认配置相关的连接事件处理。
- `apps/desktop/src/gui/runtime/peer_media_callbacks.cpp`：更新Windows 纯净入口与自建默认配置相关的媒体回调。
- `apps/desktop/src/gui/runtime/remote_session.h`：更新Windows 纯净入口与自建默认配置相关的会话初始化和状态。
- `apps/desktop/src/gui/runtime/runtime_state.h`：更新Windows 纯净入口与自建默认配置相关的运行时字段。
- `apps/desktop/src/gui/ui/main_window.slint`：更新Windows 纯净入口与自建默认配置相关的主窗口入口和提示。
- `apps/desktop/src/platform/windows/gui/application/local_host_application.cpp`：更新Windows 纯净入口与自建默认配置相关的本机宿主消息。
- `apps/desktop/tests/slint_ui_smoke_test.cpp`：补充或适配Windows 纯净入口与自建默认配置回归检查。
- `apps/desktop/xmake/targets.lua`：更新Windows 纯净入口与自建默认配置相关的构建与测试目标。
- `docs/Windows自用版同步与验收.md`：更新Windows 纯净入口与自建默认配置相关的使用说明与验收条件。
- `progress.md`：追加本轮实施与验证记录。
- 回滚点：`958e0f273bdc0348d3c6fac6ed4d808fa7eaad22`。可用 `git switch -c rollback-c1 958e0f273bdc0348d3c6fac6ed4d808fa7eaad22` 在独立分支恢复本轮之前的状态。

## 2026-12-14 - Task: C2 分设备会话偏好

### What was done

按实际信令地址、端口和设备 ID 分开保存，LAN 在认证成功取得主机 ID 后取值。保留画质、帧率、视频偏好及分辨率确认链，恢复音频、鼠控、统计、游戏鼠标、主窗全屏、自适应与显示器选择；显式仅观看优先。旧设置只迁移一次，保留原配置及扩展字段。隐私开关保存接口供 C5 接线。

### Testing

MSVC 编译并运行 remote_stream_preferences_test 通过，覆盖服务器/端口隔离、重新加载、旧格式迁移、未知字段保留和损坏原档保护；Slint 1.19.1 及 git diff --cached --check 通过。真机重连待验收。

### Notes

- `apps/desktop/src/config_center/config_center.cpp`：更新分设备会话偏好相关的本地配置。
- `apps/desktop/src/config_center/config_center.h`：更新分设备会话偏好相关的本地配置。
- `apps/desktop/src/gui/application/gui_application.cpp`：更新分设备会话偏好相关的界面状态与交互。
- `apps/desktop/src/gui/application/gui_application.h`：更新分设备会话偏好相关的界面状态与交互。
- `apps/desktop/src/gui/features/settings/remote_device_preference_key.h`：接入分设备会话偏好的remote_device_preference_key逻辑。
- `apps/desktop/src/gui/features/settings/remote_display_settings_store.cpp`：接入分设备会话偏好的remote_display_settings_store逻辑。
- `apps/desktop/src/gui/features/settings/remote_display_settings_store.h`：接入分设备会话偏好的remote_display_settings_store逻辑。
- `apps/desktop/src/gui/runtime/connection_runtime.cpp`：更新分设备会话偏好相关的会话建立与清理。
- `apps/desktop/src/gui/runtime/lan_runtime.cpp`：更新分设备会话偏好相关的直连会话。
- `apps/desktop/src/gui/runtime/peer_event_handler.cpp`：更新分设备会话偏好相关的连接事件处理。
- `apps/desktop/src/gui/ui/stream_window.slint`：更新分设备会话偏好相关的会话窗口控件。
- `apps/desktop/src/gui/ui/ui_localization.h`：更新分设备会话偏好相关的界面文本绑定。
- `apps/desktop/tests/remote_stream_preferences_test.cpp`：补充或适配分设备会话偏好回归检查。
- `apps/desktop/xmake/targets.lua`：更新分设备会话偏好相关的构建与测试目标。
- `docs/Windows自用版同步与验收.md`：更新分设备会话偏好相关的使用说明与验收条件。
- `progress.md`：追加本轮实施与验证记录。
- 回滚点：`08d9bb3b1e4db750b5a8765473ab223e1119c53c`。可用 `git switch -c rollback-c2 08d9bb3b1e4db750b5a8765473ab223e1119c53c` 在独立分支恢复本轮之前的状态。

## 2026-12-14 - Task: C3 Windows 游戏鼠标与本地 Esc

### What was done

每个捕获中的会话单独请求 1 ms 系统计时精度，以 4 ms 定时器发送相对移动；结束捕获时释放计时请求、累计位移与已按键。点击与滚轮先冲刷移动，Esc 优先本地退出。普通指针合并、右键恢复、侧键和有界键钩等待沿用上游行为。

### Testing

Slint 1.19.1 合并计时器销毁、重绘和鼠标交接补丁后重新构建成功；windows_game_mouse_batch_test 和 windows_keyboard_capturer_test（83 场景）通过。核对补丁 SHA 和 git diff --cached --check。4 ms 是调度目标，负载分位数与真实远端响应待实机采样。

### Notes

- `apps/desktop/src/gui/application/gui_application.cpp`：更新Windows 游戏鼠标与本地 Esc相关的界面状态与交互。
- `apps/desktop/src/gui/application/gui_application.h`：更新Windows 游戏鼠标与本地 Esc相关的界面状态与交互。
- `apps/desktop/src/gui/features/devices/session_device_manager.cpp`：接入Windows 游戏鼠标与本地 Esc的session_device_manager逻辑。
- `apps/desktop/src/gui/features/devices/session_device_manager.h`：接入Windows 游戏鼠标与本地 Esc的session_device_manager逻辑。
- `apps/desktop/src/gui/features/input/captured_keyboard_queue.h`：接入Windows 游戏鼠标与本地 Esc的captured_keyboard_queue逻辑。
- `apps/desktop/src/gui/features/input/game_mouse_motion_batch.h`：接入Windows 游戏鼠标与本地 Esc的game_mouse_motion_batch逻辑。
- `apps/desktop/src/gui/features/input/keyboard_controller.cpp`：接入Windows 游戏鼠标与本地 Esc的keyboard_controller逻辑。
- `apps/desktop/src/gui/features/input/keyboard_controller.h`：接入Windows 游戏鼠标与本地 Esc的keyboard_controller逻辑。
- `apps/desktop/src/platform/common/input/windows_fullscreen_shortcut.h`：接入Windows 游戏鼠标与本地 Esc的windows_fullscreen_shortcut逻辑。
- `apps/desktop/src/platform/windows/gui/scoped_high_res_timer_period.h`：接入Windows 游戏鼠标与本地 Esc的scoped_high_res_timer_period逻辑。
- `apps/desktop/src/platform/windows/input/keyboard/keyboard_capturer.cpp`：接入Windows 游戏鼠标与本地 Esc的keyboard_capturer逻辑。
- `apps/desktop/tests/windows_game_mouse_batch_test.cpp`：补充或适配Windows 游戏鼠标与本地 Esc回归检查。
- `apps/desktop/tests/windows_keyboard_capturer_test.cpp`：补充或适配Windows 游戏鼠标与本地 Esc回归检查。
- `apps/desktop/xmake/targets.lua`：更新Windows 游戏鼠标与本地 Esc相关的构建与测试目标。
- `deps/thirdparty/slint/patches/1.19.1-relative-mouse-handoff.patch`：调整释放捕获时的相对位移清理。
- `deps/thirdparty/slint/xmake.lua`：更新Windows 游戏鼠标与本地 Esc相关的构建依赖。
- `docs/Windows自用版同步与验收.md`：更新Windows 游戏鼠标与本地 Esc相关的使用说明与验收条件。
- `scripts/test_windows.ps1`：补充或适配Windows 游戏鼠标与本地 Esc回归检查。
- `progress.md`：追加本轮实施与验证记录。
- 回滚点：`ee8d637b7e759a71d3cf9d1841025b61966ab563`。可用 `git switch -c rollback-c3 ee8d637b7e759a71d3cf9d1841025b61966ab563` 在独立分支恢复本轮之前的状态。

## 2026-12-14 - Task: C4 主窗与分窗控制中心

### What was done

Windows 会话右上角打开控制中心，全屏时从顶边呼出。分窗按真实屏号独立全屏；菜单共用画质偏好、网络统计、仅观看、反向滚轮、系统快捷键、剪贴板与本次锁屏回调。按下后拖出、窗口失焦或锁屏结果变化时取消原操作。Windows 10 保留原生边框，菜单沿用应用主题。

### Testing

仓外 Release gui 编译、slint_stream_render_test、slint_popup_render_test、windows_stream_titlebar_test 通过，覆盖主窗与分窗、危险行拖出及跨态、输入隔离、Win32 全屏和标题栏。Slint 生成与 12 语种资源检查通过。跨系统与混合 DPI 留待实机验收。

### Notes

- `apps/desktop/src/gui/application/gui_application.cpp`：更新主窗与分窗控制中心相关的界面状态与交互。
- `apps/desktop/src/gui/application/gui_application.h`：更新主窗与分窗控制中心相关的界面状态与交互。
- `apps/desktop/src/gui/assets/localization/localization_data.h`：更新主窗与分窗控制中心相关的桌面翻译数据。
- `apps/desktop/src/gui/features/settings/control_center_frame_rates.h`：接入主窗与分窗控制中心的control_center_frame_rates逻辑。
- `apps/desktop/src/gui/runtime/disconnect_lock_policy.h`：接入主窗与分窗控制中心的disconnect_lock_policy逻辑。
- `apps/desktop/src/gui/runtime/peer_event_handler.cpp`：更新主窗与分窗控制中心相关的连接事件处理。
- `apps/desktop/src/gui/runtime/remote_session.h`：更新主窗与分窗控制中心相关的会话初始化和状态。
- `apps/desktop/src/gui/ui/crossdesk_ui.slint`：更新主窗与分窗控制中心相关的界面组件导出。
- `apps/desktop/src/gui/ui/stream_control_center.slint`：接入主窗与分窗控制中心的stream_control_center逻辑。
- `apps/desktop/src/gui/ui/stream_window.slint`：更新主窗与分窗控制中心相关的会话窗口控件。
- `apps/desktop/src/gui/ui/ui_localization.h`：更新主窗与分窗控制中心相关的界面文本绑定。
- `apps/desktop/src/platform/windows/gui/stream_titlebar.cpp`：接入主窗与分窗控制中心的stream_titlebar逻辑。
- `apps/desktop/src/platform/windows/gui/window_fullscreen_shortcut.cpp`：接入主窗与分窗控制中心的window_fullscreen_shortcut逻辑。
- `apps/desktop/src/platform/windows/gui/window_fullscreen_shortcut.h`：接入主窗与分窗控制中心的window_fullscreen_shortcut逻辑。
- `apps/desktop/tests/slint_popup_render_test.cpp`：补充或适配主窗与分窗控制中心回归检查。
- `apps/desktop/tests/slint_stream_render_test.cpp`：补充或适配主窗与分窗控制中心回归检查。
- `apps/desktop/tests/slint_ui_smoke_test.cpp`：补充或适配主窗与分窗控制中心回归检查。
- `apps/desktop/tests/windows_stream_titlebar_test.cpp`：补充或适配主窗与分窗控制中心回归检查。
- `apps/desktop/xmake/targets.lua`：更新主窗与分窗控制中心相关的构建与测试目标。
- `docs/Windows自用版同步与验收.md`：更新主窗与分窗控制中心相关的使用说明与验收条件。
- `localization/catalog.json`：更新主窗与分窗控制中心相关的翻译目录与平台映射。
- `scripts/test_windows.ps1`：补充或适配主窗与分窗控制中心回归检查。
- `progress.md`：追加本轮实施与验证记录。
- 回滚点：`5a1558299fa051af7008a6e70a9bc7b3cffb4b75`。可用 `git switch -c rollback-c4 5a1558299fa051af7008a6e70a9bc7b3cffb4b75` 在独立分支恢复本轮之前的状态。

## 2026-12-14 - Task: C5 Windows 锁屏等待与自动隐私恢复

### What was done

首位合格控制者在登录界面等待，回到普通桌面后按当前权限和初始偏好只消费一次。取消、急停、断开、第二控制者和同代重连均不能重新激活。宿主保留原端点编号和音频文件分流，单独记录隐私代次；列表、显式命令和显示确认按序处理，收件箱排空后提交。关闭实体屏时延后普通桌面帧，安全桌面可操作。

### Testing

仓外 x64 Release remote_privacy_preferences_test 编译运行通过，覆盖控制器顺序、过期列表、附着、排空提交、Android 显式开启、急停、初始偏好与首帧屏障；gui 和 crossdesk_service 构建通过。核对 58378cca 的两处防假超时代码保留。真实管道、锁屏、自动解锁和实体屏恢复待实机验证。

### Notes

- `apps/desktop/src/gui/application/gui_application.cpp`：更新Windows 锁屏等待与自动隐私恢复相关的界面状态与交互。
- `apps/desktop/src/gui/features/devices/session_device_manager.cpp`：接入Windows 锁屏等待与自动隐私恢复的session_device_manager逻辑。
- `apps/desktop/src/gui/runtime/connection_runtime.cpp`：更新Windows 锁屏等待与自动隐私恢复相关的会话建立与清理。
- `apps/desktop/src/gui/runtime/gui_runtime.h`：更新Windows 锁屏等待与自动隐私恢复相关的运行时状态与接线。
- `apps/desktop/src/gui/runtime/local_host_status.h`：接入Windows 锁屏等待与自动隐私恢复的local_host_status逻辑。
- `apps/desktop/src/gui/runtime/peer_event_handler.cpp`：更新Windows 锁屏等待与自动隐私恢复相关的连接事件处理。
- `apps/desktop/src/gui/runtime/peer_event_handler.h`：更新Windows 锁屏等待与自动隐私恢复相关的连接事件处理。
- `apps/desktop/src/gui/runtime/privacy_preference_request.h`：接入Windows 锁屏等待与自动隐私恢复的privacy_preference_request逻辑。
- `apps/desktop/src/gui/runtime/privacy_runtime.cpp`：接入Windows 锁屏等待与自动隐私恢复的privacy_runtime逻辑。
- `apps/desktop/src/gui/runtime/privacy_session_policy.h`：接入Windows 锁屏等待与自动隐私恢复的privacy_session_policy逻辑。
- `apps/desktop/src/platform/windows/gui/application/local_host_application.cpp`：更新Windows 锁屏等待与自动隐私恢复相关的本机宿主消息。
- `apps/desktop/src/platform/windows/gui/runtime/windows_service_runtime.cpp`：接入Windows 锁屏等待与自动隐私恢复的windows_service_runtime逻辑。
- `apps/desktop/src/platform/windows/service/local_host_attachment.h`：接入Windows 锁屏等待与自动隐私恢复的local_host_attachment逻辑。
- `apps/desktop/src/platform/windows/service/local_host_channel.cpp`：接入Windows 锁屏等待与自动隐私恢复的local_host_channel逻辑。
- `apps/desktop/src/platform/windows/service/local_host_channel.h`：接入Windows 锁屏等待与自动隐私恢复的local_host_channel逻辑。
- `apps/desktop/src/platform/windows/service/service_query_worker.h`：接入Windows 锁屏等待与自动隐私恢复的service_query_worker逻辑。
- `apps/desktop/src/privacy/privacy_controller.cpp`：接入Windows 锁屏等待与自动隐私恢复的privacy_controller逻辑。
- `apps/desktop/src/privacy/privacy_controller.h`：接入Windows 锁屏等待与自动隐私恢复的privacy_controller逻辑。
- `apps/desktop/tests/remote_privacy_preferences_test.cpp`：补充或适配Windows 锁屏等待与自动隐私恢复回归检查。
- `apps/desktop/xmake/targets.lua`：更新Windows 锁屏等待与自动隐私恢复相关的构建与测试目标。
- `docs/Windows自用版同步与验收.md`：更新Windows 锁屏等待与自动隐私恢复相关的使用说明与验收条件。
- `scripts/test_windows.ps1`：补充或适配Windows 锁屏等待与自动隐私恢复回归检查。
- `progress.md`：追加本轮实施与验证记录。
- 回滚点：`069bc1d85427991a15cd725937d84b253e2364bd`。可用 `git switch -c rollback-c5 069bc1d85427991a15cd725937d84b253e2364bd` 在独立分支恢复本轮之前的状态。

## 2026-12-14 - Task: C6 自建 OTA 与关于页更新

### What was done

Windows 从 https://8.138.201.116/crossdesk-releases/version.json 检查当前渠道，主菜单、关于入口与底栏共用清单结果，断开信令仍能检查和重试。关于页支持 Tab、Enter、空格和 12 种语言。便携版只定位已校验的 ZIP，安装版再次核对文件并确认前台、宿主及传输空闲后接力，检查日志只记录渠道、构建号、错误与比较结果。

### Testing

仓外 x64 Release 安装与便携 personal_updater_test 均通过；gui 编译、slint_ui_smoke_test（深色焦点、浅色重试与三处标记、俄德文、12 种语言）、slint_popup_render_test、repository_structure_test、connection_status_protocol_test 通过；资源检查 1357 条、12 种语言通过。未触发真实下载或安装。

### Notes

- `apps/desktop/src/gui/application/application_state.h`：接入自建 OTA 与关于页更新的application_state逻辑。
- `apps/desktop/src/gui/application/gui_application.cpp`：更新自建 OTA 与关于页更新相关的界面状态与交互。
- `apps/desktop/src/gui/application/gui_application.h`：更新自建 OTA 与关于页更新相关的界面状态与交互。
- `apps/desktop/src/gui/assets/localization/localization_data.h`：更新自建 OTA 与关于页更新相关的桌面翻译数据。
- `apps/desktop/src/gui/features/file_transfer/file_transfer_manager.cpp`：接入自建 OTA 与关于页更新的file_transfer_manager逻辑。
- `apps/desktop/src/gui/features/file_transfer/file_transfer_manager.h`：接入自建 OTA 与关于页更新的file_transfer_manager逻辑。
- `apps/desktop/src/gui/features/updater/personal_update_controller.cpp`：接入自建 OTA 与关于页更新的personal_update_controller逻辑。
- `apps/desktop/src/gui/features/updater/personal_update_controller.h`：接入自建 OTA 与关于页更新的personal_update_controller逻辑。
- `apps/desktop/src/gui/features/updater/personal_update_core.cpp`：接入自建 OTA 与关于页更新的personal_update_core逻辑。
- `apps/desktop/src/gui/features/updater/personal_update_core.h`：接入自建 OTA 与关于页更新的personal_update_core逻辑。
- `apps/desktop/src/gui/features/updater/personal_update_platform.h`：接入自建 OTA 与关于页更新的personal_update_platform逻辑。
- `apps/desktop/src/gui/features/updater/personal_update_ui.h`：接入自建 OTA 与关于页更新的personal_update_ui逻辑。
- `apps/desktop/src/gui/runtime/connection_runtime.cpp`：更新自建 OTA 与关于页更新相关的会话建立与清理。
- `apps/desktop/src/gui/runtime/gui_runtime.h`：更新自建 OTA 与关于页更新相关的运行时状态与接线。
- `apps/desktop/src/gui/runtime/lan_runtime.cpp`：更新自建 OTA 与关于页更新相关的直连会话。
- `apps/desktop/src/gui/runtime/peer_event_handler.cpp`：更新自建 OTA 与关于页更新相关的连接事件处理。
- `apps/desktop/src/gui/ui/main_window.slint`：更新自建 OTA 与关于页更新相关的主窗口入口和提示。
- `apps/desktop/src/gui/ui/settings_controls.slint`：接入自建 OTA 与关于页更新的settings_controls逻辑。
- `apps/desktop/src/gui/ui/ui_localization.h`：更新自建 OTA 与关于页更新相关的界面文本绑定。
- `apps/desktop/src/platform/windows/gui/application/id_session_router.cpp`：接入自建 OTA 与关于页更新的id_session_router逻辑。
- `apps/desktop/src/platform/windows/gui/application/local_host_application.cpp`：更新自建 OTA 与关于页更新相关的本机宿主消息。
- `apps/desktop/src/platform/windows/gui/personal_update_platform.cpp`：接入自建 OTA 与关于页更新的personal_update_platform逻辑。
- `apps/desktop/tests/personal_updater_test.cpp`：补充或适配自建 OTA 与关于页更新回归检查。
- `apps/desktop/tests/repository_structure_test.cpp`：补充或适配自建 OTA 与关于页更新回归检查。
- `apps/desktop/tests/slint_popup_render_test.cpp`：补充或适配自建 OTA 与关于页更新回归检查。
- `apps/desktop/tests/slint_ui_smoke_test.cpp`：补充或适配自建 OTA 与关于页更新回归检查。
- `apps/desktop/xmake/options.lua`：更新自建 OTA 与关于页更新相关的构建参数。
- `apps/desktop/xmake/targets.lua`：更新自建 OTA 与关于页更新相关的构建与测试目标。
- `docs/Windows自用版同步与验收.md`：更新自建 OTA 与关于页更新相关的使用说明与验收条件。
- `localization/catalog.json`：更新自建 OTA 与关于页更新相关的翻译目录与平台映射。
- `scripts/test_windows.ps1`：补充或适配自建 OTA 与关于页更新回归检查。
- `progress.md`：追加本轮实施与验证记录。
- 回滚点：`562312cad9a6fd1ef6369c2f4b4f64a807e0a01c`。可用 `git switch -c rollback-c6 562312cad9a6fd1ef6369c2f4b4f64a807e0a01c` 在独立分支恢复本轮之前的状态。

## 2026-12-14 - Task: C7 静默原位升级与自建发布器

### What was done

安装版用 /S /CROSSDESK_OTA 和 /OTA_HANDOFF 接力，/D= 置于最后且不加引号。校验注册表、安装路径、旧进程和服务状态，保留多语安装、直接注册服务和手动修复。覆盖前取消时对先前运行的服务恢复并核对状态。用 scripts/publish_ota_release.py --dry-run 对独立渠道校验负载，优先使用系统安装的 7-Zip。

### Testing

仓外 x64 Release 主程序与服务编译通过，NSIS 3.11 /PPO 和实际打包通过；安装与卸载均有 12 张语言表。独立非安装测试验证空闲、其他目录同名、同目录运行中、已退出仍持句柄四种进程情形。7-Zip 26.02 验证真实安装包与离线清单 1.7.10 / 20261214.1 通过；发布器单测 16/16，翻译检查通过。实际升级和服务恢复待隔离虚拟机验收。

### Notes

- `apps/desktop/resources/windows/version_info.rcinc`：接入静默原位升级与自建发布器的version_info逻辑。
- `apps/desktop/scripts/windows/installer_languages.nsh`：接入静默原位升级与自建发布器的installer_languages逻辑。
- `apps/desktop/scripts/windows/nsis_script.nsi`：接入静默原位升级与自建发布器的nsis_script逻辑。
- `apps/desktop/scripts/windows/pkg.ps1`：接入静默原位升级与自建发布器的pkg逻辑。
- `apps/desktop/scripts/windows/pkg_x64.ps1`：接入静默原位升级与自建发布器的pkg_x64逻辑。
- `apps/desktop/src/platform/windows/service/session_helper_shared.h`：接入静默原位升级与自建发布器的session_helper_shared逻辑。
- `docs/UPDATER.md`：接入静默原位升级与自建发布器的UPDATER逻辑。
- `docs/Windows自用版同步与验收.md`：更新静默原位升级与自建发布器相关的使用说明与验收条件。
- `localization/catalog.json`：更新静默原位升级与自建发布器相关的翻译目录与平台映射。
- `scripts/publish_ota_release.ps1`：接入静默原位升级与自建发布器的publish_ota_release逻辑。
- `scripts/publish_ota_release.py`：接入静默原位升级与自建发布器的publish_ota_release逻辑。
- `scripts/test_publish_ota_release.py`：补充或适配静默原位升级与自建发布器回归检查。
- `progress.md`：追加本轮实施与验证记录。
- 回滚点：`c31633cf58521df0c428092697ec8ee61933a686`。可用 `git switch -c rollback-c7 c31633cf58521df0c428092697ec8ee61933a686` 在独立分支恢复本轮之前的状态。

## 2026-12-14 - Task: C7 手动服务升级恢复复核

### What was done

OTA 覆盖成功后，对原先在运行的手动服务执行启动、等待运行和版本检查；手动关闭的服务保持关闭，无人值守走原有宿主检查。

### Testing

NSIS 3.11 /PPO 通过；仓外隔离夹具直接提取安装器的条件分支，替换 SCM 和服务命令，手动开关、启动失败、状态超时、校验失败与无人值守分流共 7/7 通过，失败正确返回 42。真实服务重启待虚拟机验收。

### Notes

- `apps/desktop/scripts/windows/nsis_script.nsi`：手动服务在原位升级后恢复原运行状态并核对构建号。
- `docs/Windows自用版同步与验收.md`：追加手动服务与无人值守的区别。
- `progress.md`：追加手动服务恢复分支的验证记录。
- 回滚点：`c31633cf58521df0c428092697ec8ee61933a686`（C7 之前）。

## 2026-12-14 - Task: C8 标准版与 CUDA 双渠道流水线

### What was done

工作流从客户端版本取得 1.7.10，生成 v1.7.10-YYYYMMDD 和 YYYYMMDD.N，核对 MiniRTC 检出与 gitlink，按 standard 和 cuda 分开构建安装版与便携版。保留 AMF 固定提交、CUDA 12.6.3 路径清洗、NSIS 3.11 插件 SHA 和离线预演。原桌面发布流程改为手动触发。Windows TURN 测试在主仓库补齐依赖。

### Testing

仓外标准 x64 Release 执行 scripts/test_windows.ps1：28/28 通过，退出码 0。工作流 YAML 与 4 段 PowerShell 解析通过；实跑版本步骤输出 v1.7.10-20261214 和示例 20261214.42，CUDA 路径 ANSI 与纯文本样例通过，版本、本地化和 git diff --check 通过。未推送，远端矩阵尚未运行。

### Notes

- `.github/workflows/build-cli.yml`：调整标准版与 CUDA 双渠道流水线构建触发和发布范围。
- `.github/workflows/build-mcp.yml`：调整标准版与 CUDA 双渠道流水线构建触发和发布范围。
- `.github/workflows/build-windows.yml`：调整标准版与 CUDA 双渠道流水线构建触发和发布范围。
- `.github/workflows/build.yml`：调整标准版与 CUDA 双渠道流水线构建触发和发布范围。
- `docs/Windows自用版同步与验收.md`：更新标准版与 CUDA 双渠道流水线相关的使用说明与验收条件。
- `xmake.lua`：更新标准版与 CUDA 双渠道流水线相关的构建依赖。
- `progress.md`：追加本轮实施与验证记录。
- 回滚点：`bfb88f957779cd5d39911e6b9dc6ea1cc369dbb0`。可用 `git switch -c rollback-c8 bfb88f957779cd5d39911e6b9dc6ea1cc369dbb0` 在独立分支恢复本轮之前的状态。

## 2026-12-14 - Task: 修复控制中心分窗 Win 键与仅观看麦克风

### What was done

控制中心按触发窗口的前台焦点发送 Win 键，失焦、仅观看或隐私阻断时不发送。主窗和分窗的标题栏麦克风在仅观看时均禁用，恢复控制后可重新点击。

### Testing

仓外 x64 Release 的 slint_popup_render_test 通过，主窗和分窗均实际点击禁用与恢复后的麦克风。提取生产菜单及焦点处理的 shortcut 探针通过：主窗和分窗各发两个按键边沿，失焦、仅观看和隐私阻断均为零。

### Notes

- `apps/desktop/src/gui/application/gui_application.cpp`：向输入归属检查传真实窗口编号并同步分窗仅观看状态。
- `apps/desktop/src/gui/ui/stream_window.slint`：传递快捷键来源，两个标题栏按仅观看状态禁用麦克风。
- `apps/desktop/tests/slint_popup_render_test.cpp`：验证两个窗口切换仅观看前后的麦克风点击结果。
- `docs/Windows自用版同步与验收.md`：记录本轮使用与验收条件。
- `progress.md`：追加修补、验证和回滚记录。
- 回滚点：`57165332668dfaf0c3f94902f98fb0b440004e95`，可执行 `git switch -c rollback-571653326 57165332668dfaf0c3f94902f98fb0b440004e95` 新建回滚分支。

## 2026-12-14 - Task: 补齐锁屏恢复、验签和服务管道的隐私屏时序

### What was done

关闭实体屏时，LAN 等待设备证明、服务镜像等待恢复采集期间均拦截普通桌面首帧，登录和安全桌面仍可显示。仅可信 LAN 以首次传输认证为默认值快照，验签后复核撤销与设备记忆。开启前先等同代宿主按控制序号回执，再检查异步读、管道和收件箱。急停按原控制端清除记忆，重新锁屏后拒绝广播旧普通桌面阶段。

### Testing

仓外 MSVC 编译运行 remote_privacy_preferences_test 和审查运行层 cross 探针通过。L1 验签前后均拦截、L2 12 组合、L3 仅可信关转开仍关闭；D1/D2 登录可见且恢复有屏障；E1 只写 A 一次，S4 旧回包不再广播普通桌面。真实匿名管道先写 134 字节关闭命令，三种开启路径均无新增开启。宿主回执、桌面与显示硬件使用替身。

### Notes

- `apps/desktop/src/gui/runtime/gui_runtime.h`：在传输信任状态保存首次 LAN 默认。
- `apps/desktop/src/gui/runtime/device_trust_runtime.cpp`：同传输重放沿用初值。
- `apps/desktop/src/gui/runtime/peer_event_handler.cpp`：将首次快照传给接纳策略。
- `apps/desktop/src/gui/runtime/local_host_status.h`：跟踪并在断开时撤销排空回执。
- `apps/desktop/src/gui/runtime/privacy_runtime.cpp`：处理急停、验签等待及三类开启的同代排空门禁。
- `apps/desktop/src/platform/windows/gui/application/local_host_application.cpp`：排序宿主回执、同步控制序号及恢复等待。
- `apps/desktop/src/platform/windows/gui/runtime/windows_service_runtime.cpp`：阻止重新锁屏时复用旧桌面阶段。
- `apps/desktop/src/platform/windows/service/local_host_attachment.h`：在提交锁内核对通道是否排空。
- `apps/desktop/src/platform/windows/service/local_host_channel.cpp`：只在无残帧的挂起读期间公布句柄。
- `apps/desktop/src/platform/windows/service/local_host_channel.h`：核对管道余量和异步完成事件。
- `apps/desktop/src/privacy/privacy_controller.cpp`：挂起等待恢复时保持熄屏准备状态。
- `apps/desktop/tests/remote_privacy_preferences_test.cpp`：用真实匿名管道验证未读和待入队窗口。
- `docs/Windows自用版同步与验收.md`：记录本轮使用与验收条件。
- `progress.md`：追加修补、验证和回滚记录。
- 回滚点：`afed8615614659872d87ba05ae3b380aebc1fb64`，可执行 `git switch -c rollback-afed86156 afed8615614659872d87ba05ae3b380aebc1fb64` 新建回滚分支。

## 2026-12-14 - Task: 恢复手动辅助服务的升级接力并保留复查前的新版

### What was done

手动安装在 GUI 自持注册或未配置共享身份、无人值守关闭且本机空闲时，可在确认服务状态后接力。托管前端必须收到同机宿主的空闲确认。检查中禁用并发下载，失败保留已验证的版本、说明与三处标记，下一次有效清单决定替换或撤销。关于页按按钮实宽换行，更新窗口为主操作保留完整文字。

### Testing

隔离安装渠道个人更新器和 Slint 界面冒烟测试通过；加入网络失败、无效清单、503 后新版和三处实际红点的回归。提取生产接力函数，替身验证 13 种手动、托管、忙碌及未知状态。运行时新增 12 语种服务提示，本地化生成通过。

### Notes

- `apps/desktop/src/gui/application/gui_application.cpp`：区分辅助和托管服务、反馈异常并阻止复查中下载。
- `apps/desktop/src/gui/application/gui_application.h`：保存接力反馈状态。
- `apps/desktop/src/platform/windows/gui/application/local_host_application.cpp`：在接力时通道断开后报告宿主不可用。
- `apps/desktop/src/platform/windows/gui/personal_update_platform.cpp`：区分 SCM 停止、运行与未知。
- `apps/desktop/src/gui/features/updater/personal_update_platform.h`：声明服务状态查询。
- `apps/desktop/src/gui/features/updater/personal_update_controller.cpp`：有效清单到达后才替换候选。
- `apps/desktop/src/gui/features/updater/personal_update_controller.h`：区分检查与下载失败。
- `apps/desktop/src/gui/features/updater/personal_update_ui.h`：复查失败独立于已发现更新的标志。
- `apps/desktop/src/gui/ui/main_window.slint`：按钮按实测内容宽排版和换行。
- `apps/desktop/tests/personal_updater_test.cpp`：检查并发下载、检查失败保留和后续下载。
- `apps/desktop/tests/slint_ui_smoke_test.cpp`：检查复查 503 后的红点和新版入口。
- `localization/catalog.json`：为无法确认宿主空闲增加 12 语种提示。
- `apps/desktop/src/gui/assets/localization/localization_data.h`：生成桌面运行时翻译。
- `docs/Windows自用版同步与验收.md`：记录本轮使用与验收条件。
- `progress.md`：追加修补、验证和回滚记录。
- 回滚点：`583ecdc75024479f0fc46cf72ac59fd61321faa0`，可执行 `git switch -c rollback-583ecdc75 583ecdc75024479f0fc46cf72ac59fd61321faa0` 新建回滚分支。

## 2026-12-14 - Task: 为静默原位升级增加载荷回滚与原服务策略核验

### What was done

静默接力先核对 SCM 稳定状态与启动类型，首次查询失败或过渡态超时返回 44。按同一份打包清单在原卷保留旧文件，载荷写入失败按逆序回滚并恢复原运行服务，返回 45。所有载荷写完才更新登记，原先禁用且关闭无人值守的服务更新路径并保持禁用。

### Testing

仓外 NSIS 3.11 预处理通过。用户权限夹具 12/12 通过：D 盘含空格路径，服务首次查询失败、启动类型查询失败和过渡超时的停服次数为零；第二个文件、靠后 DLL、模拟系统目录 DLL 以及原文件占用均返回 45，文件树字节复原、无临时文件、登记未动、恢复原运行服务一次。禁用策略、未安装、已停、等待稳定和正常路径均通过。夹具实际锁文件，SCM、服务执行和注册采用替身。

### Notes

- `apps/desktop/scripts/windows/pkg.ps1`：根据实际载荷生成 NSIS 清单。
- `apps/desktop/scripts/windows/nsis_script.nsi`：稳定状态确认、原件保留、失败还原与服务恢复。
- `apps/desktop/src/platform/windows/service/main.cpp`：接收保留禁用的安装参数。
- `apps/desktop/src/platform/windows/service/service_host.cpp`：按原禁用类型注册并回读核对类型和路径。
- `apps/desktop/src/platform/windows/service/service_host.h`：保留普通安装的默认行为。
- `docs/UPDATER.md`：说明自用版参数、退出码、恢复边界。
- `docs/Windows自用版同步与验收.md`：记录本轮使用与验收条件。
- `progress.md`：追加修补、验证和回滚记录。
- 回滚点：`0e3d88c146f3edb3387c5753b488e8d7de3df3ab`，可执行 `git switch -c rollback-0e3d88c14 0e3d88c146f3edb3387c5753b488e8d7de3df3ab` 新建回滚分支。

## 2026-12-14 - Task: 校正关于页换行按钮的垂直位置

### What was done

在 640×472 窗口用法语、日语便携版按钮换行时，将检查按钮固定到上行起点，确保两行分开显示。

### Testing

软件渲染复现了检查按钮被垂直居中后与第二行重叠 12 像素。隔离重编译并执行 slint_ui_smoke_test 通过，新增法语首行上半部可点击、行间空白不响应的断言。全量双渠道像素实测见本轮仓外交付报告。

### Notes

- `apps/desktop/src/gui/ui/main_window.slint`：明确检查操作的上边界。
- `apps/desktop/tests/slint_ui_smoke_test.cpp`：验证两行实际命中区域。
- `docs/Windows自用版同步与验收.md`：记录最小窗口两行验收条件。
- `progress.md`：追加本次验证和回滚记录。
- 回滚点：`72cef8fda411c6be51c16777e98d6c62e139f99a`，可执行 `git switch -c rollback-wrap-72cef8f 72cef8fda411c6be51c16777e98d6c62e139f99a` 单独检出。

## 2026-12-14 - Task: Windows 第二轮 C5 隐私屏三项时序修补

### What was done

开启与恢复逐次请求同代宿主确认，控制序号更新即撤销旧资格。宿主在安全桌面过渡时独立拦截普通帧，等待新的隔离帧与本轮确认。断开、重连、镜像替换或第二控制者接入前，按原设备和代次结清本机急停。

### Testing

在 `D:\CrossDesk-stage2-verify\sync-v1710-win-r2-fix` 重编第二轮同源探针。旧提交复现旧回执多启动、恢复首帧放行、急停后新代次重开。修补后 MSVC x64 运行 `remote_privacy_preferences_test`、`cross` 和 `boundaries` 均通过：P6/P6b 宿主排队及写入 3/134 字节后新增启动均为 0；D3/D4/D3b/D4b 拦普通帧并在新隔离确认后释放；E1–E3b 与镜像移除均只写 A 一次，B 零次，新代次 78 未重开。实际 Windows 管道配合替身桌面和物理后端；最终干净提交的隔离构建、全量回归与连续复跑见仓外《阶段2A-第2轮C5修补报告》。

### Notes

- `apps/desktop/src/gui/runtime/local_host_status.h`：按控制序号、连接与决策核对回执，记录宿主恢复门禁。
- `apps/desktop/src/gui/runtime/gui_runtime.h`：保存显式开启编号、宿主门禁和确认记录。
- `apps/desktop/src/gui/runtime/privacy_runtime.cpp`：逐次裁决、按帧来源拦截、移除归属前同步急停。
- `apps/desktop/src/privacy/privacy_controller.h`：用恢复请求编号区分连续挂起。
- `apps/desktop/src/privacy/privacy_controller.cpp`：提交前核对当前恢复编号。
- `apps/desktop/src/platform/windows/gui/application/local_host_application.cpp`：交换隔离确认，处理有序回执和镜像退出。
- `apps/desktop/src/platform/windows/gui/runtime/windows_service_runtime.cpp`：服务检测到非普通桌面时触发宿主门禁。
- `apps/desktop/src/gui/features/devices/session_device_manager.cpp`：采集回调按实际帧源通知门禁。
- `apps/desktop/src/gui/runtime/connection_runtime.cpp`：断开前处理原归属。
- `apps/desktop/src/gui/runtime/peer_event_handler.cpp`：变更传输代次前检查原设备急停。
- `apps/desktop/tests/remote_privacy_preferences_test.cpp`：新增连续恢复、异步回执、隔离确认和急停归属回归。
- `docs/Windows自用版同步与验收.md`：补充 C5 交错时序的验收条件。
- `progress.md`：追加本轮修补、验证与回滚记录。
- 回滚点：`8a614fba7d4228fc0fb7a3e8b2f120ac8fb1f572`，可执行 `git switch -c rollback-c5-r2 8a614fba7d4228fc0fb7a3e8b2f120ac8fb1f572` 单独检出。
