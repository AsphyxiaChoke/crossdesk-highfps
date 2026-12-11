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

## 2026-12-10 - Task: 修补 Windows 第 1 轮终审问题

### What was done

- 收紧真实连接的隐私恢复和按目标保存的远控设置，修正旧版迁移。
- 在 OTA 接入、提权和覆写之间移交升级门禁，发布前核验真实包类型、负载和生产证书。
- 保留 Windows 专用发包入口并同步仓库导航。

### Testing

- `scripts.test_publish_ota_release` 两种形态均 16 项通过、零跳过；`scripts/version.py check client` 和 NSIS 3.11 `/PPO` 通过。
- 完整制包、Windows C++ 矩阵及证据归档见本轮交付报告；不在运行中的生产安装上执行升级。

### Notes

- `.github/workflows/build-cli.yml`：移除无范围的 push 触发，保留手动、复用和 PR。
- `.github/workflows/build-mcp.yml`：移除无范围的 push 触发。
- `.github/workflows/build-windows.yml`：增加目标发布分支和发布验包依赖检查。
- `README.md`：移除桌面墙和赞助引导，保留署名及许可证。
- `README_JA.md`：同步日文版入口和有效的功能说明。
- `README_RU.md`：同步俄文版入口和有效的功能说明。
- `README_ZH.md`：同步中文版入口和有效的功能说明。
- `apps/desktop/scripts/windows/nsis_script.nsi`：禁止跳过、检查负载写入、接管升级门禁、按旧状态尝试恢复服务，并直接启动新版。
- `apps/desktop/src/gui/application/gui_application.cpp`：等待空闲确认并负责交接结束，同时同步只看权限。
- `apps/desktop/src/gui/application/gui_application.h`：保存宿主交接请求和超时。
- `apps/desktop/src/gui/features/file_transfer/file_transfer_manager.cpp`：在传输入口执行交接门禁。
- `apps/desktop/src/gui/features/settings/remote_device_preference_key.h`：统一实际信令端点键与 LAN 设备键。
- `apps/desktop/src/gui/features/settings/remote_display_settings_store.cpp`：拒绝归属不明的迁移记录与未确认的视频三元组，修正游戏值。
- `apps/desktop/src/gui/features/updater/personal_update_controller.cpp`：调度安装前及提权移交期间的门禁，取消时释放。
- `apps/desktop/src/gui/features/updater/personal_update_controller.h`：声明安装门禁的前端接口。
- `apps/desktop/src/gui/features/updater/personal_update_platform.h`：声明 Windows 安装门禁和接入计数。
- `apps/desktop/src/gui/runtime/connection_runtime.cpp`：使用实际生效的信令设置，协助关闭安装期间拒绝的连接。
- `apps/desktop/src/gui/runtime/gui_runtime.cpp`：共用有效信令配置选择逻辑。
- `apps/desktop/src/gui/runtime/gui_runtime.h`：声明隐私、连接代次及安装门禁状态。
- `apps/desktop/src/gui/runtime/lan_runtime.cpp`：明确 LAN 设备键并检查升级交接。
- `apps/desktop/src/gui/runtime/peer_event_handler.cpp`：在真实 RTC 入口拒绝升级期的新接入，并传递服务实际代次。
- `apps/desktop/src/gui/runtime/peer_event_handler.h`：区分 RTC 连接通知与同代次 IPC 镜像。
- `apps/desktop/src/gui/runtime/privacy_runtime.cpp`：延后到 LAN 验签完成，初次与恢复路径执行宿主门禁。
- `apps/desktop/src/gui/runtime/privacy_session_policy.h`：跟踪单连接机会、已知功能与实际镜像代次。
- `apps/desktop/src/platform/windows/gui/application/local_host_application.cpp`：查询 SYSTEM 宿主是否空闲，镜像承接真实传输代次。
- `apps/desktop/src/platform/windows/gui/personal_update_platform.cpp`：共享门禁、验证服务状态并等待 NSIS 接管。
- `apps/desktop/src/privacy/privacy_controller.cpp`：将后台恢复请求交回宿主核验能力，保留急停和还原。
- `apps/desktop/src/privacy/privacy_controller.h`：声明桌面恢复待办和确认接口。
- `apps/desktop/tests/personal_updater_test.cpp`：覆盖并发接入、取消复位及安装器接管。
- `apps/desktop/tests/remote_privacy_preferences_test.cpp`：覆盖验签晚到、显式关闭优先、真实代次及恢复资格。
- `apps/desktop/tests/remote_stream_preferences_test.cpp`：覆盖跨端点隔离、旧枚举和待确认视频。
- `docs/README.md`：移除桌面墙和赞助引导，保留署名及许可证。
- `docs/自用纯净版使用与验收.md`：记录安装、隐私、升级错误码和隔离环境验收。
- `scripts/publish_ota_release.py`：固定生产 Android 指纹并验证 Windows 包资源和负载。
- `scripts/test_publish_ota_release.py`：生成真实签名 AXML 夹具并覆盖错误类型和非法发布。
- `progress.md`：追加本轮记录。
- 回滚点：`17cc999103f6e8dc06595dfbff035695da29c9cb`；在复审分支对本轮提交执行 `git revert <本轮提交 SHA>`。
- 复验过程中补强：只看模式须成功发出能力同步再切换；显式锁定独立于自动恢复；NSIS 事件名经寄存器传入；发布工具拒绝必需负载重复；CLI/MCP 的 PR 也按相关路径过滤。
- 补测 NSIS 3.11 的覆写方式：`SetOverwrite try` 在 `File` 无法写入时设置错误标记，随后立即中止；安装核心文件沿用 `AllowSkipFiles off`。预处理已核对。
- `peer_event_handler.{h,cpp}`、`local_host_application.cpp`、`privacy_session_policy.h`、`remote_privacy_preferences_test.cpp`：将原有 RTC 代次的抑制同时留在 SYSTEM 宿主；验证前端进程重启丢失内存后仍不会重新获得自动开启机会。同步使用文档。

## 2026-12-10 - Task: 收口 Windows 第 2 轮终审问题

### What was done

- 桌面挂起和恢复保留同一实际连接的隐私屏设备对；本地急停只能撤销该设备对的自动开启意图。
- 实时消息、状态快照和管道队列共用附着代次，避免旧实际连接被前端重连接重新激活。
- 旧版 OTA 无进程号且超时退出时，确认原服务的实际恢复状态。发布测试按文件名和签名 APK 内的版本共同校验实包。

### Testing

- `scripts.test_publish_ota_release` 的无变量、真实 b10、真实 b11 三组各 16 项通过，零跳过；客户端版本检查通过。
- 标准版构建、`scripts/test_windows.ps1` 全量回归和 NSIS 3.11 `/PPO` 的运行证据见 `阶段2A-第2轮终审收口修补报告.md`。实机隐私屏与服务恢复另在隔离机验收。

### Notes

- `apps/desktop/src/gui/runtime/gui_runtime.h`：定义归属状态及实际连接代次查询。
- `apps/desktop/src/gui/runtime/privacy_runtime.cpp`：校验急停归属，保留同代自动隐私恢复意图。
- `apps/desktop/src/gui/runtime/privacy_preference_request.h`：绑定设备对、控制端、实际代次与解锁修订号。
- `apps/desktop/src/gui/runtime/privacy_session_policy.h`：按实际代次和前端附着校验自动资格。
- `apps/desktop/src/gui/runtime/peer_event_handler.cpp`：记录 RTC 建立时的服务管道附着代次。
- `apps/desktop/src/gui/runtime/peer_event_handler.h`：镜像通知传递前端附着代次。
- `apps/desktop/src/platform/windows/gui/application/local_host_application.cpp`：在发送实时消息、发布快照及接收镜像时校验归属。
- `apps/desktop/src/platform/windows/service/local_host_attachment.h`：定义管道附着编号和匹配规则。
- `apps/desktop/src/platform/windows/service/local_host_channel.cpp`：约束收发队列和重连的管道代次。
- `apps/desktop/src/platform/windows/service/local_host_channel.h`：声明跨线程管道附着及消息接口。
- `apps/desktop/src/privacy/privacy_controller.cpp`：同一快照中读取自动启用意图与后端状态。
- `apps/desktop/src/privacy/privacy_controller.h`：声明联合快照接口。
- `apps/desktop/tests/remote_privacy_preferences_test.cpp`：覆盖挂起恢复后急停、换设备或换实际代次、晚到的旧管道消息。
- `apps/desktop/scripts/windows/nsis_script.nsi`：轮询原服务并记录成功或人工恢复提示，保留退出码 `44`。
- `scripts/test_publish_ota_release.py`：按实包名称校验版本，保留固定证书验签与发布预演。
- `docs/自用纯净版使用与验收.md`：更新实机隐私屏与旧版升级异常分支的验收方式。
- `progress.md`：追加本轮记录。
- 回滚点：`26979bf9d6b5b58958b110682ebe741e60bbd9d0`；在实施分支对本轮提交执行 `git revert <本轮提交 SHA>`。

## 2026-12-10 - Task: Windows 游戏模式独立合批发送

### What was done

- Windows 捕获相对鼠标后，以专用 4 ms 定时器合并发送移动，并在捕获期间请求 1 ms 计时分辨率。释放捕获同时停表、归零，按键与滚轮继续先发移动。

### Testing

- Windows x64 Release（USE_CUDA=false）隔离构建运行 `windows_game_mouse_batch_test` 通过；覆盖 1000 Hz 合批、每轴余量、反向相消、上限、空批、事件顺序、会话清理和 1 ms 请求异常退出配对。DPI 为原始计数的离线比较；实际间隔、实鼠标及两机端到端时延另测。

### Notes

- `apps/desktop/src/gui/application/gui_application.cpp`：捕获成功后启动每窗定时器，释放时停表并检查现有输入归属。
- `apps/desktop/src/gui/features/input/game_mouse_motion_batch.h`：共用相对移动合批与重置逻辑。
- `apps/desktop/src/platform/windows/gui/scoped_high_res_timer_period.h`：配对 Windows 计时粒度申请和释放。
- `apps/desktop/tests/windows_game_mouse_batch_test.cpp`：验证合批、停止、边沿顺序和计时请求。
- `apps/desktop/xmake/targets.lua`：注册专项测试并链接 WinMM。
- `scripts/test_windows.ps1`：把专项测试纳入全量回归。
- `docs/USER_GUIDE.md`：同步 Windows 游戏捕获和释放说明。
- `progress.md`：追加本轮记录。
- 回滚：执行 `git revert <Windows 游戏模式独立合批发送的提交>`，恢复原移动发送节奏。

## 2026-12-10 - Task: Windows 远控顶部控制中心

### What was done

- 主窗和分窗共用标题栏的控制中心，支持多屏和分窗、会话画质、窗口、声音、安全、外设和文件工具。退出远控保留确认、一次性锁屏状态及失败回到原发起窗。
- 全屏顶边唤出同款标题栏，菜单接管本地手势，游戏捕获与菜单互斥。同步系统主题、快捷键和 12 语言文案。

### Testing

- Windows x64 Release（`USE_CUDA=false`）仓库外 `xmake b crossdesk` 通过。PowerShell 7 运行 `scripts/test_windows.ps1`，27 项通过、0 项失败。
- 三项 Slint 测试覆盖主/分窗菜单重绘、全屏视频几何、子菜单一次回调、开关菜单与捕获互斥、退出确认、模拟失败回开、Esc 和外点/滚轮输入隔离，同时保留旧平台、光标、黑边和原下拉回归。
- 客户端版本、本地化生成、提交 diff 和 MiniRTC 固定版本检查通过。实际 DWM、混合 DPI、读屏、两端 ACK 与实鼠标时延仍按验收文档进行现场测试。

### Notes

- `apps/desktop/src/gui/application/gui_application.cpp`：绑定共享菜单操作、稳定屏幕 slot、会话时长、输入与失败原窗路由。
- `apps/desktop/src/gui/application/gui_application.h`：声明控制中心同步和操作入口。
- `apps/desktop/src/gui/assets/localization/localization_data.h`：更新生成的桌面语言资源。
- `apps/desktop/src/gui/runtime/peer_event_handler.cpp`：在既有连接状态更新处记录单调时间。
- `apps/desktop/src/gui/runtime/remote_session.h`：保存供 Windows 标题栏读取的 Connected 起点。
- `apps/desktop/src/gui/ui/crossdesk_ui.slint`：导出共用菜单模型和主题。
- `apps/desktop/src/gui/ui/stream_control_center.slint`：实现公共按钮、叠层菜单、滚动子页和手势阻断。
- `apps/desktop/src/gui/ui/stream_window.slint`：让主/分窗接入标题栏、全屏揭示及视频上方菜单。
- `apps/desktop/src/platform/common/input/windows_fullscreen_shortcut.h`：让既有组合键判断可用于本地的下一屏动作。
- `apps/desktop/src/platform/windows/gui/stream_titlebar.cpp`：注入 Windows 菜单主题并注册右侧交互的 DPI 命中区。
- `apps/desktop/src/platform/windows/gui/window_fullscreen_shortcut.cpp`：在窗口消息路径识别、消费和派发工具栏快捷键。
- `apps/desktop/src/platform/windows/gui/window_fullscreen_shortcut.h`：声明下一屏快捷键处理入口。
- `apps/desktop/src/platform/windows/input/keyboard/keyboard_capturer.cpp`：捕获期间截获当前支持的下一屏快捷键。
- `apps/desktop/src/platform/windows/input/keyboard/keyboard_capturer.h`：记录组合键按下和抬起状态。
- `apps/desktop/tests/slint_popup_render_test.cpp`：覆盖宽/窄菜单、外点输入、退出确认及失败回开。
- `apps/desktop/tests/slint_stream_render_test.cpp`：验证保留缓冲重绘和全屏坐标。
- `apps/desktop/tests/slint_ui_smoke_test.cpp`：覆盖菜单打开与游戏捕获的互斥。
- `docs/USER_GUIDE.md`：记录 Windows 新入口和会话快捷键。
- `docs/Windows远控控制中心验收.md`：说明本地回归和现场验收方法。
- `localization/catalog.json`：登记菜单的 12 语言文案。
- `progress.md`：追加本轮记录。
- 回滚：执行 `git revert <Windows 远控顶部控制中心的提交>`，保留独立游戏鼠标定时器。

## 2026-12-10 - Task: 修补控制中心与游戏鼠标第 1 轮终审问题

### What was done

- 游戏模式的设置与指针捕获分离。已入原生队列的 Esc 在下一次定时刷新、按钮或滚轮之前结束捕获；实际 owner 清空原生等待批，进入捕获立即收起全屏操作栏。
- 主窗和分窗全屏使用独立操作栏，恢复当前窗最小化。隐私等模态暂停业务快捷入口，前台分窗可跳回主窗处理。锁屏负 ACK 或超时保留到退出页成功显示；原分窗关闭则回主窗，连接保留。
- 两种相对捕获阻止本地切屏热键；DWM 获取按钮几何失败会重试。开关、数值调节补无障碍语义，老被控端仅显示 30/60 FPS。

### Testing

- Windows x64 Release、`USE_CUDA=false`，在 `D:\CrossDesk-stage2-verify\uu-round1-repair` 完整编译 `crossdesk`；`scripts/test_windows.ps1` 28 项全部通过。真实 Win32 窗口夹具覆盖主窗和分窗的无 `WS_CAPTION` 全屏、操作栏命中、视频映射/Auto-Fit 稳定、最小化恢复和模态入口。失败路由夹具模拟负 ACK 和超时，未连接真实远端。
- 键盘捕获、Esc 与 1 ms 请求配对、原生 owner 待发位移清理、偏好保存回读已用专项和隔离探针复验。版本、本地化（1220 条、12 种语言）、Git 差异及 MiniRTC 指针检查通过。

### Notes

- `apps/desktop/src/gui/application/gui_application.cpp`、`gui_application.h`：同步捕获与热键状态，保留用户开关，恢复失败窗口和提示入口。
- `apps/desktop/src/gui/features/devices/session_device_manager.cpp`、`session_device_manager.h`：活动捕获时只因 Esc 提前处理原生键队列。
- `apps/desktop/src/gui/features/input/captured_keyboard_queue.h`、`keyboard_controller.h`：保留并消费 Esc 信号，包括队列溢出的情况。
- `apps/desktop/src/gui/features/settings/control_center_frame_rates.h`：按远端能力选择画质页可用帧率范围。
- `apps/desktop/src/gui/runtime/disconnect_lock_policy.h`：失败提示仅在退出页打开后消费。
- `apps/desktop/src/gui/ui/stream_window.slint`：全屏操作栏尺寸、最小化、捕获互斥、模态门控与分窗返回入口。
- `apps/desktop/src/gui/ui/stream_control_center.slint`：开关和灵敏度值的无障碍状态及动作。
- `apps/desktop/src/platform/windows/gui/stream_titlebar.cpp`：区分原生命中与全屏操作栏，DWM 几何未就绪时重试。
- `apps/desktop/src/platform/common/input/windows_fullscreen_shortcut.h`、`apps/desktop/src/platform/windows/input/keyboard/keyboard_capturer.cpp`：共享切屏许可条件，钩子按 HWND 标记决定是否认领按键。
- `deps/thirdparty/slint/patches/1.19.1-relative-mouse-handoff.patch`、`deps/thirdparty/slint/xmake.lua`：owner 清空累加位移，更新补丁校验与缓存标记。
- `apps/desktop/tests/windows_game_mouse_batch_test.cpp`、`windows_keyboard_capturer_test.cpp`、`remote_stream_preferences_test.cpp`、`windows_stream_titlebar_test.cpp`：补队列、快捷键、偏好、锁屏失败路由与原生窗口回归。
- `apps/desktop/xmake/targets.lua`、`scripts/test_windows.ps1`：注册 Windows 标题栏验证目标。
- `localization/catalog.json`、`apps/desktop/src/gui/assets/localization/localization_data.h`：同步分窗提示及返回主窗文案。
- `docs/Windows远控控制中心验收.md`、`progress.md`：更新验收步骤和本轮记录。
- 回滚：以 `de8c8ef020178308f30a728987dc8713844c5069` 为提交前基线，或对本轮修补提交运行 `git revert <修补提交 SHA>`。


## 2026-12-10 - Task: 收口控制中心与游戏鼠标第 2 轮复审

### What was done

- 游戏鼠标在发送新按钮或滚轮动作前再次消费最后一次键盘同步发现的 Esc，立即释放已按住的按钮、捕获、4 ms 定时器和 1 ms 计时请求。
- 控制中心只在同页、同一启用行和同一状态内完成按下及抬起时接受 Enter 或空格。一次性锁屏失败重开退出页时，清除旧按键并默认选中「取消」。
- Windows 的提示条说明 Esc 释放捕获，可在控制中心关闭游戏模式；同步 12 种语言。

### Testing

- Windows x64 Release（`USE_CUDA=false`）在 `D:\CrossDesk-stage2-verify\uu-round2-closure-task_492b154591c7` 编译 `crossdesk`，`scripts/test_windows.ps1` 28 项通过、0 项失败。本地夹具验证主窗和分窗的负 ACK、超时、Enter/空格长按及新确认，未连接远端。
- 隔离探针在生产按钮和滚轮回调刷出位移后向真实键盘队列注入 Esc，确认同回调只转发 Esc 并释放已按住的按钮，返回前已停表并释放捕获和计时请求。
- 客户端版本、本地化（1221 条、12 种语言）与 Git 差异检查通过；MiniRTC 固定版本及 `.gitmodules` 无变动。

### Notes

- `apps/desktop/src/gui/application/gui_application.cpp`：在鼠标动作最终发送前同步与消费退出标记，复用退出页回开入口重置选择。
- `apps/desktop/src/gui/application/gui_application.h`：为发送路径传入活动捕获所属窗口。
- `apps/desktop/src/gui/features/input/game_mouse_motion_batch.h`：为活动批次提供同步键盘后检查是否可发送鼠标动作的入口。
- `apps/desktop/src/gui/ui/stream_control_center.slint`：记录键盘按下时的行和状态，状态变化清除旧确认并重置选择。
- `apps/desktop/src/gui/ui/stream_window.slint`：主窗和分窗同步等待状态并在回开时重置选择，主窗选择 Windows 捕获提示。
- `apps/desktop/src/gui/ui/ui_localization.h`：为提示条填充当前语言文案。
- `apps/desktop/src/gui/assets/localization/localization_data.h`：重新生成桌面语言资源。
- `localization/catalog.json`：登记 Windows 捕获提示的 12 种译文。
- `apps/desktop/tests/slint_popup_render_test.cpp`：覆盖主窗与分窗退出页的长按、失败回开及后续确认。
- `apps/desktop/tests/windows_game_mouse_batch_test.cpp`：覆盖鼠标批次刷出后入队 Esc 的按钮和滚轮守卫。
- `docs/Windows远控控制中心验收.md`：补充 Esc 到达时序及锁屏失败时的键盘验收。
- `progress.md`：追加本轮记录。
- 回滚：对本轮提交执行 `git revert <本轮提交 SHA>`；提交前基线为 `46a967cae7e596c759f891e83a56c8b887220bf1`。

## 2026-12-10 - Task: 收口游戏鼠标和控制中心第 3 轮复审

### What was done

- 隐私屏刚切入输入阻断时，最后一次键盘同步仍把 Esc 作为本地退出信号；同一鼠标回调释放已按住的按钮、捕获、定时器及 1 ms 请求，不转发 Esc 或本次新鼠标动作。
- 控制中心按下时记录鼠标和键盘操作对应的条目、页面和状态。锁屏重试失败重新打开退出页后，旧的鼠标抬起不会触发断开，默认选择仍为「取消」。

### Testing

- Windows x64 Release（`USE_CUDA=false`）在 `D:\CrossDesk-stage2-verify\uu-round3-closure-task_23eda39fc1b0` 编译 `crossdesk`；运行 `scripts/test_windows.ps1`，28 项通过、0 项失败。
- 主窗和分窗各覆盖负 ACK 与超时的鼠标跨状态场景，并保留 8 组键盘回归。独立生产回调探针在位移后注入 Esc 再切换隐私阻断，验证同回调释放，且无新鼠标动作或远端 Esc；普通捕获顺序也通过。本地夹具未连接远端。
- 客户端版本、本地化资源、Git diff 检查通过，MiniRTC 固定版本及 `.gitmodules` 无变化。

### Notes

- `apps/desktop/src/gui/application/gui_application.cpp`：将键盘读取报告的 Esc 信号带入窗口和会话归属检查，按原路径结束捕获。
- `apps/desktop/src/gui/application/gui_application.h`：声明退出检查所需的同步结果参数。
- `apps/desktop/src/gui/features/input/game_mouse_motion_batch.h`：将同步结果交给边沿发送前的退出检查。
- `apps/desktop/src/gui/ui/stream_control_center.slint`：键盘与鼠标使用同一套行和状态匹配，页面重置时清除按下记录。
- `apps/desktop/tests/slint_popup_render_test.cpp`：覆盖主窗和分窗按住断开后重试锁屏失败的手势。
- `apps/desktop/tests/windows_game_mouse_batch_test.cpp`：覆盖刷位移后隐私阻断与 Esc 同时到达的按钮及滚轮路径。
- `docs/Windows远控控制中心验收.md`：补充隐私阻断与锁屏重试的验收步骤。
- `progress.md`：追加本轮验证记录。
- 回滚：执行 `git revert <本轮提交 SHA>`；提交前基线为 `816553976afdf44322f9194afadcc3ae4464e850`。

## 2026-12-10 - Task: 修复 Windows 锁屏连入过早消耗首次隐私屏机会

### What was done

- 锁屏接入保留同一连接的首次自动开启机会。GUI 先处理会话、服务镜像和显式命令，只有当前偏好、代次及普通桌面均允许时才消费机会并开启。
- 锁屏等待只记录一次脱敏日志。断开、代次或附着变更、多人、显式命令、本机解除、偏好撤销或不支持隐私屏时，取消同代机会。服务承载的连接等待桌面状态恢复，并保留旧代次抑制和急停清记忆。

### Testing

- 基线探针复现锁屏消费机会、未遮屏、解锁后也未触发。专项回归覆盖早到和晚到的 HostInfo、LAN 签名晚到、桌面与服务采样交错、自动开启恰好一次、取消路径、M02-A 和 M02-B。
- 在 `D:\CrossDesk-stage2-verify\lockscreen-auto-privacy` 隔离构建 Windows x64 Release `crossdesk`、`crossdesk_service` 及相关目标；Windows 全量测试 28 项通过、0 项失败。客户端版本、本地化资源（1221 条、12 种语言）和 Git 差异检查通过。
- MiniRTC 固定于 `132bc270244a96f9a51319abf1291887a0290aa6`，gitlink 未改。已只读核对本机 LocalSystem 服务和会话 1 的主机及 GUI；候选版本尚未进行设备连入、输入凭据、UAC 或物理显示验收。

### Notes

- `apps/desktop/src/gui/runtime/gui_runtime.h`：调整会话资格回调入口。
- `apps/desktop/src/gui/runtime/peer_event_handler.cpp`：连入后登记首次候选及早到的能力。
- `apps/desktop/src/gui/runtime/peer_data_callbacks.cpp`：更新 HostInfo 能力和显示准备顺序的说明。
- `apps/desktop/src/gui/runtime/privacy_runtime.cpp`：在 GUI 循环复查并一次消费候选；显式命令到达时取消。
- `apps/desktop/src/gui/runtime/privacy_session_policy.h`：分离能力登记与候选消费，记录每代等待状态。
- `apps/desktop/tests/remote_privacy_preferences_test.cpp`：补锁屏恢复、等待取消和服务镜像代次回归。
- `docs/Windows锁屏自动隐私屏验收.md`：说明实际行为及现场验收步骤。
- `progress.md`：追加本轮记录。
- 回滚：执行 `git revert <本轮提交 SHA>`；提交前基线为 `5f7f1e0c3b4abb64ce5f9ec6973eb3b5ee9808a7`。

## 2026-12-11 - Task: 恢复 Windows 自用版 OTA 手动检查与红点

### What was done

- 关于页显示当前构建号，保留手动检查入口；检查中阻止连点，无法完成检查时显示失败及重试。首页底栏、主菜单和菜单内关于项独立提示新版，点击后再展示详情。
- 新版号和说明统一由个人 OTA 状态更新；每次检查完成仅记录一条脱敏诊断。检查、下载、校验和等待安装相关文案覆盖桌面端 12 种语言。

### Testing

- 在 `D:\CrossDesk-stage2-verify\fix-win-ota-ui` 独立配置并完成 Windows x64 Release `crossdesk` 的完整构建；`scripts/test_windows.ps1` 28 项通过，0 失败。
- 实际分发 Slint 鼠标事件并读取软件渲染帧，验证 `.30` 常驻检查、检查中阻止连点、失败提示及重试恢复；以 `.28`、`.29` 分别读取 `.30` 清单，核对新版号不空，模拟信令离线及证书错误时三处红点可见，用户点击底栏红点才打开弹窗。
- OTA 控制器验证启动失败只请求一次、系统超时和清单解析失败可区分、同版本仍保留远端构建号用于诊断；结构测试保护通用界面刷新不覆盖 OTA 新版号。`python -B scripts/version.py check client`、`python -B localization/generate.py --check`（1228 条、12 种语言）、`git diff --check` 通过。

### Notes

- `apps/desktop/src/gui/application/application_state.h`：移除旧的新版号缓存字段。
- `apps/desktop/src/gui/application/gui_application.cpp`：接入手动检查、单条诊断及多语言下载状态，通用刷新不再写新版号。
- `apps/desktop/src/gui/features/updater/personal_update_controller.cpp`：保留检查错误及校验后的远端构建号。
- `apps/desktop/src/gui/features/updater/personal_update_controller.h`：定义检查结果的脱敏诊断字段。
- `apps/desktop/src/gui/features/updater/personal_update_ui.h`：集中发布 OTA 检查结果、版本号和更新说明。
- `apps/desktop/src/gui/ui/main_window.slint`：恢复关于页按钮及当前构建号，显示三处新版角标。
- `apps/desktop/src/gui/ui/ui_localization.h`：为重试按钮绑定桌面语言资源。
- `apps/desktop/src/gui/assets/localization/localization_data.h`：生成桌面端更新状态资源。
- `localization/catalog.json`：补全 12 种语言的 OTA 状态和操作标签。
- `apps/desktop/tests/personal_updater_test.cpp`：验证检查失败、重试和诊断元数据。
- `apps/desktop/tests/repository_structure_test.cpp`：保护新版号的唯一写入路径。
- `apps/desktop/tests/slint_ui_smoke_test.cpp`：验证真实按钮点击、状态渲染及红点可见性。
- `apps/desktop/xmake/targets.lua`：将 Windows OTA 控制器接入现有 Slint 回归目标。
- `docs/UPDATER.md`：更新 Windows 检查失败和构建号说明。
- `docs/USER_GUIDE.md`：同步入口及红点位置。
- `progress.md`：追加本轮改动和验证记录。
- 回滚：在本次提交处执行 `git revert HEAD`；提交前基线为 `67344c4c2524b1ea2c67d016a98894920a7775d6`，MiniRTC 指针保持 `132bc270244a96f9a51319abf1291887a0290aa6`。

## 2026-12-11 - Task: 收口 Windows OTA 第 1 轮终审

### What was done

- 关于菜单与页脚更新操作支持 Tab 聚焦、可见焦点和 Enter／空格激活，检查期间禁用。关于页确认按钮随译文宽度调整。
- 补齐桌面运行时的 8 条 OTA 文案。安装与便携两种渠道在下载校验完成后保留已下载文件及后续操作，关于页同步禁用复查。
- 用户指南区分底栏红点直接打开更新说明与菜单红点经关于页查看更新的路径。

### Testing

- 隔离构建目录 `D:/CrossDesk-stage2-verify/fix-win-ota-ui`：Windows x64 Release `crossdesk` 构建通过；安装版 `scripts/test_windows.ps1` 28 项通过，0 失败；便携版 `personal_updater_test`、`slint_ui_smoke_test` 通过。
- 用真实 Slint 键盘事件检查菜单和关于页的焦点与激活：空闲时 Enter 检查一次，失败时空格重试一次，检查中按键不重复触发。运行时语言表验证简中和英文的 8 条准确文案及 12 语种非空；640×472 渲染确认俄语和德语确认按钮无截断。
- 两个渠道分别用实际 SHA-256 校验进入就绪态；复查不发送新请求、保留更新包和文件，打开目录动作仍收到原路径。`python -B scripts/version.py check client`、`python -B localization/generate.py --check`、`git diff --check` 通过。

### Notes

- `apps/desktop/src/gui/application/gui_application.cpp`：向关于页同步已校验下载状态。
- `apps/desktop/src/gui/features/updater/personal_update_controller.cpp`：保护已校验下载，保留打开目录入口。
- `apps/desktop/src/gui/features/updater/personal_update_controller.h`：声明共享的就绪判定及下载、定位函数注入点。
- `apps/desktop/src/gui/ui/main_window.slint`：实现关于菜单与页脚的焦点导航、复查禁用和确认按钮自适应。
- `apps/desktop/src/gui/ui/settings_controls.slint`：让需要键盘操作的设置按钮支持焦点和键盘激活。
- `localization/catalog.json`：将 8 条 OTA 文案补入桌面资源清单。
- `apps/desktop/src/gui/assets/localization/localization_data.h`：重新生成桌面运行时翻译资源。
- `apps/desktop/tests/personal_updater_test.cpp`：回归两种渠道复查时保留已校验文件。
- `apps/desktop/tests/slint_ui_smoke_test.cpp`：验证键盘交互、运行时翻译及最小窗口确认按钮宽度。
- `docs/USER_GUIDE.md`：区分两条红点操作路径。
- `progress.md`：追加本轮修补和自验记录。
- 回滚：在本修补提交处执行 `git revert HEAD`；直接父提交为 `bfae510058e8f7703fa24dff2193fea6e6fbc6d1`，MiniRTC 指针保持 `132bc270244a96f9a51319abf1291887a0290aa6`。
