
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
