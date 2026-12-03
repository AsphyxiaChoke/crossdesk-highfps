## 2026-12-03 - Task: CrossDesk 远控多显示器便签与独立窗口（阶段 2）

### What was done

- 接通多显示器便签切换、独立窗口拆出和合回；各窗口独立显示和处理键鼠，同时共用会话的音频、剪贴板与文件传输。
- Windows 被控端按控制器订阅并行采集并按屏发送；单流被控端按焦点切屏，其他窗口保留末帧并提示。
- 增加协议兼容、双路节拍、光标状态、键鼠路由、最小化保活和 Slint 交互验证，并补齐使用与验收说明。

### Testing

- Windows x64，MSVC 19.44.35230 / SDK 10.0.26100.0；隔离 xmake 3.1.1 Release 编译并运行 7 项计划内原生测试，均退出 0：交互协议、键盘状态、便签状态、光标、唤醒、手柄映射、视频解码门。
- Slint 预编译 1.17.1 SDK 的三个测试均退出 0：流窗口渲染、弹窗渲染和 UI 冒烟。仓库定制 Slint 1.17.1 的三项测试也全部通过；在整机构建使用的仓库配置上再次运行，均退出 0。
- 本轮变更相关的 11 个 Windows 源码单元通过 /WX 对象编译；WGC DLL 独立链接成功，5 个导出在位，虚表原槽位保持不变。
- 额外的回调生命周期、Windows 服务鼠标 IPC、无人值守策略和 SAS 防护测试通过；三个既有源码检查在本轮与基线中报告相同的断言失败。
- Windows x64 Release（非 CUDA）整机以 `xmake b -vy -j 6 crossdesk` 构建成功，退出 0，用时 182.641 秒；同一配置构建并运行 10 个测试目标，全部退出 0。
- `git diff --check` 通过，`deps/submodules/minirtc` 与基线无差异；双机双屏、混合 DPI、热插拔、安全桌面、实际帧率和旧端互通留待实机验收。

### Notes

- `apps/desktop/src/screen_capturer/screen_capturer.h`：在虚表末尾追加跨平台采集接口，默认单流。
- `apps/desktop/src/platform/windows/screen_capturer/screen_capturer_win.h`：声明辅采集器、订阅目标及生命周期。
- `apps/desktop/src/platform/windows/screen_capturer/screen_capturer_win.cpp`：管理按需 DXGI/GDI 辅采集、安全桌面停复和拓扑编号，保持采集目标的 C++17 兼容。
- `apps/desktop/src/platform/windows/screen_capturer/screen_capturer_dxgi.h`：声明保留本输出信息的清理接口。
- `apps/desktop/src/platform/windows/screen_capturer/screen_capturer_dxgi.cpp`：在输出关闭时只清理对应的光标状态。
- `apps/desktop/src/platform/windows/screen_capturer/dxgi_cursor_state.h`：按输出保存嵌入及软件绘制状态。
- `apps/desktop/src/platform/windows/screen_capturer/captured_cursor_state.h`：按显示器记录采集帧中的嵌入光标。
- `apps/desktop/src/gui/features/devices/session_device_manager.cpp`：独立控制各流节拍、关键帧和按控制器订阅发帧。
- `apps/desktop/src/gui/features/devices/session_device_manager.h`：声明订阅、每流状态及其锁。
- `apps/desktop/src/gui/features/devices/display_capture_cadence.h`：提供每流节拍和首次或安全桌面切换时的关键帧判定。
- `libs/wire/include/display_stream_id.h`：解析 DisplayN，隔离旧端切屏过程中在途的旧流。
- `libs/wire/include/remote_action.h`：声明能力位、订阅消息和可选鼠标目标。
- `libs/wire/src/remote_action.cpp`：序列化并校验能力、订阅和鼠标目标，兼容旧端负载。
- `apps/desktop/src/gui/features/input/remote_input_dispatcher.cpp`：按顺序应用订阅，不跨目标屏合并绝对移动。
- `apps/desktop/src/gui/runtime/peer_data_callbacks.cpp`：接收能力与订阅，将绝对鼠标映射到目标显示器。
- `apps/desktop/src/gui/runtime/peer_event_handler.cpp`：发布 HostInfo 能力并处理连接状态及多槽位清理。
- `apps/desktop/src/gui/runtime/remote_session.h`：建立按显示器分离的解码槽、渲染绑定及会话级状态。
- `apps/desktop/src/gui/runtime/peer_media_callbacks.cpp`：按 src_id 投递画面，只从主屏更新 DeskHub 缩略图。
- `apps/desktop/src/gui/runtime/connection_runtime.cpp`：清理订阅和各槽位，保存主屏缩略图。
- `apps/desktop/src/gui/runtime/gui_runtime.h`：调整跨线程到 UI 的视频重绘通知。
- `apps/desktop/src/gui/rendering/slint_video_presenter.h`：声明窗口换屏时的清帧接口。
- `apps/desktop/src/gui/rendering/slint_video_presenter.cpp`：重置底图与视频布局，避免旧屏画面残留。
- `apps/desktop/src/gui/application/monitor_tabs_state.h`：实现停靠、拆出、拓扑重整、可见订阅和 DPI 热区计算。
- `apps/desktop/src/gui/application/gui_application.h`：声明按会话和 view_key 查找与操作窗口的接口。
- `apps/desktop/src/gui/application/gui_application.cpp`：管理拆合、焦点、订阅、分窗渲染和输入，以及会话级音频与剪贴板。
- `apps/desktop/src/gui/ui/crossdesk_ui.slint`：导出显示器便签数据模型。
- `apps/desktop/src/gui/ui/stream_window.slint`：实现 34px 便签栏、拖出提示、右键菜单、暂停提示和独立回收条。
- `apps/desktop/src/gui/ui/ui_localization.h`：提供简体、繁体和英文文案。
- `apps/desktop/src/platform/windows/gui/window_dock_drag.h`：声明 Win32 标题栏拖回的生命周期。
- `apps/desktop/src/platform/windows/gui/window_dock_drag.cpp`：跟踪 Win32 移动与释放位置，回收命中热区的独立窗口。
- `libs/wire/tests/wire_test.cpp`：验证旧协议兼容、显示器订阅边界和鼠标目标。
- `apps/desktop/tests/monitor_tabs_state_test.cpp`：验证拆合、拔屏、DPI、最小化、分流、双路节拍及输入合并。
- `apps/desktop/tests/slint_stream_render_test.cpp`：验证多屏布局、点击切屏、拖出阈值与反馈、右键拆出、独立窗口聚焦与合回、全屏。
- `apps/desktop/tests/slint_popup_render_test.cpp`：同步更新流窗口的生成类型引用。
- `apps/desktop/xmake/targets.lua`：编入 Win32 拖回实现并注册状态测试目标。
- `.github/workflows/build-windows.yml`：在 Windows CI 的既有测试步骤加入状态和光标测试。
- `docs/README.md`：增加多显示器使用说明入口。
- `docs/远控多显示器便签与独立窗口.md`：说明功能、兼容降级、热拔插与验收步骤。
- `progress.md`：记录阶段 2 实施、验证边界与回滚基线。

- 回滚点：`f775161`。先备份本轮差异和上述新增文件；需回滚时，可将本清单的已跟踪文件从 `f775161` 恢复，并按清单移除本轮新增文件。

## 2026-12-03 - Task: 窗口化游戏鼠标与原版光标协商

### What was done

- 窗口化自动模式区分自由、视频区限区、相对锁定，增加解锁防抖、旧端软件指针与临时释放提示；修复换屏和切出相对锁定时的坐标问题。
- Windows 被控端可按会话汇总请求合成原版光标；捕获管理线程直接响应光标和屏幕订阅变化。

### Testing

- Windows x64 Release：`xmake b -vy -j 6 crossdesk` 退出 0。协议、光标位置、多屏状态、透明光标/限区策略和键盘测试退出 0。输入安全测试更新了基线中已变更的零初始化写法断言，使用仓库工作目录运行。
- 实机双端与游戏画面同帧验收待执行。

### Notes

- `libs/wire/include/remote_action.h`、`libs/wire/src/remote_action.cpp`：追加光标协商能力、开关与状态字段，兼容字段缺省。
- `libs/wire/tests/wire_test.cpp`：验证新旧端光标字段和开关编解码。
- `apps/desktop/src/gui/application/gui_application.h`、`apps/desktop/src/gui/application/gui_application.cpp`：同步捕获、旧端光标叠层和换屏输入。
- `apps/desktop/src/gui/features/devices/session_device_manager.h`、`apps/desktop/src/gui/features/devices/session_device_manager.cpp`：汇总授权控制端的合成需求并在断线清理。
- `apps/desktop/src/gui/runtime/gui_runtime.h`、`apps/desktop/src/gui/runtime/remote_session.h`、`apps/desktop/src/gui/runtime/peer_event_handler.cpp`、`apps/desktop/src/gui/runtime/peer_data_callbacks.cpp`：在连接生命周期处理协商、唤醒和光标回报。
- `apps/desktop/src/gui/ui/stream_window.slint`、`apps/desktop/src/gui/ui/ui_localization.h`：增加释放状态与软件指针显示。
- `apps/desktop/src/platform/windows/gui/game_mouse_capture.h`、`apps/desktop/src/platform/windows/gui/game_mouse_capture.cpp`、`apps/desktop/src/platform/windows/gui/game_mouse_policy.h`：区分限区与相对输入，处理原生窗口消息。
- `apps/desktop/src/platform/windows/input/windows_cursor_visibility.h`、`apps/desktop/src/platform/windows/input/windows_cursor_state.h`：检测透明光标和宿主限区。
- `apps/desktop/src/platform/windows/screen_capturer/screen_capturer_dxgi.cpp`：跳过透明光标合成。
- `apps/desktop/src/platform/windows/screen_capturer/screen_capturer_win.h`、`apps/desktop/src/platform/windows/screen_capturer/screen_capturer_win.cpp`：管理线程收到变更后立即唤醒。
- `apps/desktop/tests/windows_game_mouse_policy_test.cpp`、`apps/desktop/tests/windows_mouse_controller_safety_test.cpp`、`apps/desktop/xmake/targets.lua`、`.github/workflows/build-windows.yml`：覆盖鼠标策略并更新 CI 入口。
- `docs/远控窗口操作与偏好.md`：记录使用方法和实机检查。`progress.md`：追加实施证据。
- 回滚点：`482027a`。先备份本轮差异，按以上清单从该基线恢复跟踪文件，另行移除本轮新增文件；共享文件若保留后续模块，用补丁逆向恢复本轮对应改动。

## 2026-12-03 - Task: 恢复远控窗口持续性偏好

### What was done

- 直播偏好按设备保存和恢复。旧系统无法应用的高级选项只做本次降级，保留用户选择。
- 编码、自动适配和输入灵敏度继续使用原设置；临时分辨率不会覆盖手选模式。保留 DeskHub 原有画质策略和一次性操作语义。

### Testing

- Windows x64 Release：`xmake b -vy -j 6 remote_stream_preferences_test`、`xmake r -w <仓库目录> remote_stream_preferences_test`、`xmake b -vy -j 6 crossdesk` 退出 0。
- 使用独立目录中的旧 INI 和分辨率 JSON 检查往返、设备隔离、未知字段保留、回退与 Auto Fit。在线重连和不同被控端能力仍需实机验收。

### Notes

- `apps/desktop/src/config_center/config_center.h`、`apps/desktop/src/config_center/config_center.cpp`：保存和读取设备偏好，保留旧键和值。
- `apps/desktop/src/gui/runtime/remote_session.h`、`apps/desktop/src/gui/runtime/gui_runtime.h`：分开记录期望值和本次会话状态。
- `apps/desktop/src/gui/runtime/connection_runtime.cpp`、`apps/desktop/src/gui/runtime/lan_runtime.cpp`：两条建连路径加载设备偏好。
- `apps/desktop/src/gui/runtime/peer_event_handler.cpp`、`apps/desktop/src/gui/runtime/peer_data_callbacks.cpp`：在连接、断线和能力确认后应用设置。
- `apps/desktop/src/gui/runtime/display_resolution_state.h`、新增 `apps/desktop/src/gui/runtime/stream_video_preferences.h`：区分临时和手选分辨率，按能力降级协商值。
- `apps/desktop/src/gui/application/gui_application.h`、`apps/desktop/src/gui/application/gui_application.cpp`：设置回调读写偏好及同步显示状态。
- `apps/desktop/src/gui/ui/stream_window.slint`：接上剪贴板、码率、编码和工具条偏好回调。
- 新增 `apps/desktop/tests/remote_stream_preferences_test.cpp`、`apps/desktop/xmake/targets.lua`、`.github/workflows/build-windows.yml`：编译和运行持久化回归。
- `docs/远控窗口操作与偏好.md`、`progress.md`：记录持久化范围和验证。
- 回滚点：`482027a`。先备份工作区差异；仅回滚本模块时逆向应用本模块补丁，保留共享文件中游戏鼠标和工具条改动。旧客户端会忽略新增 INI 键。

## 2026-12-03 - Task: 远控顶部悬浮工具条与分组面板

### What was done

- 把悬浮设置改成视频顶部可拖动拉手。展开后可直达画质、显示、键鼠和常用操作，并显示延迟、帧率及临时释放状态。
- 保留声音、剪贴板、全屏、统计、文件传输、组合键、隐私屏、重连和断开入口。图钉保持工具条展开，拉手位置和图钉按设备恢复。
- 按视频区域布局避让多屏便签和拆窗回收条，更新简体、繁体和英文文案。工具条的鼠标与键盘操作归本地，远端已按下的按钮仍可正常释放。

### Testing

- Windows x64 Release 和 CUDA Release：`xmake b -vy -j 6 crossdesk` 均退出 0；CUDA 配置使用 `--USE_CUDA=true`。
- `slint_stream_render_test`、`slint_popup_render_test`、`slint_ui_smoke_test` 最后一次构建和运行均退出 0。覆盖展开/收起、分组切换、Esc、图钉、拖动、输入隔离、34 px 多屏栏、30 px 回收条、640 px 窗口和全屏。简体、繁体、英文离屏截图已留存。
- 本地窗口/离屏用例未替代双机联机及实际游戏验收。

### Notes

- `apps/desktop/src/gui/ui/stream_window.slint`：实现顶部拉手、横向工具条、分组下拉、本地输入拦截和窄窗布局。
- `apps/desktop/src/gui/ui/ui_localization.h`：提供新增入口、模式说明及临时释放状态的三语文案。
- `apps/desktop/src/gui/application/gui_application.cpp`：连接工具条状态、设备偏好、焦点及远控操作。
- `apps/desktop/tests/slint_stream_render_test.cpp`：验证拉手拖动、图钉和多屏/独立窗布局。
- `apps/desktop/tests/slint_popup_render_test.cpp`：验证分组选择、Esc、远端拖拽释放和工具条点击隔离。
- `apps/desktop/tests/slint_ui_smoke_test.cpp`：同步冒烟路径和画质面板截图。
- `.github/workflows/build-windows.yml`：运行包括三个 Slint 目标在内的 Windows 验证。
- `docs/README.md`：增加远控窗口说明入口。
- `docs/远控窗口操作与偏好.md`：说明分组入口、拉手、图钉及偏好恢复。
- `progress.md`：追加本模块改动及验证记录。
- 回滚点：`482027a`。对从干净基线以 `git apply --index <合批实施.patch>` 应用且无后续编辑的整批改动，先执行 `git apply --reverse --check --index <合批实施.patch>`，检查通过再执行 `git apply --reverse --index <合批实施.patch>`。

## 2026-12-03 - Task: 窄窗全屏入口完整显示

### What was done

- 补足顶部工具条的全屏按钮文字空间，640 px 客户区仍可使用全部快捷项；英文在全屏时显示返回窗口模式的入口。

### Testing

- Windows x64 标准 Release 整机退出 0，17 个相关目标构建和测试均退出 0。
- 核对简体、繁体及英文界面截图；英文 `Fullscreen` 完整显示，Slint 用例通过 640 px、多屏和独立窗布局断言。

### Notes

- `apps/desktop/src/gui/ui/stream_window.slint`：调整全屏按钮宽度、工具条宽度和断开面板对齐位置。
- `apps/desktop/src/gui/ui/ui_localization.h`：更新回到窗口模式的英文标签。
- `apps/desktop/src/gui/application/gui_application.cpp`：将主动保存当前选择的注释改为中文。
- `progress.md`：追加窄窗与三语复验结果。
- 回滚点：`482027a`。从干净基线应用整批补丁的工作区，可依上一条记录的逆向检查和应用命令回滚。

## 2026-12-03 - Task: 修补 CrossDesk 合批终审缺陷

### What was done

- 工具条、下拉项和拉手独立处理新按键；先交给远端的按键仍按原归属释放。
- 保持控制端已协商的 4:4:4；仅文件会话进入桌面时恢复手选分辨率，保留窗口的自动重连会重新执行 Auto Fit。DeskHub 预览和交互窗口分别使用各自设置。
- 关闭剪贴板同步时撤回待发布和已发布的文件粘贴，保留普通文件传输和取消消息。
- 分辨率 JSON 合并更新，保留未知字段并逐条读取。显示器槽位与协议上限一致，Windows CI 补齐关联回归入口。

### Testing

- Windows x64 标准 Release、CUDA Release 均用 `xmake b -vy -j 6 crossdesk` 退出 0；两版各 18 个关联目标构建及运行均退出 0。
- 离屏测试覆盖声音按钮、下拉项、拉手和两种松键顺序：声音回调一次，远端右键按下/抬起各一次，远端左键事件为零。
- 订阅与会话状态测试覆盖码率、静音、画面暂停/恢复、仅文件升级、同布局重连和两轮 DeskHub 切换；存档测试覆盖旧 JSON 回写、好坏条目并存和槽位 0/31/32。
- 文件剪贴板用例覆盖撤回发布队列、拒绝已发布的延迟粘贴及独立文件传输逐字节校验。取消消息仍送达，两个撤回时序均未发送启动下载消息。
- 检查工作树与暂存区补丁空白；MiniRTC 目录零差异，ScreenCapturer 虚表 17 槽和两版 WGC 的 5 个导出名称及序号保持一致。
- 双机远控、真实系统剪贴板、GPU 行为和 GitHub Actions 安装包流程未做实机验收。构建与测试记录位于 `%LOCALAPPDATA%\CrossDesk-Codex-482027a\修补-task_265a0674d320`。

### Notes

- `.github/workflows/build-windows.yml`：加入文件剪贴板及五项关联回归，保留失败即停。
- `apps/desktop/src/config_center/config_center.cpp`：显示器槽位校验使用协议上限。
- `apps/desktop/src/gui/application/gui_application.cpp`：接入按键归属、剪贴板撤回、窗口分辨率与 DeskHub 状态切换。
- `apps/desktop/src/gui/features/clipboard/clipboard_controller.h`：声明会话级文件剪贴板撤回入口。
- `apps/desktop/src/gui/features/clipboard/clipboard_file_transfer.cpp`：启动下载前复核开关，撤回时发送取消消息。
- `apps/desktop/src/gui/features/clipboard/clipboard_file_transfer.h`：暴露文件粘贴复核及撤回接口。
- `apps/desktop/src/gui/features/clipboard/clipboard_files_controller.cpp`：按会话撤回排队和已发布项，发布前再次复核。
- `apps/desktop/src/gui/features/settings/remote_resolution_store.cpp`：按显示器读取和合并更新旧 JSON。
- `apps/desktop/src/gui/features/settings/remote_resolution_store.h`：保留原始 JSON 结构用于回写。
- `apps/desktop/src/gui/runtime/connection_runtime.cpp`：统一桌面升级、设备偏好加载和墙面声音处理。
- `apps/desktop/src/gui/runtime/display_resolution_runtime.cpp`：发送有效的手选恢复请求并处理发送失败。
- `apps/desktop/src/gui/runtime/display_resolution_state.h`：将手选恢复队列和 Auto Fit 布局绑定到当次连接。
- `apps/desktop/src/gui/runtime/gui_runtime.h`：声明复用桌面和分辨率恢复入口。
- `apps/desktop/src/gui/runtime/lan_runtime.cpp`：LAN 复用进入同一桌面升级流程，重连时重置显示信息。
- `apps/desktop/src/gui/runtime/peer_data_callbacks.cpp`：保存协商后的编码参数和首份 HostInfo，订阅沿用已协商色彩。
- `apps/desktop/src/gui/runtime/peer_event_handler.cpp`：在连接切换时清理显示状态并为交互窗恢复协商。
- `apps/desktop/src/gui/runtime/preview_subscriptions.h`：区分活动订阅与已生效编码参数。
- `apps/desktop/src/gui/runtime/remote_session.h`：区分墙面预览和交互窗口，剪贴板开关可由传输线程读取。
- `apps/desktop/src/gui/runtime/stream_video_preferences.h`：集中应用设备偏好、恢复墙面值并计算订阅需求。
- `apps/desktop/src/gui/ui/stream_window.slint`：按按钮划分本地控件与远端视频的释放权。
- `apps/desktop/tests/clipboard_file_sync_test.cpp`：覆盖关同步时两种撤回顺序和独立文件引擎。
- `apps/desktop/tests/remote_stream_preferences_test.cpp`：覆盖 4:4:4、分辨率、墙面切换和存档边界。
- `apps/desktop/tests/slint_popup_render_test.cpp`：覆盖原远端右键与本地左键交叠。
- `apps/desktop/xmake/targets.lua`：注册文件剪贴板回归和偏好测试依赖。
- `deps/thirdparty/slint/xmake.lua`：登记固定版本的窗口按键分发补丁及校验值。
- `deps/thirdparty/slint/patches/1.17.1-window-pointer-button.patch`：在 Slint 本地控件捕获前分发已领取的窗口按键。
- `docs/远控窗口操作与偏好.md`：说明关同步、色彩保留、分辨率恢复及墙面切换行为。
- `progress.md`：追加本轮修补和验证证据。
- 回滚点是本轮开始时的暂存区。备份后，对日志目录的 `修补-已跟踪文件.patch` 执行 `git apply --reverse --check <补丁路径>`，通过后执行 `git apply --reverse <补丁路径>`，再删除本轮新增的 `apps/desktop/tests/clipboard_file_sync_test.cpp` 和 `deps/thirdparty/slint/patches/1.17.1-window-pointer-button.patch`。这些步骤只回滚本轮工作树补丁。

## 2026-12-03 - Task: 修补 CrossDesk 第 2 轮独立复审的 5 项 Major

### What was done

- 已交给远端的拖动穿过工具条、菜单和拉手时保持连贯；本地按钮完整处理自己的点击。
- ID 与 LAN 从仅文件切换到桌面时，按宿主当前可用模式恢复完整手选分辨率。重存历史显示器会将该记录移入可恢复范围。
- 关窗退回 DeskHub 按宿主确认恢复墙面编码档。有其他有效 4:4:4 控制端时继续用 I444 采集。
- 关闭文件剪贴板同步时收回该会话旧的接收和发送项，保留取消及独立文件管理器；CI 缓存键随 Slint 补丁变化。

### Testing

- Xmake 3.1.1 增量构建 Windows x64 标准 Release 与 CUDA Release：两版配置及整机构建均退出 0，各 18 项 CI 对应测试均构建并运行成功，36 次运行均退出 0。
- M1 旧包复现覆盖工具条时没有移动回调。新包断言跨三个区域的移动坐标和次数，以及两种释放顺序、失焦和本地点击。
- M3 的 ID/LAN 存档与 wire 用例覆盖同逻辑异物理、宿主拒绝或接受、旧端不回传物理字段及恢复不写档。两入口复用同一个桌面升级流程。
- M5 的宿主编码请求夹具覆盖暂停改档、未刷新订阅即关窗、双控制端 4:2:0/4:4:4、拒绝和重试，并核对采集需求、墙面和设备偏好。两版整机都重编了分离 I444 与 NV12 尺寸的 DXGI 代码。
- M6 回归覆盖关闭抢先、提交抢先、关后重开、复制后收到旧 Ready 和原有两种延迟粘贴顺序；独立文件传输按字节校验通过。M7 旧实现复现第 33 条重存丢失，修复后完整对象前移，未知字段和 32 条 wire 上限保留。
- Slint 三平台补丁链应用通过。仅有上轮 Slint 包时，修订 2 查找新标识，不使用旧包；两版 slint_cpp.dll 与修订 2 包一致。
- 工作树、暂存区和相对 HEAD 的差异检查通过；MiniRTC 零差异。比对 ScreenCapturer 的 17 槽虚表和两版 WGC 的 5 个导出名称及序号，均保持一致。
- 构建及退出码见 %LOCALAPPDATA%\CrossDesk-Codex-482027a\修补-task_41623dac0991 的 standard-最终 和 cuda-最终。真实 Mac、双客户端 GPU、系统剪贴板和安装包、GitHub Actions 未实测。

### Notes

- `.github/workflows/build-windows.yml`：缓存主键包含 Slint 配方和补丁，保留前缀恢复。
- `apps/desktop/src/gui/application/gui_application.cpp`：保持远端拖动，在关闭剪贴板和退墙面时执行对应会话切换。
- `apps/desktop/src/gui/features/clipboard/clipboard_controller.h`：声明会话文件剪贴板开关入口。
- `apps/desktop/src/gui/features/clipboard/clipboard_file_transfer.cpp`：将发包、关闭和撤回排入同一提交顺序，清理旧收发项。
- `apps/desktop/src/gui/features/clipboard/clipboard_file_transfer.h`：定义提交锁、开关及旧工作的区分状态。
- `apps/desktop/src/gui/features/clipboard/clipboard_files_controller.cpp`：同步关闭传输并撤回排队和已发布的文件对象。
- `apps/desktop/src/gui/features/devices/session_device_manager.cpp`：根据在线控制端已应用的编码档更新共享采集格式。
- `apps/desktop/src/gui/features/devices/session_device_manager.h`：移除按单条连接强制设置采集格式的入口。
- `apps/desktop/src/gui/features/settings/remote_resolution_store.cpp`：显式重存时前移完整历史记录。
- `apps/desktop/src/gui/runtime/display_resolution_runtime.cpp`：沿用宿主原生模式检查和物理档申请流程。
- `apps/desktop/src/gui/runtime/display_resolution_state.h`：恢复队列保留物理像素，按宿主实际模式确认。
- `apps/desktop/src/gui/runtime/gui_runtime.h`：让宿主应用参数随分辨率请求一起传递。
- `apps/desktop/src/gui/runtime/peer_data_callbacks.cpp`：按宿主的应用结果记录编码参数并确认墙面恢复。
- `apps/desktop/src/gui/runtime/preview_subscriptions.h`：从有效控制端汇总已协商的采集需求。
- `apps/desktop/src/gui/runtime/stream_video_preferences.h`：返回墙面时安排单独编码切换，按确认状态重试。
- `apps/desktop/src/gui/ui/stream_window.slint`：持键移动从窗口转到视频坐标，保留本地控件事件。
- `apps/desktop/src/platform/windows/screen_capturer/screen_capturer_dxgi.cpp`：I444 和 NV12 分别使用自己的尺寸，切回 NV12 时按缓冲区尺寸判断是否重分配。
- `apps/desktop/src/platform/windows/screen_capturer/screen_capturer_win.cpp`：切换或重建采集后端时继承色彩需求。
- `apps/desktop/src/platform/windows/screen_capturer/screen_capturer_win.h`：只在色彩需求变化时更新采集后端。
- `apps/desktop/tests/clipboard_file_sync_test.cpp`：覆盖关闭与提交交叠、旧 Ready、重新开启和原延迟粘贴时序。
- `apps/desktop/tests/remote_stream_preferences_test.cpp`：覆盖 ID/LAN 的物理档恢复、墙面编码与共享采集需求、33 键历史前移。
- `apps/desktop/tests/slint_popup_render_test.cpp`：断言跨控件拖动的坐标、两种松键顺序和失焦取消。
- `deps/thirdparty/slint/patches/1.17.1-window-pointer-button.patch`：在本地命中处理前让窗口观察移动事件。
- `deps/thirdparty/slint/xmake.lua`：更新补丁 SHA-256 和只读修订号。
- `docs/远控窗口操作与偏好.md`：同步拖动、文件剪贴板、分辨率与墙面切换的使用行为。
- `libs/wire/include/display_resolution.h`：分辨率请求携带可选物理尺寸，并按完整尺寸比较。
- `libs/wire/src/remote_action.cpp`：兼容可选物理尺寸并验证其范围与完整性。
- `libs/wire/tests/wire_test.cpp`：覆盖新旧请求和物理尺寸校验，保持显示器列表严格上限。
- `progress.md`：追加本轮修补、验证和回滚记录。
- 回滚点：本轮开工前的工作树。令 $patch 指向 %LOCALAPPDATA%\CrossDesk-Codex-482027a\修补-task_41623dac0991\本轮修补.patch，在仓库根运行 git apply --reverse --check -p2 $patch；检查通过后运行 git apply --reverse -p2 $patch。补丁覆盖本轮改动，保留先前改动和暂存区。
