
## 2026-12-16 - Task: C1 隔离 Windows 官方更新、公告和桌面墙，保留原生连接与近期预览

### What was done

Windows 仅在配置不存在时初始化自建信令 8.138.201.116:9099，保留已配置服务器、仅 IP 模式、原生独立仅观看/连接按钮、分组及普通会话缩略图。设备 ID 临时邀请在此端点显示限制说明，IP 邀请走 LAN。Roughtime 默认为关，可在设置中启用。官方更新开关不再触发下载、检查或安装。

### Testing

隔离 dev x64 Release crossdesk、slint_ui_smoke_test 编译及冒烟通过（c1d.results）。真实配置对象夹具通过首次、重载、既有自建且两个更新开关为真、公用、不可读五项；339 个对象及 PE 未发现官方更新链，注册目录为空，未执行生产联网。git diff --cached --check 通过。

### Notes

- `apps/desktop/src/config_center/config_center.cpp`：更新隔离 Windows 官方更新、公告和桌面墙，保留原生连接与近期预览相关的本地配置。
- `apps/desktop/src/config_center/config_center.h`：更新隔离 Windows 官方更新、公告和桌面墙，保留原生连接与近期预览相关的本地配置。
- `apps/desktop/src/gui/application/gui_application.cpp`：更新隔离 Windows 官方更新、公告和桌面墙，保留原生连接与近期预览相关的界面状态与交互。
- `apps/desktop/src/gui/application/gui_application.h`：更新隔离 Windows 官方更新、公告和桌面墙，保留原生连接与近期预览相关的界面状态与交互。
- `apps/desktop/src/gui/features/clipboard/clipboard_controller.cpp`：更新隔离 Windows 官方更新、公告和桌面墙，保留原生连接与近期预览相关的粘贴目标限制。
- `apps/desktop/src/gui/features/devices/session_device_manager.cpp`：更新隔离 Windows 官方更新、公告和桌面墙，保留原生连接与近期预览相关的按控制端分流与输入管理。
- `apps/desktop/src/gui/runtime/connection_runtime.cpp`：更新隔离 Windows 官方更新、公告和桌面墙，保留原生连接与近期预览相关的会话建立与清理。
- `apps/desktop/src/gui/runtime/gui_runtime.cpp`：更新隔离 Windows 官方更新、公告和桌面墙，保留原生连接与近期预览相关的运行时状态与接线。
- `apps/desktop/src/gui/runtime/gui_runtime.h`：更新隔离 Windows 官方更新、公告和桌面墙，保留原生连接与近期预览相关的运行时状态与接线。
- `apps/desktop/src/gui/runtime/lan_runtime.cpp`：更新隔离 Windows 官方更新、公告和桌面墙，保留原生连接与近期预览相关的直连会话。
- `apps/desktop/src/gui/runtime/peer_event_handler.cpp`：更新隔离 Windows 官方更新、公告和桌面墙，保留原生连接与近期预览相关的连接事件处理。
- `apps/desktop/src/gui/runtime/peer_media_callbacks.cpp`：更新隔离 Windows 官方更新、公告和桌面墙，保留原生连接与近期预览相关的媒体回调。
- `apps/desktop/src/gui/runtime/remote_session.h`：更新隔离 Windows 官方更新、公告和桌面墙，保留原生连接与近期预览相关的会话初始化和状态。
- `apps/desktop/src/gui/runtime/runtime_state.h`：更新隔离 Windows 官方更新、公告和桌面墙，保留原生连接与近期预览相关的运行时字段。
- `apps/desktop/src/gui/ui/main_window.slint`：更新隔离 Windows 官方更新、公告和桌面墙，保留原生连接与近期预览相关的主窗口入口和提示。
- `apps/desktop/src/platform/common/gui/service_status_runtime.cpp`：更新隔离 Windows 官方更新、公告和桌面墙，保留原生连接与近期预览相关的宿主状态的恢复条件。
- `apps/desktop/src/platform/windows/gui/application/local_host_application.cpp`：更新隔离 Windows 官方更新、公告和桌面墙，保留原生连接与近期预览相关的本机宿主消息。
- `apps/desktop/tests/slint_ui_smoke_test.cpp`：补充或适配隔离 Windows 官方更新、公告和桌面墙，保留原生连接与近期预览回归检查。
- `apps/desktop/xmake/targets.lua`：更新隔离 Windows 官方更新、公告和桌面墙，保留原生连接与近期预览相关的构建与测试目标。
- `docs/Windows自用版同步与验收.md`：更新隔离 Windows 官方更新、公告和桌面墙，保留原生连接与近期预览相关的使用说明与验收条件。
- `progress.md`：追加本轮实施与验证记录。
- 回滚点：`68814399692f908403ce3d1a9ada880f809a56c4`。可用 `git switch -c rollback-c1 68814399692f908403ce3d1a9ada880f809a56c4` 在独立分支恢复本轮之前的状态。

## 2026-12-16 - Task: C2 融合原生工具栏与单文件设备偏好，按已确认身份和画面恢复设置

### What was done

按实际信令地址、端口和设备 ID 或认证 LAN 设备 ID 保存。工具栏的隐私、声音、全屏、断开锁屏按字段优先读取，旧 JSON 补缺。会话另记鼠标控制、统计、游戏、随窗口调整分辨率及确认过的显示器。仅支持的主机显示自适应选项。保留原生锁屏回执、错误提示和已锁跳过；仅观看优先。

### Testing

隔离 dev 编译 gui、config_center 成功；remote_stream_preferences_test 通过，包括显式 false、迁移后逐字段补缺、跨服和端口隔离、LAN、144 帧、扩展属性、损坏/8 MiB 超限与写入失败不提交内存。git diff --cached --check 通过。

### Notes

- `apps/desktop/src/config_center/config_center.cpp`：更新融合原生工具栏与单文件设备偏好，按已确认身份和画面恢复设置相关的本地配置。
- `apps/desktop/src/config_center/config_center.h`：更新融合原生工具栏与单文件设备偏好，按已确认身份和画面恢复设置相关的本地配置。
- `apps/desktop/src/gui/application/gui_application.cpp`：更新融合原生工具栏与单文件设备偏好，按已确认身份和画面恢复设置相关的界面状态与交互。
- `apps/desktop/src/gui/application/gui_application.h`：更新融合原生工具栏与单文件设备偏好，按已确认身份和画面恢复设置相关的界面状态与交互。
- `apps/desktop/src/gui/features/settings/remote_device_preference_key.h`：接入融合原生工具栏与单文件设备偏好，按已确认身份和画面恢复设置的remote_device_preference_key逻辑。
- `apps/desktop/src/gui/features/settings/remote_display_settings_store.cpp`：接入融合原生工具栏与单文件设备偏好，按已确认身份和画面恢复设置的remote_display_settings_store逻辑。
- `apps/desktop/src/gui/features/settings/remote_display_settings_store.h`：接入融合原生工具栏与单文件设备偏好，按已确认身份和画面恢复设置的remote_display_settings_store逻辑。
- `apps/desktop/src/gui/runtime/connection_runtime.cpp`：更新融合原生工具栏与单文件设备偏好，按已确认身份和画面恢复设置相关的会话建立与清理。
- `apps/desktop/src/gui/runtime/lan_runtime.cpp`：更新融合原生工具栏与单文件设备偏好，按已确认身份和画面恢复设置相关的直连会话。
- `apps/desktop/src/gui/runtime/peer_event_handler.cpp`：更新融合原生工具栏与单文件设备偏好，按已确认身份和画面恢复设置相关的连接事件处理。
- `apps/desktop/src/gui/ui/stream_window.slint`：更新融合原生工具栏与单文件设备偏好，按已确认身份和画面恢复设置相关的会话窗口控件。
- `apps/desktop/src/gui/ui/ui_localization.h`：更新融合原生工具栏与单文件设备偏好，按已确认身份和画面恢复设置相关的界面文本绑定。
- `apps/desktop/tests/remote_stream_preferences_test.cpp`：补充或适配融合原生工具栏与单文件设备偏好，按已确认身份和画面恢复设置回归检查。
- `apps/desktop/xmake/targets.lua`：更新融合原生工具栏与单文件设备偏好，按已确认身份和画面恢复设置相关的构建与测试目标。
- `docs/Windows自用版同步与验收.md`：更新融合原生工具栏与单文件设备偏好，按已确认身份和画面恢复设置相关的使用说明与验收条件。
- `progress.md`：追加本轮实施与验证记录。
- 回滚点：`8a3d6a6bb65f3df9306eb9914013bb3d040d392e`。可用 `git switch -c rollback-c2 8a3d6a6bb65f3df9306eb9914013bb3d040d392e` 在独立分支恢复本轮之前的状态。

## 2026-12-16 - Task: C3 沿用 Ctrl+Alt+Enter 退出游戏，独立 4 ms 捕获并在边沿前复核

### What was done

Esc 按下和抬起透传。Ctrl+Alt+Enter 或工具栏显式退出会关闭模式并保存；切窗、失焦、阻断和断线只释放捕获。每个 Windows 活跃窗口独立申请 1 ms 时钟精度，以 4 ms 合并位移，边沿前冲刷并检查键盘退出。C4 验收沿用原生标题栏及工具栏，画面设置只增加 C2 自适应勾选。

### Testing

dev GUI、windows_game_mouse_batch_test、windows_keyboard_capturer_test（80 场景）、Slint stream/popup 通过。真实按键队列和共用判定覆盖 Esc、普通/扩展 Enter、重复、溢出恢复、阻断及点击/滚轮边沿。Slint 相对量补丁 SHA-256 362c338d4bccc388cc96810c0b54e635bc12ba6a183dfecec92572da51cba776，包清单启用释放清理。标题栏、工作区适配、原生快捷键与上游一致。实际硬件时延、Win10/11 多屏交互待实机。

### Notes

- `apps/desktop/src/gui/application/gui_application.cpp`：更新沿用 Ctrl+Alt+Enter 退出游戏，独立 4 ms 捕获并在边沿前复核相关的界面状态与交互。
- `apps/desktop/src/gui/application/gui_application.h`：更新沿用 Ctrl+Alt+Enter 退出游戏，独立 4 ms 捕获并在边沿前复核相关的界面状态与交互。
- `apps/desktop/src/gui/features/input/game_mode_enter.h`：接入沿用 Ctrl+Alt+Enter 退出游戏，独立 4 ms 捕获并在边沿前复核的game_mode_enter逻辑。
- `apps/desktop/src/gui/features/input/game_mouse_motion_batch.h`：接入沿用 Ctrl+Alt+Enter 退出游戏，独立 4 ms 捕获并在边沿前复核的game_mouse_motion_batch逻辑。
- `apps/desktop/src/gui/features/input/keyboard_controller.cpp`：接入沿用 Ctrl+Alt+Enter 退出游戏，独立 4 ms 捕获并在边沿前复核的keyboard_controller逻辑。
- `apps/desktop/src/gui/features/input/keyboard_controller.h`：接入沿用 Ctrl+Alt+Enter 退出游戏，独立 4 ms 捕获并在边沿前复核的keyboard_controller逻辑。
- `apps/desktop/src/platform/windows/gui/scoped_high_res_timer_period.h`：接入沿用 Ctrl+Alt+Enter 退出游戏，独立 4 ms 捕获并在边沿前复核的scoped_high_res_timer_period逻辑。
- `apps/desktop/tests/slint_popup_render_test.cpp`：补充或适配沿用 Ctrl+Alt+Enter 退出游戏，独立 4 ms 捕获并在边沿前复核回归检查。
- `apps/desktop/tests/windows_game_mouse_batch_test.cpp`：补充或适配沿用 Ctrl+Alt+Enter 退出游戏，独立 4 ms 捕获并在边沿前复核回归检查。
- `apps/desktop/xmake/targets.lua`：更新沿用 Ctrl+Alt+Enter 退出游戏，独立 4 ms 捕获并在边沿前复核相关的构建与测试目标。
- `deps/thirdparty/slint/patches/1.19.1-relative-mouse-handoff.patch`：调整释放捕获时的相对位移清理。
- `deps/thirdparty/slint/xmake.lua`：更新沿用 Ctrl+Alt+Enter 退出游戏，独立 4 ms 捕获并在边沿前复核相关的构建依赖。
- `docs/Windows自用版同步与验收.md`：更新沿用 Ctrl+Alt+Enter 退出游戏，独立 4 ms 捕获并在边沿前复核相关的使用说明与验收条件。
- `scripts/test_windows.ps1`：补充或适配沿用 Ctrl+Alt+Enter 退出游戏，独立 4 ms 捕获并在边沿前复核回归检查。
- `progress.md`：追加本轮实施与验证记录。
- 回滚点：`af19ec53da16787ee744caa58c5e1f1bae8697ed`。可用 `git switch -c rollback-c3 af19ec53da16787ee744caa58c5e1f1bae8697ed` 在独立分支恢复本轮之前的状态。

## 2026-12-16 - Task: C5 锁屏隐私逐次回执、首帧门禁与多控分屏

### What was done

Windows 被控端按首次认证的默认值、设备历史与当次权限裁决自动开启。每个动作单独核对管道排空回执；安全桌面锁存隔离屏障，换代、断开和多控变动先结清原设备急停。主副屏按订阅分发，普通帧都受隔离门禁。Windows 及未识别目标不自动补发开启；仅控制端有旧开启记录时需手动开启一次。

### Testing

隔离 dev 中 crossdesk、crossdesk_service 构建及 remote_privacy_preferences_test 通过。p5 以本次源码抽取生产路径，cross、boundaries 两夹具均通过，覆盖重锁、LAN 首次快照、A/B 急停、主机首帧及命名管道半帧；最终 20 轮在干净候选复验。git diff --cached --check 通过。真实多机及 Android 互通未验。

### Notes

- `apps/desktop/src/gui/application/gui_application.cpp`：更新锁屏隐私逐次回执、首帧门禁与多控分屏相关的界面状态与交互。
- `apps/desktop/src/gui/features/devices/display_window_capture.cpp`：接入锁屏隐私逐次回执、首帧门禁与多控分屏的display_window_capture逻辑。
- `apps/desktop/src/gui/features/devices/session_device_manager.cpp`：更新锁屏隐私逐次回执、首帧门禁与多控分屏相关的按控制端分流与输入管理。
- `apps/desktop/src/gui/runtime/connection_runtime.cpp`：更新锁屏隐私逐次回执、首帧门禁与多控分屏相关的会话建立与清理。
- `apps/desktop/src/gui/runtime/device_trust_runtime.cpp`：接入锁屏隐私逐次回执、首帧门禁与多控分屏的device_trust_runtime逻辑。
- `apps/desktop/src/gui/runtime/gui_runtime.h`：更新锁屏隐私逐次回执、首帧门禁与多控分屏相关的运行时状态与接线。
- `apps/desktop/src/gui/runtime/local_host_status.h`：接入锁屏隐私逐次回执、首帧门禁与多控分屏的local_host_status逻辑。
- `apps/desktop/src/gui/runtime/peer_event_handler.cpp`：更新锁屏隐私逐次回执、首帧门禁与多控分屏相关的连接事件处理。
- `apps/desktop/src/gui/runtime/peer_event_handler.h`：更新锁屏隐私逐次回执、首帧门禁与多控分屏相关的连接事件处理。
- `apps/desktop/src/gui/runtime/privacy_preference_request.h`：接入锁屏隐私逐次回执、首帧门禁与多控分屏的privacy_preference_request逻辑。
- `apps/desktop/src/gui/runtime/privacy_runtime.cpp`：接入锁屏隐私逐次回执、首帧门禁与多控分屏的privacy_runtime逻辑。
- `apps/desktop/src/gui/runtime/privacy_session_policy.h`：接入锁屏隐私逐次回执、首帧门禁与多控分屏的privacy_session_policy逻辑。
- `apps/desktop/src/platform/windows/gui/application/local_host_application.cpp`：更新锁屏隐私逐次回执、首帧门禁与多控分屏相关的本机宿主消息。
- `apps/desktop/src/platform/windows/gui/runtime/windows_service_runtime.cpp`：接入锁屏隐私逐次回执、首帧门禁与多控分屏的windows_service_runtime逻辑。
- `apps/desktop/src/platform/windows/service/local_host_attachment.h`：接入锁屏隐私逐次回执、首帧门禁与多控分屏的local_host_attachment逻辑。
- `apps/desktop/src/platform/windows/service/local_host_channel.cpp`：接入锁屏隐私逐次回执、首帧门禁与多控分屏的local_host_channel逻辑。
- `apps/desktop/src/platform/windows/service/local_host_channel.h`：接入锁屏隐私逐次回执、首帧门禁与多控分屏的local_host_channel逻辑。
- `apps/desktop/src/platform/windows/service/service_query_worker.h`：接入锁屏隐私逐次回执、首帧门禁与多控分屏的service_query_worker逻辑。
- `apps/desktop/src/privacy/privacy_controller.cpp`：接入锁屏隐私逐次回执、首帧门禁与多控分屏的privacy_controller逻辑。
- `apps/desktop/src/privacy/privacy_controller.h`：接入锁屏隐私逐次回执、首帧门禁与多控分屏的privacy_controller逻辑。
- `apps/desktop/tests/remote_privacy_preferences_test.cpp`：补充或适配锁屏隐私逐次回执、首帧门禁与多控分屏回归检查。
- `apps/desktop/xmake/targets.lua`：更新锁屏隐私逐次回执、首帧门禁与多控分屏相关的构建与测试目标。
- `docs/Windows自用版同步与验收.md`：更新锁屏隐私逐次回执、首帧门禁与多控分屏相关的使用说明与验收条件。
- `scripts/test_windows.ps1`：补充或适配锁屏隐私逐次回执、首帧门禁与多控分屏回归检查。
- `progress.md`：追加本轮实施与验证记录。
- 回滚点：`dcc8a4d7323d662de4b2e17d69fae5386c0743b6`。可用 `git switch -c rollback-c5 dcc8a4d7323d662de4b2e17d69fae5386c0743b6` 在独立分支恢复本轮之前的状态。

## 2026-12-16 - Task: C6 自建更新常驻入口、复查保留与安装接力

### What was done

主菜单的关于页可用键盘检查与重试，启动静默检查独立于信令。复查失败保留已核实的新版与三处红点；已验证的下载不被复查替换。安装前核对会话和传输、服务状态、注册归属及托管宿主回执，便携版打开下载目录。关于页按实宽换行，更新主按钮按实际字体留宽。

### Testing

dev 安装版客户端编译、personal_updater_test、Slint smoke/popup 和 repository_structure_test 通过，翻译资源 1354 条校验通过。隔离夹具使用本地模拟清单与下载，13 组接力、HTTP 503 与坏 JSON 保留、已下载复查、12 语言浅深两页 48 帧像素检查和间隙点击通过。双渠道在最终副本复验。

### Notes

- `apps/desktop/src/gui/application/application_state.h`：接入自建更新常驻入口、复查保留与安装接力的application_state逻辑。
- `apps/desktop/src/gui/application/gui_application.cpp`：更新自建更新常驻入口、复查保留与安装接力相关的界面状态与交互。
- `apps/desktop/src/gui/application/gui_application.h`：更新自建更新常驻入口、复查保留与安装接力相关的界面状态与交互。
- `apps/desktop/src/gui/assets/localization/localization_data.h`：更新自建更新常驻入口、复查保留与安装接力相关的桌面翻译数据。
- `apps/desktop/src/gui/features/file_transfer/file_transfer_manager.cpp`：接入自建更新常驻入口、复查保留与安装接力的file_transfer_manager逻辑。
- `apps/desktop/src/gui/features/file_transfer/file_transfer_manager.h`：接入自建更新常驻入口、复查保留与安装接力的file_transfer_manager逻辑。
- `apps/desktop/src/gui/features/updater/personal_update_controller.cpp`：接入自建更新常驻入口、复查保留与安装接力的personal_update_controller逻辑。
- `apps/desktop/src/gui/features/updater/personal_update_controller.h`：接入自建更新常驻入口、复查保留与安装接力的personal_update_controller逻辑。
- `apps/desktop/src/gui/features/updater/personal_update_core.cpp`：更新自建更新常驻入口、复查保留与安装接力相关的自建更新状态机。
- `apps/desktop/src/gui/features/updater/personal_update_core.h`：更新自建更新常驻入口、复查保留与安装接力相关的自建更新状态机。
- `apps/desktop/src/gui/features/updater/personal_update_platform.h`：接入自建更新常驻入口、复查保留与安装接力的personal_update_platform逻辑。
- `apps/desktop/src/gui/features/updater/personal_update_ui.h`：接入自建更新常驻入口、复查保留与安装接力的personal_update_ui逻辑。
- `apps/desktop/src/gui/runtime/connection_runtime.cpp`：更新自建更新常驻入口、复查保留与安装接力相关的会话建立与清理。
- `apps/desktop/src/gui/runtime/gui_runtime.h`：更新自建更新常驻入口、复查保留与安装接力相关的运行时状态与接线。
- `apps/desktop/src/gui/runtime/lan_runtime.cpp`：更新自建更新常驻入口、复查保留与安装接力相关的直连会话。
- `apps/desktop/src/gui/runtime/peer_event_handler.cpp`：更新自建更新常驻入口、复查保留与安装接力相关的连接事件处理。
- `apps/desktop/src/gui/ui/crossdesk_ui.slint`：更新自建更新常驻入口、复查保留与安装接力相关的界面组件导出。
- `apps/desktop/src/gui/ui/main_window.slint`：更新自建更新常驻入口、复查保留与安装接力相关的主窗口入口和提示。
- `apps/desktop/src/gui/ui/settings_controls.slint`：接入自建更新常驻入口、复查保留与安装接力的settings_controls逻辑。
- `apps/desktop/src/gui/ui/ui_localization.h`：更新自建更新常驻入口、复查保留与安装接力相关的界面文本绑定。
- `apps/desktop/src/platform/windows/gui/application/id_session_router.cpp`：接入自建更新常驻入口、复查保留与安装接力的id_session_router逻辑。
- `apps/desktop/src/platform/windows/gui/application/local_host_application.cpp`：更新自建更新常驻入口、复查保留与安装接力相关的本机宿主消息。
- `apps/desktop/src/platform/windows/gui/personal_update_platform.cpp`：接入自建更新常驻入口、复查保留与安装接力的personal_update_platform逻辑。
- `apps/desktop/tests/personal_updater_test.cpp`：补充或适配自建更新常驻入口、复查保留与安装接力回归检查。
- `apps/desktop/tests/repository_structure_test.cpp`：补充或适配自建更新常驻入口、复查保留与安装接力回归检查。
- `apps/desktop/tests/slint_popup_render_test.cpp`：补充或适配自建更新常驻入口、复查保留与安装接力回归检查。
- `apps/desktop/tests/slint_ui_smoke_test.cpp`：补充或适配自建更新常驻入口、复查保留与安装接力回归检查。
- `apps/desktop/xmake/options.lua`：更新自建更新常驻入口、复查保留与安装接力相关的构建参数。
- `apps/desktop/xmake/targets.lua`：更新自建更新常驻入口、复查保留与安装接力相关的构建与测试目标。
- `docs/Windows自用版同步与验收.md`：更新自建更新常驻入口、复查保留与安装接力相关的使用说明与验收条件。
- `localization/catalog.json`：更新自建更新常驻入口、复查保留与安装接力相关的翻译目录与平台映射。
- `scripts/test_windows.ps1`：补充或适配自建更新常驻入口、复查保留与安装接力回归检查。
- `progress.md`：追加本轮实施与验证记录。
- 回滚点：`a27ee46761e60ab2673af476658c6b17bce441ab`。可用 `git switch -c rollback-c6 a27ee46761e60ab2673af476658c6b17bce441ab` 在独立分支恢复本轮之前的状态。

## 2026-12-16 - Task: C7 原位安装事务、独立卸载与离线发布校验

### What was done

安装助手独占程序目录，修复脚本和卸载器纳入同一次替换；系统解锁 DLL 先独占检查和同卷备份，程序失败时恢复。服务查询异常中止，保留原禁用状态，恢复不完整时禁止重启。卸载由服务程序处理。发布器核对实包完整路径、内外版本及渠道，拒绝官方更新器。自用接力错误码 43 为初始化失败、44 为停服或等待失败、45 为文件失败；42 需修复服务，46 需手动启动 GUI。

### Testing

隔离 dev 编译助手、服务和客户端；NSIS 3.11 /PPO 和实包通过，7-Zip l/t 实测 $PLUGINSDIR/payload 布局。离线发布器单测 18/18 及开发安装包 dry-run 通过。nsis-dev 17 个隔离案例通过：真实文件操作，服务及系统路径替身，首次 SCM 异常零停服，禁用 4→4，六类文件故障旧 SHA 全等，无临时残留；额外 C++ 注册探针核错路径和策略。未操作真实系统服务或 DLL。

### Notes

- `apps/desktop/resources/windows/version_info.rcinc`：接入原位安装事务、独立卸载与离线发布校验的version_info逻辑。
- `apps/desktop/scripts/windows/installer_languages.nsh`：接入原位安装事务、独立卸载与离线发布校验的installer_languages逻辑。
- `apps/desktop/scripts/windows/nsis_script.nsi`：更新原位安装事务、独立卸载与离线发布校验相关的安装接力与回退。
- `apps/desktop/scripts/windows/pkg.ps1`：更新原位安装事务、独立卸载与离线发布校验相关的安装清单与版本校验。
- `apps/desktop/scripts/windows/pkg_x64.ps1`：接入原位安装事务、独立卸载与离线发布校验的pkg_x64逻辑。
- `apps/desktop/src/platform/windows/installer/install_files.cpp`：更新原位安装事务、独立卸载与离线发布校验相关的安装目录事务。
- `apps/desktop/src/platform/windows/service/main.cpp`：接入原位安装事务、独立卸载与离线发布校验的main逻辑。
- `apps/desktop/src/platform/windows/service/service_host.cpp`：接入原位安装事务、独立卸载与离线发布校验的service_host逻辑。
- `apps/desktop/src/platform/windows/service/service_host.h`：接入原位安装事务、独立卸载与离线发布校验的service_host逻辑。
- `apps/desktop/src/platform/windows/service/session_helper_shared.h`：接入原位安装事务、独立卸载与离线发布校验的session_helper_shared逻辑。
- `docs/UPDATER.md`：接入原位安装事务、独立卸载与离线发布校验的UPDATER逻辑。
- `docs/Windows自用版同步与验收.md`：更新原位安装事务、独立卸载与离线发布校验相关的使用说明与验收条件。
- `localization/catalog.json`：更新原位安装事务、独立卸载与离线发布校验相关的翻译目录与平台映射。
- `scripts/publish_ota_release.ps1`：更新原位安装事务、独立卸载与离线发布校验相关的安装包清单与版本门禁。
- `scripts/publish_ota_release.py`：更新原位安装事务、独立卸载与离线发布校验相关的安装包清单与版本门禁。
- `scripts/test_publish_ota_release.py`：补充或适配原位安装事务、独立卸载与离线发布校验回归检查。
- `progress.md`：追加本轮实施与验证记录。
- 回滚点：`715cd9de7a1642d55c69a4f154c4fbf04a117976`。可用 `git switch -c rollback-c7 715cd9de7a1642d55c69a4f154c4fbf04a117976` 在独立分支恢复本轮之前的状态。

## 2026-12-16 - Task: C8 固定 1.7.12 与 MiniRTC 的标准和 CUDA 双渠道工作流

### What was done

工作流锁定 1.7.12、MiniRTC ff248d3724b8、指定 AMF 和 CUDA 12.6.3。标准与 CUDA 两个任务分别构建安装和便携，独立目录与缓存，核验 nsProcess 哈希和 WGC 七项导出，附版本来源、SHA-256 与离线预演。仅实施分支、multi-monitor-tabs 和手动入口触发自用 Windows 构建；官方发布手动触发。

### Testing

隔离 dev 的 TURN 测试编译和运行、版本及翻译检查通过；解析四份 YAML、四个内嵌 PowerShell 块和四个脚本均通过，git diff --cached --check 688143996 通过。双渠道标准版在本提交落定后从独立干净副本验收，结果记录在阶段 2A 报告。未运行远端工作流或 CUDA 实编。

### Notes

- `.github/workflows/build-cli.yml`：调整固定 1.7.12 与 MiniRTC 的标准和 CUDA 双渠道工作流构建触发和发布范围。
- `.github/workflows/build-mcp.yml`：调整固定 1.7.12 与 MiniRTC 的标准和 CUDA 双渠道工作流构建触发和发布范围。
- `.github/workflows/build-windows.yml`：调整固定 1.7.12 与 MiniRTC 的标准和 CUDA 双渠道工作流构建触发和发布范围。
- `.github/workflows/build.yml`：调整固定 1.7.12 与 MiniRTC 的标准和 CUDA 双渠道工作流构建触发和发布范围。
- `docs/Windows自用版同步与验收.md`：更新固定 1.7.12 与 MiniRTC 的标准和 CUDA 双渠道工作流相关的使用说明与验收条件。
- `xmake.lua`：更新固定 1.7.12 与 MiniRTC 的标准和 CUDA 双渠道工作流相关的构建依赖。
- `progress.md`：追加本轮实施与验证记录。
- 回滚点：`5a88ce09a7e27805467b74ead649e24aa390ad85`。可用 `git switch -c rollback-c8 5a88ce09a7e27805467b74ead649e24aa390ad85` 在独立分支恢复本轮之前的状态。

## 2026-12-16 - Task: C8 双渠道冒烟门禁复核

### What was done

将双渠道冒烟中的下载进度校验绑定到 C6 自建更新实际使用的独立翻译键，保留中英文精确文本和十二种语言非空断言。

### Testing

首轮干净便携副本成功复现下载文案键不符，隔离 dev 重新编译及运行 slint_ui_smoke_test 通过（fix6.results）。最终安装版及便携版从含本次校验的同一干净提交重建，结果归入阶段 2A 报告。

### Notes

- `apps/desktop/tests/slint_ui_smoke_test.cpp`：校验自建下载进度键。
- `progress.md`：追加双渠道门禁复核记录。
- 回滚点：C8 之前的 `5a88ce09a7e27805467b74ead649e24aa390ad85`，执行 `git switch -c rollback-c8-check 5a88ce09a7e27805467b74ead649e24aa390ad85`。

## 2026-12-16 - Task: 3AB-01 以挂起读取的实际结果裁决隐私开启

### What was done

本轮回执有效后，开启前先在收件锁内撤销挂起的控制管道读取。只有确认空读已撤销且管道无未读数据才能提交；已完成的读取和半帧继续等解包。

### Testing

隔离 r1/probe：X1off 完整关闭 7 立即裁决 0/120 次启动、等入箱 0/20；不关闭 20/20 各启动一次。遮盖 X1 四种调度各 120 次均零启动。boundaries 与新增交替撤读/完整写入的 remote_privacy_preferences_test 编译运行通过。

### Notes

- `apps/desktop/src/platform/windows/service/local_host_channel.h`：按实际异步读结果与未读字节判定排空。
- `apps/desktop/src/platform/windows/service/local_host_channel.cpp`：公布当前读操作，撤销后按原连接重挂。
- `apps/desktop/tests/remote_privacy_preferences_test.cpp`：真管道交替验证撤读与写入先行。
- `docs/Windows自用版同步与验收.md`：补充 3AB-01 的使用与验收条件。
- `progress.md`：追加本轮复验与回滚记录。
- 回滚点：`2fe9916857ca89e980079d7ceec0d9eb0e6c2e78`，可执行 `git switch -c rollback-3ab-01 2fe9916857ca89e980079d7ceec0d9eb0e6c2e78` 查看本次修补前的状态。

## 2026-12-16 - Task: 3AB-02 执行绝对定位前复核当前屏幕订阅

### What was done

带屏号的绝对定位按执行时的控制者订阅裁决，已关闭分窗的旧定位直接丢弃。无屏号输入仍走本人主屏，鼠标抬起沿用按钮归属校验。

### Testing

隔离 r1/probe/final-probes/routing/run.log：真实派发队列中关窗前排队、退订后执行的定位 20/20 丢弃，均未改投其他屏；屏 1 仅剩 B，A 下一次默认定位为屏 0。

### Notes

- `apps/desktop/src/gui/runtime/peer_data_callbacks.cpp`：实际派发前以当前控制者的 Wants 校验显式目标。
- `docs/Windows自用版同步与验收.md`：补充 3AB-02 的使用与验收条件。
- `progress.md`：追加本轮复验与回滚记录。
- 回滚点：`e124b6551ab77646bd57960278990a5c30a4717b`，可执行 `git switch -c rollback-3ab-02 e124b6551ab77646bd57960278990a5c30a4717b` 查看本次修补前的状态。

## 2026-12-16 - Task: 3AB-03 隐私拓扑恢复结束后再处理原显示模式

### What was done

最后断开先登记隐私恢复。拓扑恢复挂起时保留模式记录和断开代次，普通与强制恢复都推迟到稳定后，再核验实际设备和当前模式。

### Testing

隔离 r1/probe/final-probes/modes/run.log：R2c 后端 stopping 和 recovery_pending 同时为 1，常规及强制恢复写入均为 0，文件与内存记录保留；稳定后一次恢复至 1920×1080 并结清。R2a/b 锁屏、拔屏、换屏延迟，原屏恢复；用户改为 1600×900 时写入 0。

### Notes

- `apps/desktop/src/privacy/privacy_controller.h`：同锁读取后端恢复待办状态，覆盖清理重试。
- `apps/desktop/src/gui/runtime/connection_runtime.cpp`：登记隐私恢复后才发布末次断开代次。
- `apps/desktop/src/gui/runtime/display_resolution_runtime.cpp`：恢复交接前保留记录及初始设置。
- `docs/Windows自用版同步与验收.md`：补充 3AB-03 的使用与验收条件。
- `progress.md`：追加本轮复验与回滚记录。
- 回滚点：`55fe1086976435790cc256d88d6e11e650b0a870`，可执行 `git switch -c rollback-3ab-03 55fe1086976435790cc256d88d6e11e650b0a870` 查看本次修补前的状态。

## 2026-12-16 - Task: A-M01 按屏更新本地分辨率，拒绝覆盖不完整的显示数组

### What was done

分辨率按 display_key 更新原数组。保留其他屏和当前屏的扩展属性，清除物理尺寸只删除宽高；原数组未完整解析或新增屏超过 32 条时拒写，已存设置保持不变。

### Testing

隔离 r1/probe 中 c2 与 remote_stream_preferences_test 编译运行通过。A.extra、B.extra、B.pixel_size.future 均保留，损坏 A 与有效 B 组合 written=0、retained_B=1，文件逐字节和内存状态不变；真文件锁拒写、解锁重试和清可选尺寸再开通过。

### Notes

- `apps/desktop/src/gui/features/settings/remote_display_settings_store.cpp`：按已验证顺序只合并目标尺寸，保留嵌套扩展并阻止未解析数组被覆盖。
- `apps/desktop/tests/remote_stream_preferences_test.cpp`：覆盖双屏、清物理尺寸重开及混合损坏拒写。
- `docs/Windows自用版同步与验收.md`：补充 A-M01 的使用与验收条件。
- `progress.md`：追加本轮复验与回滚记录。
- 回滚点：`691e8c95e7d02a80a495951111defaed9e6d7cd0`，可执行 `git switch -c rollback-a-m01 691e8c95e7d02a80a495951111defaed9e6d7cd0` 查看本次修补前的状态。

## 2026-12-16 - Task: A-M02 粘贴回执等待期间即时响应游戏退出键

### What was done

Windows 等待粘贴回执时，Ctrl+Alt+Enter 按当前已按键及队列中的修饰键变化立即退出；普通 Enter 与小键盘 Enter 分开消费连发和抬起。已排队的普通 Enter 按原顺序回放。

### Testing

隔离 r1/probe/final-probes/c3/run.log：普通及扩展 Enter × 点击和滚轮，4/4 回执前停捕获并仅记一次关闭；额外点击、滚轮、dx=11 均为 0。已按住按钮配对释放、先前普通 Enter 与 Esc、已排队 Ctrl 抬起、Shift/Win 排除、被动结束及隐私切换均通过。

### Notes

- `apps/desktop/src/gui/features/input/keyboard_controller.cpp`：在粘贴队列前判定本地退出，已判定的普通 Enter 回放时不再判定。
- `docs/Windows自用版同步与验收.md`：补充 A-M02 的使用与验收条件。
- `progress.md`：追加本轮复验与回滚记录。
- 回滚点：`25a8360e960346e934b8899d70761b2d5470dde2`，可执行 `git switch -c rollback-a-m02 25a8360e960346e934b8899d70761b2d5470dde2` 查看本次修补前的状态。

## 2026-12-16 - Task: C8-M01 在暂存前拒绝 Windows 同版本键重复发布

### What was done

发布器在暂存前拒绝当前渠道的相同版本键，即使 SHA-256 一致也保留上一版回滚清单。

### Testing

隔离 r1/ota-before.log 先复现同包重试未抛错；r1/ota.log 离线发布器 19/19 通过。两渠道 .32→.1 后双渠道和便携单独重试都仅检查，两份清单字节未变，执行 --rollback 恢复 1.7.10 / 20261214.32。

### Notes

- `scripts/publish_ota_release.py`：同版号在创建暂存之前直接拒绝。
- `scripts/test_publish_ota_release.py`：临时目录执行实际提交、重复提交拒绝和双渠道回滚。
- `docs/Windows自用版同步与验收.md`：补充 C8-M01 的使用与验收条件。
- `progress.md`：追加本轮复验与回滚记录。
- 回滚点：`182d913d0136a4cd7c167d593f22d01dfe299a0a`，可执行 `git switch -c rollback-c8-m01 182d913d0136a4cd7c167d593f22d01dfe299a0a` 查看本次修补前的状态。

## 2026-12-16 - Task: 3AB-03b 覆盖空闲检查途中末次断开的恢复交接

### What was done

空闲检查与末次断开交错时，以取得显示锁后的恢复状态为准；延迟期间断开代次仍可立即重试。

### Testing

在 r1/final/final-probes/interleave/run.log 固定末次断开发生于查询空闲控制者时，先复现 mode_writes=1、record_empty=1。修补后 r1/probe/final-probes 的 interleave 与 modes 均为恢复中 0 写、记录保留，强制路径 0 写；稳定后恢复 1 次并清记录。

### Notes

- `apps/desktop/src/gui/runtime/display_resolution_runtime.cpp`：取得原生显示锁后判断恢复状态，再消费断开代次并安排重试。
- `docs/Windows自用版同步与验收.md`：补充 3AB-03b 的使用与验收条件。
- `progress.md`：追加本轮复验与回滚记录。
- 回滚点：`13d7c66cc85b6349228987133829ca9dbb3cfe80`，可执行 `git switch -c rollback-3ab-03b 13d7c66cc85b6349228987133829ca9dbb3cfe80` 查看本次修补前的状态。

## 2026-12-16 - Task: 3AB-03 托管宿主等待前端隐私拓扑恢复

### What was done

前端在附着和隐私恢复状态变化时上报。宿主以空控制者列表序号等候当前前端确认；本机或前端尚未恢复时，普通和强制路径均保留断开代次与记录。拆离清除等待，旧前端不要求新回报。

### Testing

隔离根 `D:\CrossDesk-stage2-verify\sync-v1712-win\r2-fix`。原 `mirrored` 探针先复现 1 写并清账（退出 2）；重新抽取源码、编译后 5/5 通过。旧序号回报和前端停止中，普通与强制恢复均 0 写、0 次设备复核、内存记录及磁盘原文保留。稳定后两路径分别恢复 1920×1080 恰 1 次并清账；拆离无最终回报也结清，换屏保留至原屏返回，用户改为 1600×900 后不覆盖。`modes`、`interleave`、`cross`、`boundaries` 通过。Windows x64 Release `gui` 编译通过，隐私偏好及真实管道、托管策略、服务鼠标 IPC、服务生命周期、连接状态、远端流偏好 6/6 编译运行通过。详见 `mirror.log`、`proof/final-probes` 和 `unit-results.log`。双实例为进程内双控制器、模拟显示设备及真实恢复文件。

### Notes

- `apps/desktop/src/gui/runtime/local_host_status.h`：独立记录当前前端的拓扑挂起和控制者序号，拒收旧序号和无效字段。
- `apps/desktop/src/gui/runtime/gui_runtime.h`：缓存前端上次成功发送的恢复状态。
- `apps/desktop/src/platform/windows/gui/application/local_host_application.cpp`：在现有握手、状态消息和末次断开间交接，按附着代次发送并在拆离时清理。
- `apps/desktop/src/gui/runtime/display_resolution_runtime.cpp`：首次处理和取得显示锁后均核对本机与前端的恢复状态。
- `apps/desktop/tests/remote_privacy_preferences_test.cpp`：覆盖旧前端、过期序号、错误字段、同序号稳定回报及拆离。
- `docs/Windows自用版同步与验收.md`：补充 Windows 托管场景的恢复和兼容条件。
- `progress.md`：追加本轮修补、复验与回滚记录。
- 回滚点：`94ec44a260dcd74073d0988ba1de6f72b5d4c5c2`；可执行 `git switch -c rollback-3ab03-managed 94ec44a260dcd74073d0988ba1de6f72b5d4c5c2` 查看修补前状态。
