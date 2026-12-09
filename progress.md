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

## 2026-12-09 - Task: 自建 OTA 与 Windows 制包

### What was done

把自用更新接入原生状态栏；以安装登记校验旧路径、等待原进程退出和服务两级门禁。便携包、Android 补丁号命名和分别构建的标准/CUDA Windows 工作流纳入同一发布工具验证。

### Testing

`python -B scripts/version.py check client` 通过；发布脚本 14 个测试通过（含真实签名 b10 APK）；安装版 x64 已编译，NSIS 3.11 预处理及真实制包通过，安装包和 b10 均通过离线发布预演。四制品及最终测试结果见阶段 2A 交付报告；未对本机生产安装或服务执行安装验收。

### Notes

- `.github/workflows/build-windows.yml`：限制触发，锁定 MiniRTC、AMF 和 CUDA，分别构建两种 Windows 包并记录来源和哈希。
- `apps/desktop/src/gui/application/gui_application.{cpp,h}`、`apps/desktop/src/gui/ui/main_window.slint`：接入红点、静默检查、下载和安装状态。
- `apps/desktop/src/gui/features/updater/personal_update_{controller,core,platform}.*`、`apps/desktop/src/platform/windows/gui/personal_update_platform.cpp`：自建 HTTPS、哈希校验、便携通道和安装目录检查。
- `apps/desktop/src/gui/runtime/privacy_runtime.cpp`：单独避免向 SYSTEM 配置记忆桌面设备对。
- `apps/desktop/src/platform/windows/service/session_helper_shared.h`：修正同一头文件在不同 Windows 目标中的引用路径。
- `apps/desktop/resources/windows/version_info.rcinc`、`apps/desktop/xmake/{options,targets}.lua`、`xmake.lua`：版本资源、自用更新目标以及 MiniRTC 独立测试的依赖。
- `apps/desktop/scripts/windows/{nsis_script.nsi,pkg.ps1,pkg_x64.ps1}`：构建号、输出路径、OTA 原位服务门禁和制包。
- `apps/desktop/tests/{personal_updater_test,repository_structure_test,connection_status_protocol_test}.cpp`、`scripts/test_windows.ps1`：验证更新协议与 Windows 回归，在隔离输出下从源码根目录运行源码契约测试。
- `scripts/publish_ota_release.{py,ps1}`、`scripts/test_publish_ota_release.py`：检查安装包版本、APK 签名和补丁号，拒绝复用 Android versionCode。
- `docs/自用纯净版使用与验收.md`、`progress.md`：操作、验收和本轮记录。
- 回滚点：`682d3cb76` 已保有前三个模块；需要撤回 OTA 时单独回退本提交。尚未推送。
