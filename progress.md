# 实施记录

## 2026-12-09 - Task: Windows 自用纯净版

### What was done
断开桌面墙入口、任务和画面转换；保留原生交互流、近期记录和分组。停用官方公告、更新请求及推广入口，隔离官方自动工作流。Windows 默认使用自建信令，并迁移旧默认端点。

### Testing
官方 Slint 1.19.1 生成 C++ 成功；版本检查、NSIS 3.11 预处理与差异检查通过。正式桌面链接待固定工具链和子模块依赖准备。

### Notes
回滚点：`4a4723e47`，也可在候选线上逆转本提交。改动文件如下：
- `.agents/plugins/marketplace.json`
- `.claude-plugin/marketplace.json`
- `.github/workflows/build.yml`
- `.github/workflows/release-cli.yml`
- `.github/workflows/release-mcp.yml`
- `.github/workflows/release-mobile.yml`
- `.github/workflows/update-version-json.yml`
- `README.md`
- `apps/desktop/scripts/windows/nsis_script.nsi`
- `apps/desktop/scripts/windows/pkg.ps1`
- `apps/desktop/src/config_center/config_center.cpp`
- `apps/desktop/src/config_center/config_center.h`
- `apps/desktop/src/gui/application/gui_application.cpp`
- `apps/desktop/src/gui/application/gui_application.h`
- `apps/desktop/src/gui/features/settings/settings_manager.cpp`
- `apps/desktop/src/gui/runtime/connection_runtime.cpp`
- `apps/desktop/src/gui/runtime/gui_runtime.cpp`
- `apps/desktop/src/gui/runtime/gui_runtime.h`
- `apps/desktop/src/gui/runtime/peer_event_handler.cpp`
- `apps/desktop/src/gui/runtime/peer_media_callbacks.cpp`
- `apps/desktop/src/gui/runtime/remote_session.h`
- `apps/desktop/src/gui/runtime/runtime_state.h`
- `apps/desktop/src/gui/ui/main_window.slint`
- `apps/desktop/src/platform/windows/gui/application/local_host_application.cpp`
- `apps/desktop/tests/slint_ui_smoke_test.cpp`
- `apps/desktop/xmake/targets.lua`
- `plugins/crossdesk/.claude-plugin/plugin.json`
- `plugins/crossdesk/.codex-plugin/plugin.json`
- `plugins/crossdesk/LICENSE`
- `plugins/crossdesk/logo.png`
- `plugins/crossdesk/skills/crossdesk-build/SKILL.md`
- `plugins/crossdesk/skills/crossdesk-cli/SKILL.md`
- `plugins/crossdesk/skills/crossdesk-mcp/SKILL.md`
- `plugins/crossdesk/skills/crossdesk/SKILL.md`

## 2026-12-09 - Task: 按设备保留会话和隐私屏偏好

### What was done
沿用官方视频 ACK 和分辨率记忆，迁入旧偏好，新增窗口适配、显示器、音频、只看、统计及游戏模式选择。宿主独立保存最近一次确认的隐私屏开关；断线和本机解锁保持现有恢复链。

### Testing
MSVC 独立编译并通过 remote_stream_preferences_test、remote_privacy_preferences_test；Slint 1.19.1 界面生成与客户端版本检查通过。实际屏幕恢复由试验机验收。

### Notes
回滚点：`90afc4711`。改动文件如下：
- `apps/desktop/src/gui/runtime/privacy_preference_request.h`
- `apps/desktop/tests/remote_privacy_preferences_test.cpp`
- `apps/desktop/tests/remote_stream_preferences_test.cpp`
- `apps/desktop/src/config_center/config_center.cpp`
- `apps/desktop/src/config_center/config_center.h`
- `apps/desktop/src/gui/application/gui_application.cpp`
- `apps/desktop/src/gui/application/gui_application.h`
- `apps/desktop/src/gui/features/settings/remote_display_settings_store.cpp`
- `apps/desktop/src/gui/features/settings/remote_display_settings_store.h`
- `apps/desktop/src/gui/runtime/connection_runtime.cpp`
- `apps/desktop/src/gui/runtime/gui_runtime.h`
- `apps/desktop/src/gui/runtime/peer_event_handler.cpp`
- `apps/desktop/src/gui/runtime/privacy_runtime.cpp`
- `apps/desktop/src/gui/runtime/privacy_session_policy.h`
- `apps/desktop/src/gui/ui/stream_window.slint`
- `apps/desktop/src/gui/ui/ui_localization.h`
- `apps/desktop/xmake/targets.lua`

## 2026-12-09 - Task: 核查原生多屏、游戏输入和拖放

### What was done
保留官方相对鼠标、焦点释放、原生文件拖放和多屏分窗。源码确认焦点离开时仍先释放本窗口按键与相对按钮，再清除控制目标；恢复设置仅打开游戏模式选项，实际捕获仍要求在视频上点击。未发现可复现的窄修复依据。收紧 HDR 实现头文件的公开范围，使 WGC 插件边界符合仓库检查。

### Testing
MSVC 构建并运行 `repository_structure_test`，通过。双物理屏切换、游戏切走焦点再返回和目标目录拖放需另用隔离控制端与被控端验收。

### Notes
改动 `apps/desktop/xmake/targets.lua`（消除 HDR 实现路径的公开传递）和 `progress.md`（记录核查）；回滚点 `b0633de15`。
