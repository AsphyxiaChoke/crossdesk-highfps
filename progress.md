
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
