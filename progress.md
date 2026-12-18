
## 2026-12-18 - Task: C1 纯净版与连接默认值

### What was done

仅 Windows 首次创建配置默认使用 8.138.201.116:9099，保留自建配置与直连。移除官方更新、公告及桌面墙入口，保留近期预览、拒绝密码重试和窗口适配。

### Testing

检查默认值、新配置分支、主窗引用与 Windows 目标依赖，通过 git diff --cached --check。隔离构建和仓库结构测试结果见最终报告。

### Notes

- `apps/desktop/src/config_center/config_center.cpp`：更新纯净版与连接默认值相关的本地配置。
- `apps/desktop/src/config_center/config_center.h`：更新纯净版与连接默认值相关的本地配置。
- `apps/desktop/src/gui/application/gui_application.cpp`：更新纯净版与连接默认值相关的界面状态与交互。
- `apps/desktop/src/gui/application/gui_application.h`：更新纯净版与连接默认值相关的界面状态与交互。
- `apps/desktop/src/gui/features/clipboard/clipboard_controller.cpp`：更新纯净版与连接默认值相关的粘贴目标限制。
- `apps/desktop/src/gui/features/devices/session_device_manager.cpp`：更新纯净版与连接默认值相关的按控制端分流与输入管理。
- `apps/desktop/src/gui/runtime/connection_runtime.cpp`：更新纯净版与连接默认值相关的会话建立与清理。
- `apps/desktop/src/gui/runtime/gui_runtime.cpp`：更新纯净版与连接默认值相关的运行时状态与接线。
- `apps/desktop/src/gui/runtime/gui_runtime.h`：更新纯净版与连接默认值相关的运行时状态与接线。
- `apps/desktop/src/gui/runtime/lan_runtime.cpp`：更新纯净版与连接默认值相关的直连会话。
- `apps/desktop/src/gui/runtime/peer_event_handler.cpp`：更新纯净版与连接默认值相关的连接事件处理。
- `apps/desktop/src/gui/runtime/peer_media_callbacks.cpp`：更新纯净版与连接默认值相关的媒体回调。
- `apps/desktop/src/gui/runtime/remote_session.h`：更新纯净版与连接默认值相关的会话初始化和状态。
- `apps/desktop/src/gui/runtime/runtime_state.h`：更新纯净版与连接默认值相关的运行时字段。
- `apps/desktop/src/gui/ui/main_window.slint`：更新纯净版与连接默认值相关的主窗口入口和提示。
- `apps/desktop/src/platform/common/gui/service_status_runtime.cpp`：更新纯净版与连接默认值相关的宿主状态的恢复条件。
- `apps/desktop/src/platform/windows/gui/application/local_host_application.cpp`：更新纯净版与连接默认值相关的本机宿主消息。
- `apps/desktop/tests/slint_ui_smoke_test.cpp`：补充或适配纯净版与连接默认值回归检查。
- `apps/desktop/xmake/targets.lua`：更新纯净版与连接默认值相关的构建与测试目标。
- `docs/Windows自用版同步与验收.md`：更新纯净版与连接默认值相关的使用说明与验收条件。
- `progress.md`：追加本轮实施与验证记录。
- 回滚点：`e10806879d98e4dab6cf82ce910d45b57b2c1ab5`。可用 `git switch -c rollback-c1 e10806879d98e4dab6cf82ce910d45b57b2c1ab5` 在独立分支恢复本轮之前的状态。

## 2026-12-18 - Task: C2 按设备记忆画面与工具栏并迁移自动视频策略

### What was done

保留官方顶部栏、分屏窗口与两项画质设置。旧三元组经校验后统一为策略 2，保留原画质与目标帧率，在下次保存时落盘。按屏更新分辨率保留扩展字段，遇不完整数组拒写。

### Testing

检查两参数菜单及有效回执保存路径；增加旧三策略、非法条目、读时不写与完整文档比对，保留 A-M01 夹具。仓库结构测试已在 C1 通过，C++ 终验见交付报告。

### Notes

- `apps/desktop/src/config_center/config_center.cpp`：更新按设备记忆画面与工具栏并迁移自动视频策略相关的本地配置。
- `apps/desktop/src/config_center/config_center.h`：更新按设备记忆画面与工具栏并迁移自动视频策略相关的本地配置。
- `apps/desktop/src/gui/application/gui_application.cpp`：更新按设备记忆画面与工具栏并迁移自动视频策略相关的界面状态与交互。
- `apps/desktop/src/gui/application/gui_application.h`：更新按设备记忆画面与工具栏并迁移自动视频策略相关的界面状态与交互。
- `apps/desktop/src/gui/features/settings/remote_device_preference_key.h`：接入按设备记忆画面与工具栏并迁移自动视频策略的remote_device_preference_key逻辑。
- `apps/desktop/src/gui/features/settings/remote_display_settings_store.cpp`：接入按设备记忆画面与工具栏并迁移自动视频策略的remote_display_settings_store逻辑。
- `apps/desktop/src/gui/features/settings/remote_display_settings_store.h`：接入按设备记忆画面与工具栏并迁移自动视频策略的remote_display_settings_store逻辑。
- `apps/desktop/src/gui/runtime/connection_runtime.cpp`：更新按设备记忆画面与工具栏并迁移自动视频策略相关的会话建立与清理。
- `apps/desktop/src/gui/runtime/lan_runtime.cpp`：更新按设备记忆画面与工具栏并迁移自动视频策略相关的直连会话。
- `apps/desktop/src/gui/runtime/peer_event_handler.cpp`：更新按设备记忆画面与工具栏并迁移自动视频策略相关的连接事件处理。
- `apps/desktop/src/gui/ui/stream_window.slint`：更新按设备记忆画面与工具栏并迁移自动视频策略相关的会话窗口控件。
- `apps/desktop/src/gui/ui/ui_localization.h`：更新按设备记忆画面与工具栏并迁移自动视频策略相关的界面文本绑定。
- `apps/desktop/tests/remote_stream_preferences_test.cpp`：补充或适配按设备记忆画面与工具栏并迁移自动视频策略回归检查。
- `apps/desktop/xmake/targets.lua`：更新按设备记忆画面与工具栏并迁移自动视频策略相关的构建与测试目标。
- `docs/Windows自用版同步与验收.md`：更新按设备记忆画面与工具栏并迁移自动视频策略相关的使用说明与验收条件。
- `progress.md`：追加本轮实施与验证记录。
- 回滚点：`f66e06c1da5d2214af2a46dd5d25ee8150c52d24`。可用 `git switch -c rollback-c2 f66e06c1da5d2214af2a46dd5d25ee8150c52d24` 在独立分支恢复本轮之前的状态。

## 2026-12-18 - Task: C3 保留官方退出键并按窗口以 4 ms 合并游戏鼠标

### What was done

Windows 游戏捕获使用独立定时器及作用域 1 ms 时钟精度，输入边沿前冲刷，释放后清理。Ctrl+Alt+Enter 在等待粘贴时也立即退出，截断残留队列。

### Testing

核对入口、定时器、退出及键盘粘贴边界，移入 windows_game_mouse_batch_test 与 A-M02 夹具，保留官方 13 语言弹窗定位检查；差异检查通过。

### Notes

- `apps/desktop/src/gui/application/gui_application.cpp`：更新保留官方退出键并按窗口以 4 ms 合并游戏鼠标相关的界面状态与交互。
- `apps/desktop/src/gui/application/gui_application.h`：更新保留官方退出键并按窗口以 4 ms 合并游戏鼠标相关的界面状态与交互。
- `apps/desktop/src/gui/features/input/game_mode_enter.h`：接入保留官方退出键并按窗口以 4 ms 合并游戏鼠标的game_mode_enter逻辑。
- `apps/desktop/src/gui/features/input/game_mouse_motion_batch.h`：接入保留官方退出键并按窗口以 4 ms 合并游戏鼠标的game_mouse_motion_batch逻辑。
- `apps/desktop/src/gui/features/input/keyboard_controller.cpp`：接入保留官方退出键并按窗口以 4 ms 合并游戏鼠标的keyboard_controller逻辑。
- `apps/desktop/src/gui/features/input/keyboard_controller.h`：接入保留官方退出键并按窗口以 4 ms 合并游戏鼠标的keyboard_controller逻辑。
- `apps/desktop/src/platform/windows/gui/scoped_high_res_timer_period.h`：接入保留官方退出键并按窗口以 4 ms 合并游戏鼠标的scoped_high_res_timer_period逻辑。
- `apps/desktop/tests/slint_popup_render_test.cpp`：补充或适配保留官方退出键并按窗口以 4 ms 合并游戏鼠标回归检查。
- `apps/desktop/tests/windows_game_mouse_batch_test.cpp`：补充或适配保留官方退出键并按窗口以 4 ms 合并游戏鼠标回归检查。
- `apps/desktop/xmake/targets.lua`：更新保留官方退出键并按窗口以 4 ms 合并游戏鼠标相关的构建与测试目标。
- `deps/thirdparty/slint/patches/1.19.1-relative-mouse-handoff.patch`：调整释放捕获时的相对位移清理。
- `deps/thirdparty/slint/xmake.lua`：更新保留官方退出键并按窗口以 4 ms 合并游戏鼠标相关的构建依赖。
- `docs/Windows自用版同步与验收.md`：更新保留官方退出键并按窗口以 4 ms 合并游戏鼠标相关的使用说明与验收条件。
- `scripts/test_windows.ps1`：补充或适配保留官方退出键并按窗口以 4 ms 合并游戏鼠标回归检查。
- `progress.md`：追加本轮实施与验证记录。
- 回滚点：`f60d879c02ca98f34803f342c07da5ba3abf8af7`。可用 `git switch -c rollback-c3 f60d879c02ca98f34803f342c07da5ba3abf8af7` 在独立分支恢复本轮之前的状态。

## 2026-12-18 - Task: C4 融合自动隐私回执、多控分屏与末次断开显示恢复

### What was done

保持 3AB-01 挂起读取与取消同步裁决、02 输入执行前复核当前控制端订阅、03 同实例与托管前端恢复屏幕后再还原显示模式。兼容官方隔离屏锁屏能力、后台桌面采样和启动分辨率期限。联编时补齐配置迁移作用域，并从 GUI 目标排除公告与墙存储源文件。

### Testing

隔离 x64 Release 实跑 remote_stream_preferences_test、remote_privacy_preferences_test、windows_game_mouse_batch_test 均返回 0；检查各回执、订阅与恢复门禁，实机锁屏和物理拓扑留待验收。

### Notes

- `apps/desktop/src/config_center/config_center.cpp`：更新融合自动隐私回执、多控分屏与末次断开显示恢复相关的本地配置。
- `apps/desktop/src/gui/application/gui_application.cpp`：更新融合自动隐私回执、多控分屏与末次断开显示恢复相关的界面状态与交互。
- `apps/desktop/src/gui/features/devices/display_window_capture.cpp`：接入融合自动隐私回执、多控分屏与末次断开显示恢复的display_window_capture逻辑。
- `apps/desktop/src/gui/features/devices/session_device_manager.cpp`：更新融合自动隐私回执、多控分屏与末次断开显示恢复相关的按控制端分流与输入管理。
- `apps/desktop/src/gui/runtime/connection_runtime.cpp`：更新融合自动隐私回执、多控分屏与末次断开显示恢复相关的会话建立与清理。
- `apps/desktop/src/gui/runtime/device_trust_runtime.cpp`：接入融合自动隐私回执、多控分屏与末次断开显示恢复的device_trust_runtime逻辑。
- `apps/desktop/src/gui/runtime/display_resolution_runtime.cpp`：接入融合自动隐私回执、多控分屏与末次断开显示恢复的display_resolution_runtime逻辑。
- `apps/desktop/src/gui/runtime/gui_runtime.h`：更新融合自动隐私回执、多控分屏与末次断开显示恢复相关的运行时状态与接线。
- `apps/desktop/src/gui/runtime/local_host_status.h`：接入融合自动隐私回执、多控分屏与末次断开显示恢复的local_host_status逻辑。
- `apps/desktop/src/gui/runtime/peer_data_callbacks.cpp`：接入融合自动隐私回执、多控分屏与末次断开显示恢复的peer_data_callbacks逻辑。
- `apps/desktop/src/gui/runtime/peer_event_handler.cpp`：更新融合自动隐私回执、多控分屏与末次断开显示恢复相关的连接事件处理。
- `apps/desktop/src/gui/runtime/peer_event_handler.h`：更新融合自动隐私回执、多控分屏与末次断开显示恢复相关的连接事件处理。
- `apps/desktop/src/gui/runtime/privacy_preference_request.h`：接入融合自动隐私回执、多控分屏与末次断开显示恢复的privacy_preference_request逻辑。
- `apps/desktop/src/gui/runtime/privacy_runtime.cpp`：接入融合自动隐私回执、多控分屏与末次断开显示恢复的privacy_runtime逻辑。
- `apps/desktop/src/gui/runtime/privacy_session_policy.h`：接入融合自动隐私回执、多控分屏与末次断开显示恢复的privacy_session_policy逻辑。
- `apps/desktop/src/platform/windows/gui/application/local_host_application.cpp`：更新融合自动隐私回执、多控分屏与末次断开显示恢复相关的本机宿主消息。
- `apps/desktop/src/platform/windows/gui/runtime/windows_service_runtime.cpp`：接入融合自动隐私回执、多控分屏与末次断开显示恢复的windows_service_runtime逻辑。
- `apps/desktop/src/platform/windows/service/local_host_attachment.h`：接入融合自动隐私回执、多控分屏与末次断开显示恢复的local_host_attachment逻辑。
- `apps/desktop/src/platform/windows/service/local_host_channel.cpp`：接入融合自动隐私回执、多控分屏与末次断开显示恢复的local_host_channel逻辑。
- `apps/desktop/src/platform/windows/service/local_host_channel.h`：接入融合自动隐私回执、多控分屏与末次断开显示恢复的local_host_channel逻辑。
- `apps/desktop/src/privacy/privacy_controller.cpp`：接入融合自动隐私回执、多控分屏与末次断开显示恢复的privacy_controller逻辑。
- `apps/desktop/src/privacy/privacy_controller.h`：接入融合自动隐私回执、多控分屏与末次断开显示恢复的privacy_controller逻辑。
- `apps/desktop/tests/remote_privacy_preferences_test.cpp`：补充或适配融合自动隐私回执、多控分屏与末次断开显示恢复回归检查。
- `apps/desktop/xmake/targets.lua`：更新融合自动隐私回执、多控分屏与末次断开显示恢复相关的构建与测试目标。
- `docs/Windows自用版同步与验收.md`：更新融合自动隐私回执、多控分屏与末次断开显示恢复相关的使用说明与验收条件。
- `scripts/test_windows.ps1`：补充或适配融合自动隐私回执、多控分屏与末次断开显示恢复回归检查。
- `progress.md`：追加本轮实施与验证记录。
- 回滚点：`f65814e38df47ca0f10be4e545544793f43a945d`。可用 `git switch -c rollback-c4 f65814e38df47ca0f10be4e545544793f43a945d` 在独立分支恢复本轮之前的状态。

## 2026-12-18 - Task: C5 接入 WGC 可选共享 NV12 输出与跨插件帧生命周期

### What was done

在色调映射后、CPU 回读前尝试 EXE 内 D3D11 转换池。沿用三槽与 WMF 反馈，CUDA 构建对 NVIDIA 启用原生帧；无导出、WARP、奇数尺寸、无空槽等使用当帧 CPU 路径。停止、换屏及帧池重建撤销重复缓存。

### Testing

隔离构建 wgc_plugin、screen_capturer 成功。video_callback_lifetime_test 实际加载和卸载新 DLL，模拟编码引用跨卸载回读及释放，通过。真实 GPU、跨卡与高刷另验。

### Notes

- `apps/desktop/src/platform/windows/screen_capturer/screen_capturer_wgc.cpp`：接入接入 WGC 可选共享 NV12 输出与跨插件帧生命周期的screen_capturer_wgc逻辑。
- `apps/desktop/src/platform/windows/screen_capturer/screen_capturer_wgc.h`：接入接入 WGC 可选共享 NV12 输出与跨插件帧生命周期的screen_capturer_wgc逻辑。
- `apps/desktop/src/platform/windows/screen_capturer/wgc_native_frame.h`：接入接入 WGC 可选共享 NV12 输出与跨插件帧生命周期的wgc_native_frame逻辑。
- `apps/desktop/src/platform/windows/screen_capturer/wgc_plugin_api.h`：接入接入 WGC 可选共享 NV12 输出与跨插件帧生命周期的wgc_plugin_api逻辑。
- `apps/desktop/src/platform/windows/screen_capturer/wgc_plugin_capturer.h`：接入接入 WGC 可选共享 NV12 输出与跨插件帧生命周期的wgc_plugin_capturer逻辑。
- `apps/desktop/src/platform/windows/screen_capturer/wgc_plugin_entry.cpp`：接入接入 WGC 可选共享 NV12 输出与跨插件帧生命周期的wgc_plugin_entry逻辑。
- `apps/desktop/src/platform/windows/screen_capturer/wgc_session.h`：接入接入 WGC 可选共享 NV12 输出与跨插件帧生命周期的wgc_session逻辑。
- `apps/desktop/src/platform/windows/screen_capturer/wgc_session_impl.cpp`：接入接入 WGC 可选共享 NV12 输出与跨插件帧生命周期的wgc_session_impl逻辑。
- `apps/desktop/tests/video_callback_lifetime_test.cpp`：补充或适配接入 WGC 可选共享 NV12 输出与跨插件帧生命周期回归检查。
- `apps/desktop/xmake/targets.lua`：更新接入 WGC 可选共享 NV12 输出与跨插件帧生命周期相关的构建与测试目标。
- `docs/Windows自用版同步与验收.md`：更新接入 WGC 可选共享 NV12 输出与跨插件帧生命周期相关的使用说明与验收条件。
- `progress.md`：追加本轮实施与验证记录。
- 回滚点：`3be627098d355aefe3d6468e0067ec283b276391`。可用 `git switch -c rollback-c5 3be627098d355aefe3d6468e0067ec283b276391` 在独立分支恢复本轮之前的状态。

## 2026-12-18 - Task: C6 光标疑帧有限复核与冷却回探 DXGI

### What was done

非软件输出疑帧最多等待 3 个呈现或 50 ms，未知平面保留 500 ms。仅光标保护转 WGC 后按 10/30/60 秒回探，要求同屏新鲜独立指针和一秒内连续三个新呈现。候选未提交不发帧。仅桌面主程序和副屏注册转换器，安全桌面助手沿用 CPU 通道。

### Testing

windows_cursor_probe_test 模拟未知、短暂及持续矛盾、旧时间戳、重复呈现、移出与尝试上限通过；screen_capturer 联编通过。链接复核保留设置文件依赖的共用原子写入函数。

### Notes

- `apps/desktop/src/gui/features/devices/display_window_capture.cpp`：接入光标疑帧有限复核与冷却回探 DXGI的display_window_capture逻辑。
- `apps/desktop/src/platform/windows/screen_capturer/cursor_return_policy.h`：接入光标疑帧有限复核与冷却回探 DXGI的cursor_return_policy逻辑。
- `apps/desktop/src/platform/windows/screen_capturer/screen_capturer_dxgi.cpp`：接入光标疑帧有限复核与冷却回探 DXGI的screen_capturer_dxgi逻辑。
- `apps/desktop/src/platform/windows/screen_capturer/screen_capturer_dxgi.h`：接入光标疑帧有限复核与冷却回探 DXGI的screen_capturer_dxgi逻辑。
- `apps/desktop/src/platform/windows/screen_capturer/screen_capturer_win.cpp`：接入光标疑帧有限复核与冷却回探 DXGI的screen_capturer_win逻辑。
- `apps/desktop/src/platform/windows/screen_capturer/screen_capturer_win.h`：接入光标疑帧有限复核与冷却回探 DXGI的screen_capturer_win逻辑。
- `apps/desktop/src/platform/windows/screen_capturer/wgc_plugin_capturer.h`：接入光标疑帧有限复核与冷却回探 DXGI的wgc_plugin_capturer逻辑。
- `apps/desktop/tests/windows_cursor_probe_test.cpp`：补充或适配光标疑帧有限复核与冷却回探 DXGI回归检查。
- `apps/desktop/xmake/targets.lua`：更新光标疑帧有限复核与冷却回探 DXGI相关的构建与测试目标。
- `docs/Windows自用版同步与验收.md`：更新光标疑帧有限复核与冷却回探 DXGI相关的使用说明与验收条件。
- `scripts/test_windows.ps1`：补充或适配光标疑帧有限复核与冷却回探 DXGI回归检查。
- `progress.md`：追加本轮实施与验证记录。
- 回滚点：`d788a9065293aa8317fa3dd1b0c88bbef37bdc0e`。可用 `git switch -c rollback-c6 d788a9065293aa8317fa3dd1b0c88bbef37bdc0e` 在独立分支恢复本轮之前的状态。

## 2026-12-18 - Task: C7 恢复自建 OTA 三处入口与旧空闲门禁

### What was done

保留自建 version.json、三处红点、SHA-256 校验、复查保留候选、安装器接力及现有空闲门禁。补齐 13 语种更新提示和交互式测试清单，未访问生产机。

### Testing

personal_updater_test、slint_popup_render_test 和主程序隔离联编应通过；下一批补充安装器事务与远控二次确认测试。

### Notes

- `apps/desktop/src/gui/application/application_state.h`：接入恢复自建 OTA 三处入口与旧空闲门禁的application_state逻辑。
- `apps/desktop/src/gui/application/gui_application.cpp`：更新恢复自建 OTA 三处入口与旧空闲门禁相关的界面状态与交互。
- `apps/desktop/src/gui/application/gui_application.h`：更新恢复自建 OTA 三处入口与旧空闲门禁相关的界面状态与交互。
- `apps/desktop/src/gui/assets/localization/localization_data.h`：更新恢复自建 OTA 三处入口与旧空闲门禁相关的桌面翻译数据。
- `apps/desktop/src/gui/features/file_transfer/file_transfer_manager.cpp`：接入恢复自建 OTA 三处入口与旧空闲门禁的file_transfer_manager逻辑。
- `apps/desktop/src/gui/features/file_transfer/file_transfer_manager.h`：接入恢复自建 OTA 三处入口与旧空闲门禁的file_transfer_manager逻辑。
- `apps/desktop/src/gui/features/updater/personal_update_controller.cpp`：接入恢复自建 OTA 三处入口与旧空闲门禁的personal_update_controller逻辑。
- `apps/desktop/src/gui/features/updater/personal_update_controller.h`：接入恢复自建 OTA 三处入口与旧空闲门禁的personal_update_controller逻辑。
- `apps/desktop/src/gui/features/updater/personal_update_core.cpp`：更新恢复自建 OTA 三处入口与旧空闲门禁相关的自建更新状态机。
- `apps/desktop/src/gui/features/updater/personal_update_core.h`：更新恢复自建 OTA 三处入口与旧空闲门禁相关的自建更新状态机。
- `apps/desktop/src/gui/features/updater/personal_update_platform.h`：接入恢复自建 OTA 三处入口与旧空闲门禁的personal_update_platform逻辑。
- `apps/desktop/src/gui/features/updater/personal_update_ui.h`：接入恢复自建 OTA 三处入口与旧空闲门禁的personal_update_ui逻辑。
- `apps/desktop/src/gui/runtime/connection_runtime.cpp`：更新恢复自建 OTA 三处入口与旧空闲门禁相关的会话建立与清理。
- `apps/desktop/src/gui/runtime/gui_runtime.h`：更新恢复自建 OTA 三处入口与旧空闲门禁相关的运行时状态与接线。
- `apps/desktop/src/gui/runtime/lan_runtime.cpp`：更新恢复自建 OTA 三处入口与旧空闲门禁相关的直连会话。
- `apps/desktop/src/gui/runtime/peer_event_handler.cpp`：更新恢复自建 OTA 三处入口与旧空闲门禁相关的连接事件处理。
- `apps/desktop/src/gui/ui/crossdesk_ui.slint`：更新恢复自建 OTA 三处入口与旧空闲门禁相关的界面组件导出。
- `apps/desktop/src/gui/ui/main_window.slint`：更新恢复自建 OTA 三处入口与旧空闲门禁相关的主窗口入口和提示。
- `apps/desktop/src/gui/ui/settings_controls.slint`：接入恢复自建 OTA 三处入口与旧空闲门禁的settings_controls逻辑。
- `apps/desktop/src/gui/ui/ui_localization.h`：更新恢复自建 OTA 三处入口与旧空闲门禁相关的界面文本绑定。
- `apps/desktop/src/platform/windows/gui/application/id_session_router.cpp`：接入恢复自建 OTA 三处入口与旧空闲门禁的id_session_router逻辑。
- `apps/desktop/src/platform/windows/gui/application/local_host_application.cpp`：更新恢复自建 OTA 三处入口与旧空闲门禁相关的本机宿主消息。
- `apps/desktop/src/platform/windows/gui/personal_update_platform.cpp`：接入恢复自建 OTA 三处入口与旧空闲门禁的personal_update_platform逻辑。
- `apps/desktop/tests/personal_updater_test.cpp`：补充或适配恢复自建 OTA 三处入口与旧空闲门禁回归检查。
- `apps/desktop/tests/repository_structure_test.cpp`：补充或适配恢复自建 OTA 三处入口与旧空闲门禁回归检查。
- `apps/desktop/tests/slint_popup_render_test.cpp`：补充或适配恢复自建 OTA 三处入口与旧空闲门禁回归检查。
- `apps/desktop/tests/slint_ui_smoke_test.cpp`：补充或适配恢复自建 OTA 三处入口与旧空闲门禁回归检查。
- `apps/desktop/xmake/options.lua`：更新恢复自建 OTA 三处入口与旧空闲门禁相关的构建参数。
- `apps/desktop/xmake/targets.lua`：更新恢复自建 OTA 三处入口与旧空闲门禁相关的构建与测试目标。
- `docs/Windows自用版同步与验收.md`：更新恢复自建 OTA 三处入口与旧空闲门禁相关的使用说明与验收条件。
- `localization/catalog.json`：更新恢复自建 OTA 三处入口与旧空闲门禁相关的翻译目录与平台映射。
- `scripts/test_windows.ps1`：补充或适配恢复自建 OTA 三处入口与旧空闲门禁回归检查。
- `progress.md`：追加本轮实施与验证记录。
- 回滚点：`96d3b94ab55157223f9bbc07e32ab8dc7577c642`。可用 `git switch -c rollback-c7 96d3b94ab55157223f9bbc07e32ab8dc7577c642` 在独立分支恢复本轮之前的状态。
