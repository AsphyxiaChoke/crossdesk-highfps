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

## 2026-12-04 - Task: CrossDesk 自用版批次 1：剥离普通视频订阅与主窗几何

### What was done

- 把普通远控的视频订阅、音频和主窗几何拆离墙面轮询。保留 200 ms 节流、请求去重、超过 5 秒未确认重试、多屏与仅文件偏好。

### Testing

- 发包基线为 `fdaf1945fb3cf793d145ca39cf9780e6e16bb1eb`。批次 1 补丁可正反向检查；从原代码核对普通订阅观察、去重、确认与重试顺序。
- 基线与净化前置夹具的 Slint 流渲染均退出 0。普通会话与窗口可见性回归结果见批次 5。

### Notes

- `apps/desktop/src/gui/application/gui_application.cpp`：把音频、主窗几何与普通会话订阅从共用墙面轮询中提取，保留调用顺序和节流。
- `apps/desktop/src/gui/application/gui_application.h`：声明提取后的音频、几何和视频订阅函数。
- 回滚点为批次 1 开始前。先撤回更晚的批次，再在仓库根运行 `git apply --reverse --check "D:\CrossDesk-stage2-verify\rollback-batch1.patch"`；退出 0 后运行 `git apply --reverse "D:\CrossDesk-stage2-verify\rollback-batch1.patch"`。

## 2026-12-04 - Task: CrossDesk 自用版批次 2：移除桌面墙及其后台会话

### What was done

- 移除第二主窗、墙面入口和后台探测，以及墙面实时预览、群控和专属档位。继续读写原分组，保留最近连接、文件管理、历史截图和旧端普通控制的兼容协议。

### Testing

- Slint 生成文件和无墙引用检查确认保留共用分组菜单；最终测试验证可见、隐藏与仅文件的订阅。独立的旧分组往返样本保留既有条目和墙面历史字段。
- 普通远控双机与旧宿主实机互通尚未验收。

### Notes

- `apps/desktop/src/gui/application/connection_window_state.h`：单列连接窗口的位置、尺寸与恢复状态。
- `apps/desktop/src/gui/application/gui_application.cpp`：删除第二主窗、墙面探测和布局切换，保留普通窗口、分组、文件窗和多显示器同步。
- `apps/desktop/src/gui/application/gui_application.h`：删除墙面专属入口与状态声明，保留共用连接能力。
- `apps/desktop/src/gui/application/window_presentation.h`：删除墙面特有的前后台模式判断。
- `apps/desktop/src/gui/features/clipboard/clipboard_controller.cpp`：移除墙面输入目标分支，保留普通剪贴板。
- `apps/desktop/src/gui/features/file_transfer/file_transfer_manager.h`：保留普通远控与文件管理器的传输上下文。
- `apps/desktop/src/gui/features/gallery/gallery_fullscreen_transition.h`：删除墙面全屏过渡。
- `apps/desktop/src/gui/features/gallery/gallery_stream_settings.h`：删除墙面帧率和分辨率档位。
- `apps/desktop/src/gui/features/gallery/gallery_window_state.h`：删除第二主窗和墙面恢复状态。
- `apps/desktop/src/gui/features/gallery/gallery_workspace.h`：保留历史分组的读取与合并写入，移除墙面工作区设置。
- `apps/desktop/src/gui/features/gallery/preview_bandwidth.h`：删除墙面预览带宽分配。
- `apps/desktop/src/gui/features/settings/settings_manager.cpp`：保持普通主窗和最近连接分组的存档。
- `apps/desktop/src/gui/runtime/connection_runtime.cpp`：去掉墙面预览建链与复用分支，保留 ID、普通和仅文件会话。
- `apps/desktop/src/gui/runtime/device_presence_request.h`：保留近期在线查询，删除墙面 ID 合并。
- `apps/desktop/src/gui/runtime/gui_runtime.cpp`：移除墙面组控与跟随输入，普通会话仍接收经过原有能力判断的输入。
- `apps/desktop/src/gui/runtime/gui_runtime.h`：删除组控和墙面运行入口声明。
- `apps/desktop/src/gui/runtime/lan_runtime.cpp`：去掉 LAN 的墙面预览参数，保留配对、连接与文件会话。
- `apps/desktop/src/gui/runtime/peer_data_callbacks.cpp`：移除墙面恢复分支，保留预览订阅协商与状态确认。
- `apps/desktop/src/gui/runtime/peer_event_handler.cpp`：去掉墙面建链所用状态，保留对端能力上报。
- `apps/desktop/src/gui/runtime/peer_media_callbacks.cpp`：移除墙面缩略图转换，保留普通画面与历史截图。
- `apps/desktop/src/gui/runtime/received_video_stats.h`：调整统计状态注释为普通视频用途。
- `apps/desktop/src/gui/runtime/remote_session.h`：删除墙面独占会话标志和恢复档状态。
- `apps/desktop/src/gui/runtime/runtime_state.h`：删除墙面相关全局状态。
- `apps/desktop/src/gui/runtime/stream_video_preferences.h`：保留普通偏好与协商降级、将窗口可见性结合到订阅需求。
- `apps/desktop/src/gui/ui/crossdesk_ui.slint`：取消墙面独占组件导出。
- `apps/desktop/src/gui/ui/gallery_network_dialog.slint`：删除墙面网络设置弹窗。
- `apps/desktop/src/gui/ui/gallery_settings.slint`：删除墙面专属设置。
- `apps/desktop/src/gui/ui/gallery_view.slint`：删除墙面组件。
- `apps/desktop/src/gui/ui/main_window.slint`：移除墙面入口、管理与群控弹窗并重排共用导航。
- `apps/desktop/src/platform/macos/gui/window_drag_mac.mm`：移除第二主窗的原生拖动交接，保留普通窗口拖动。
- `apps/desktop/src/platform/window_drag.h`：删除墙面专用跨窗拖动声明。
- 回滚点为批次 2 开始前。先撤回更晚的批次，再在仓库根运行 `git apply --reverse --check "D:\CrossDesk-stage2-verify\rollback-batch2.patch"`；退出 0 后运行 `git apply --reverse "D:\CrossDesk-stage2-verify\rollback-batch2.patch"`。

## 2026-12-04 - Task: CrossDesk 自用版批次 3：净化更新、公告与推广并同步包装

### What was done

- 移除桌面更新、公告和推广入口。关于页显示本机版本、构建标识、离线许可和诊断 ZIP。Windows 安装展示名为 CrossDesk 自用版，安装、服务、卸载和设备身份仍沿用原值。

### Testing

- 移植前标准 Windows x64 Release 整机增量构建退出 0；当时的 Slint 流框架检查通过。初次关于页点击探针退出 2，最终调整测试坐标后两版实测通过。
- 静态净化和最终包清单见批次 5。用合成日志验证离线 ZIP 条目、CRC 与本机构建信息通过；覆盖安装及联网抓包尚未验收。

### Notes

- `.github/FUNDING.yml`：移除仓库赞助入口。
- `.github/ISSUE_TEMPLATE/config.yml`：移除 Issue 模板的官网与推广联系入口。
- `.github/workflows/build-windows.yml`：移除旧升级器的产物核对。
- `README.md`：调整英文项目入口，保留连接和本地构建说明。
- `README_JA.md`：调整日文使用入口，移除推广和墙面内容。
- `README_RU.md`：调整俄文使用入口，移除推广和墙面内容。
- `README_ZH.md`：调整中文主入口与自用版说明。
- `apps/desktop/scripts/linux/package_deb.sh`：不再分发旧升级器，并清除已暂存的旧升级器文件。
- `apps/desktop/scripts/macos/pkg_arm64.sh`：不随 macOS arm64 包复制旧升级器。
- `apps/desktop/scripts/macos/pkg_x64.sh`：不随 macOS x64 包复制旧升级器。
- `apps/desktop/scripts/macos/sign_app.sh`：去掉旧升级器的签名处理。
- `apps/desktop/scripts/macos/verify_app.sh`：去掉旧升级器的校验处理。
- `apps/desktop/scripts/windows/nsis_script.nsi`：采用独立展示名，在覆盖流程定点清理旧升级器和 URLInfoAbout。
- `apps/desktop/scripts/windows/pkg_x64.ps1`：用独立 Windows 安装展示名输出打包信息。
- `apps/desktop/src/app/main.cpp`：拔除桌面内触发自更新的启动入口。
- `apps/desktop/src/config_center/config_center.cpp`：不再读写首启版本标记。
- `apps/desktop/src/config_center/config_center.h`：删除首启版本标记的配置接口。
- `apps/desktop/src/gui/application/application_state.h`：删除联网更新与版本提示的状态。
- `apps/desktop/src/gui/application/gui_application.cpp`：断开版本轮询、欢迎、公告和外链，接入关于页本机信息和离线导出。
- `apps/desktop/src/gui/application/gui_application.h`：删除更新、公告和外链回调声明。
- `apps/desktop/src/gui/application/signal_connection_indicator.h`：保留连接状态展示，删除更新徽标相关参数。
- `apps/desktop/src/gui/assets/localization/localization_data.h`：更新生成文案，保留共用字符串的索引。
- `apps/desktop/src/gui/features/about/about_catalog.cpp`：关于目录仅返回本地组件与许可证信息。
- `apps/desktop/src/gui/features/about/about_catalog.h`：移除许可证组件模型的外链字段。
- `apps/desktop/src/gui/features/feedback/diagnostic_export.cpp`：删除 ZIP 内的 GitHub Issue 引导。
- `apps/desktop/src/gui/runtime/announcement_inbox.cpp`：删除桌面公告收件箱和缓存实现。
- `apps/desktop/src/gui/runtime/announcement_inbox.h`：删除桌面公告收件箱接口。
- `apps/desktop/src/gui/runtime/connection_runtime.cpp`：移除远端升级提示和公告请求入口。
- `apps/desktop/src/gui/runtime/gui_runtime.cpp`：不向 MiniRTC 注册公告目录，也不再申请公告列表。
- `apps/desktop/src/gui/runtime/gui_runtime.h`：移除公告能力和列表请求声明。
- `apps/desktop/src/gui/runtime/peer_event_handler.cpp`：删除公告专用事件分流，保留近期在线消息。
- `apps/desktop/src/gui/runtime/remote_session.h`：删除远端升级提示记录，保留普通连接能力。
- `apps/desktop/src/gui/ui/about_panel.slint`：保留离线许可证面板，移除源码和官网跳转。
- `apps/desktop/src/gui/ui/announcement_text.h`：删除公告专属文案。
- `apps/desktop/src/gui/ui/crossdesk_ui.slint`：取消公告与推广等下线界面的导出。
- `apps/desktop/src/gui/ui/feedback_panel.slint`：删除带外链引导的独立反馈弹窗。
- `apps/desktop/src/gui/ui/icons/sponsors/SOURCES.md`：删除已下线赞助图标的来源条目。
- `apps/desktop/src/gui/ui/icons/sponsors/afdian.png`：删除爱发电推广图标。
- `apps/desktop/src/gui/ui/icons/sponsors/github.svg`：删除 GitHub 赞助图标。
- `apps/desktop/src/gui/ui/icons/sponsors/hualongai.png`：删除华龙算力赞助图片。
- `apps/desktop/src/gui/ui/icons/sponsors/kofi.png`：删除 Ko-fi 打赏图片。
- `apps/desktop/src/gui/ui/icons/sponsors/zhenapi.png`：删除真 API 赞助图片。
- `apps/desktop/src/gui/ui/main_window.slint`：更换主窗口及关于展示名，删除公告红点、升级入口、首启和推广组件。
- `apps/desktop/src/gui/ui/message_panel.slint`：删除公告列表面板。
- `apps/desktop/src/gui/ui/sponsor_strip.slint`：删除商业推广和打赏卡片组件。
- `apps/desktop/src/gui/ui/stream_window.slint`：移除远端旧版升级提示条，保持正常视频输入区域。
- `apps/desktop/src/gui/ui/ui_localization.h`：解绑下线 UI 的文案并保留共用索引。
- `apps/desktop/src/platform/windows/gui/application/local_host_application.cpp`：移除 GUI 到服务宿主的公告专用请求转发。
- `apps/desktop/src/platform/windows/gui/application/unattended_application.cpp`：不在 Windows 常驻服务宿主启用公告缓存。
- `apps/desktop/xmake/rules/about_resources.lua`：停止嵌入版本欢迎资料，保留第三方许可。
- `apps/desktop/xmake/targets.lua`：从桌面产品依赖解除升级相关模块和助手，保留独立测试目标。
- `apps/harmony/desktop-port/CMakeLists.txt`：同步 Harmony 桌面目标的升级和公告引用。
- `apps/harmony/scripts/build_desktop.py`：从 Harmony 桌面构建移除版本欢迎资源步骤。
- `docs/BUILD.md`：更新中文打包组件和手动换包说明。
- `docs/BUILD_EN.md`：同步英文构建与打包说明。
- `docs/CONNECTIONS.md`：更新连接指南中的纯净版使用入口。
- `docs/FAQ.md`：去除公告、升级和商业推广引导。
- `docs/README.md`：调整英文项目入口，保留连接和本地构建说明。
- `docs/UPDATER.md`：改为手动换包说明。
- `docs/USER_GUIDE.md`：更新中文桌面使用说明及近期连接入口。
- `docs/USER_GUIDE_EN.md`：同步英文使用说明及保留功能。
- `docs/VERSIONING.md`：区分发版版本信息与自用版运行行为。
- `docs/connection-architecture.md`：注明保留的信令和会话兼容边界。
- `docs/deskhub.md`：改为分组存档和协议兼容说明。
- `docs/gui-architecture.md`：更新普通主窗和会话职责。
- `localization/catalog.json`：移除公告、版本推送与推广文案并保留索引。
- 回滚点为批次 3 开始前。先撤回更晚的批次，再在仓库根运行 `git apply --reverse --check "D:\CrossDesk-stage2-verify\rollback-batch3.patch"`；退出 0 后运行 `git apply --reverse "D:\CrossDesk-stage2-verify\rollback-batch3.patch"`。

## 2026-12-04 - Task: CrossDesk 自用版批次 4：逐项移植两笔 Windows 上游优化

### What was done

- 在净化代码上依次移植 D3D11 私有纹理提交和全屏快捷键的初始化调整。MiniRTC 与 WGC ABI 沿用发包基线。

### Testing

- 两笔补丁逐项执行 `xmake b -y -j 8 crossdesk`，各退出 0。Windows 标准和 CUDA 实际 WGC 产物的 5 个导出及 17 槽虚表顺序相同。
- 源码复核保留 AMD 回读、独显与软件回退、尺寸重建、服务结束观察器重试和前台输入。GPU 表现及真实全屏快捷键尚未验收。

### Notes

- `apps/desktop/src/gui/application/gui_application.cpp`：移植 82b56a0，移除 Tick 的全屏注册，保留初始化回调及服务结束观察器重试。
- `apps/desktop/src/platform/windows/gui/d3d11_opengl_video.cpp`：移植 8662afa，在私有纹理转换整帧后复制并提交给 WGL。
- 回滚点为批次 4 开始前。先撤回更晚的批次，再在仓库根运行 `git apply --reverse --check "D:\CrossDesk-stage2-verify\rollback-batch4.patch"`；退出 0 后运行 `git apply --reverse "D:\CrossDesk-stage2-verify\rollback-batch4.patch"`。

## 2026-12-04 - Task: CrossDesk 自用版批次 5：补齐回归、构建与交付门禁

### What was done

- 按阶段 1 裁剪墙面专属用例，保留普通行为回归并检查旧端降级、仅文件与分组兼容性。补齐本地 Windows 构建和包检查，记录测试机验收边界。

### Testing

- Windows x64 Release 标准与 CUDA 的安装和便携共四种配置全部构建、制包并核查清单，退出 0。标准和 CUDA 安装配置各 29 项保留测试全部构建并运行成功。
- 初次仓库结构测试在盘根循环，指定源码目录后复现原基线的 HDR 头文件外露；收窄 include 范围后复跑通过。旧端订阅测试将码率 0 修正为 wire 字段省略；两版复跑通过。
- `git diff --check`、`git diff --exit-code HEAD -- deps/submodules/minirtc` 均退出 0，绝对路径产物及退出码见 `D:\CrossDesk-stage2-verify`。Linux/macOS/Harmony 仅静态核查，未实机编译。双机、GPU、实机安装、网络抓包和 Actions 尚未验收。

### Notes

- `.github/workflows/build-windows.yml`：补入 manifest、便携路径和仓库结构门禁。
- `apps/desktop/src/gui/ui/release_notes_text.h`：移除已下线欢迎页的文本加载适配。
- `apps/desktop/tests/remote_stream_preferences_test.cpp`：保留普通编码、分辨率和存档检查，新增可见、暂停、旧端能力及旧分组。
- `apps/desktop/tests/repository_structure_test.cpp`：在盘根结束定位，新增产品净化边界检查，保留私有头文件检查。
- `apps/desktop/tests/slint_popup_render_test.cpp`：改验本机关于与许可，保留 UU、显示器和输入交叠验证。
- `apps/desktop/tests/slint_ui_smoke_test.cpp`：从现有入口验证设置与菜单，保留普通控制动作，并启用 Release 的界面断言。
- `apps/desktop/xmake/targets.lua`：源文件扫描测试从仓库根运行，并收紧 Windows HDR 私有头文件范围。
- `apps/harmony/desktop-port/CMakeLists.txt`：同步最终删除的 Harmony 桌面源码和生成资源引用。
- `docs/USER_GUIDE.md`：补上自用版的使用与验收链接。
- `docs/自用纯净版使用与验收.md`：新增手动更换程序、联网边界和测试机验收说明。
- `docs/远控多显示器便签与独立窗口.md`：更新多显示器和独立窗口的可见与暂停行为。
- `docs/远控窗口操作与偏好.md`：更新普通、仅文件及暂停时的偏好规则。
- `progress.md`：追加五批次实施、验证与回滚记录。
- 回滚点为批次 5 开始前。先撤回更晚的批次，再在仓库根运行 `git apply --reverse --check "D:\CrossDesk-stage2-verify\rollback-batch5.patch"`；退出 0 后运行 `git apply --reverse "D:\CrossDesk-stage2-verify\rollback-batch5.patch"`。
- 全部回滚可使用 `D:\CrossDesk-stage2-verify\rollback-stage2.patch`，同样先做反向检查。源码补丁不触及真实安装和用户资料。

## 2026-12-04 - Task: Android 自用版与独立 APK 工作流（阶段 2）

### What was done

- 自用版采用独立包名和中英文名称，安卓安装序号为 8。设置中的关于页与隐私政策可离线阅读，更新查询、升级提示、公告入口与公告注册已退役。
- 保留默认及自建 ID 信令、最近设备在线、LAN 直连、TURN、可信设备、预览、文件和剪贴板及后台会话；悬浮球在屏边半隐藏时可继续触摸，虚拟鼠标选择可跨会话记忆，电脑键盘支持长按连删。
- Android Actions 单独构建 arm64、验证源码和离线资料，并在指定环境签名后交付 APK 和 SHA-256。

### Testing

- HEAD 核对为 `b20d62d8346a6ba0a6712f952905eb98758b31cd`；`git diff --check`、MiniRTC、Windows 工作流、公共隐私政策及其他平台产物的零差异检查通过。
- 本地化生成及 `--check`、客户端版本一致性检查通过；Windows 用仓库外时区夹具运行版本入口输出 `1.7.8 / 8 / v1.7.8-20261204`。4 个 Android Python 入口语法检查通过；4 项原生工具选择逻辑测试、分支来源干跑和 APK 正反例通过。
- Android workflow YAML、9 段 `bash -n`、16 项分支/模式条件和缺签名配置的失败分支通过离线检查。40 个生产 Java 类、9 个仪器测试类、12 种资源、27 个 Java/JNI 声明与实现通过静态核对。
- 在本机用既有 MSVC 工具链重新编译并运行仓库结构和 Android C++ 画面流水线测试，均退出 0。未运行 Gradle、Android 仪器测试、GitHub Actions、真实 APK 签名或真机远程会话。

### Notes

- `.github/workflows/build-android.yml`（新增）：新增两个指定分支的 Android 构建、独立验签及 APK/SHA-256 制品交付。
- `apps/android/README.md`（修改）：更新自用版安装、交互、离线隐私说明、构建签名与设备测试方法。
- `apps/android/app/build.gradle`（修改）：为自用版设置独立 applicationId，保留 Java 命名空间及工具链配置。
- `apps/android/app/src/main/AndroidManifest.xml`（修改）：从应用名资源读取桌面显示名称。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/AboutPages.java`（修改）：展示可复制的完整提交和源码出处，保留离线许可与构建说明。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/AnnouncementInbox.java`（删除）：退役公告请求和本地公告读取状态逻辑。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/AnnouncementText.java`（删除）：退役公告正文解析和网址跳转。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/AnnouncementView.java`（删除）：退役公告详情和列表界面。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/AppUpdateChecker.java`（删除）：退役本机的版本查询。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/BackgroundSession.java`（修改）：移除仅用于公告的后台回调。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/LocalizationKeys.java`（修改）：再生 Android 语言资源索引。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/MainActivity.java`（修改）：移除更新与公告入口，接入虚拟鼠标显隐设置和分组标签。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/MobileUi.java`（修改）：移除孤立的公告信封和刷新图标。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/NativeSession.java`（修改）：退役更新和公告的 Java JNI 声明及回调，保留设备在线查询。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/PrivacyPolicyDocument.java`（修改）：为 Android 离线政策保留中英选择并识别英文日期标题。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/RemoteKeyboard.java`（修改）：支持软键盘 Backspace/Delete 连删和结束条件。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/RemoteSessionService.java`（修改）：用同一应用名资源显示前台通知标题。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/RemoteVersionCheck.java`（删除）：退役远端旧版检查和升级提示。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/SessionControls.java`（修改）：修复悬浮球触区并共享虚拟鼠标显隐设置。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/VirtualMousePreference.java`（新增）：实现默认可见、跨会话记忆、临时隐藏与偏好分离。
- `apps/android/app/src/main/res/values-b+zh+Hans/app_branding.xml`（新增）：独立保存该语言的自用版应用名称。
- `apps/android/app/src/main/res/values-b+zh+Hans/strings.xml`（修改）：由目录再生该语言的 Android 文案。
- `apps/android/app/src/main/res/values-b+zh+Hant/app_branding.xml`（新增）：独立保存该语言的自用版应用名称。
- `apps/android/app/src/main/res/values-b+zh+Hant/strings.xml`（修改）：由目录再生该语言的 Android 文案。
- `apps/android/app/src/main/res/values-de/strings.xml`（修改）：由目录再生该语言的 Android 文案。
- `apps/android/app/src/main/res/values-es/strings.xml`（修改）：由目录再生该语言的 Android 文案。
- `apps/android/app/src/main/res/values-fr/strings.xml`（修改）：由目录再生该语言的 Android 文案。
- `apps/android/app/src/main/res/values-iw/strings.xml`（修改）：由目录再生该语言的 Android 文案。
- `apps/android/app/src/main/res/values-ja/strings.xml`（修改）：由目录再生该语言的 Android 文案。
- `apps/android/app/src/main/res/values-ko/strings.xml`（修改）：由目录再生该语言的 Android 文案。
- `apps/android/app/src/main/res/values-pt/strings.xml`（修改）：由目录再生该语言的 Android 文案。
- `apps/android/app/src/main/res/values-ru/strings.xml`（修改）：由目录再生该语言的 Android 文案。
- `apps/android/app/src/main/res/values-tr/strings.xml`（修改）：由目录再生该语言的 Android 文案。
- `apps/android/app/src/main/res/values/app_branding.xml`（新增）：独立保存该语言的自用版应用名称。
- `apps/android/app/src/main/res/values/strings.xml`（修改）：由目录再生该语言的 Android 文案。
- `apps/android/gradle.properties`（修改）：将 Android 安装序号从 7 增至 8。
- `apps/android/licenses/OPEN_SOURCE_NOTICE.txt`（修改）：说明可离线查阅应用源码出处和仓库内 MiniRTC 源码树。
- `apps/android/native/rtc_bridge.cpp`（修改）：移除版本检查及公告 JNI、公告注册与事件 8，保留设备在线事件 9。
- `apps/android/native/xmake.lua`（修改）：移除 Android 不再调用的版本检查实现链接。
- `apps/android/scripts/generate_notices.py`（修改）：打包 Android 隐私政策和当次构建的 fork 提交、MiniRTC 树及配方出处。
- `apps/android/test/android/java/cn/crossdesk/mobile/AnnouncementInboxTest.java`（删除）：退役已删除公告逻辑的用例。
- `apps/android/test/android/java/cn/crossdesk/mobile/AppUpdateCheckerTest.java`（删除）：退役已删除本机更新检查的用例。
- `apps/android/test/android/java/cn/crossdesk/mobile/RemoteVersionCheckTest.java`（删除）：退役已删除远端旧版检查的用例。
- `apps/android/test/android/java/cn/crossdesk/mobile/VirtualMousePreferenceTest.java`（新增）：恢复默认显隐、设置与会话共用偏好、临时隐藏的仪器测试。
- `apps/android/test/verify_apk.py`（修改）：增加包名和源码核对参数，按规范化换行比较完整的 Android 隐私正文。
- `apps/android/隐私政策.md`（新增）：新增中英离线隐私政策，说明默认和自建信令、本地数据与隐私授权。
- `docs/安卓自用版构建与交付.md`（新增）：说明 CI 触发、证书保管、下载复验、续版与真机验收。
- `localization/catalog.json`（修改）：仅调整 Android 平台的废弃和新增入口文案映射，保留跨端条目与顺序。
- `progress.md`（修改）：在末尾追加本轮实施、验证与回滚记录。

- 回滚点：`b20d62d8346a6ba0a6712f952905eb98758b31cd`。若批准撤销本轮且之后没有新增改动，先核对清单，按清单对每个「修改/删除」路径运行 `git restore --source=b20d62d8346a6ba0a6712f952905eb98758b31cd -- <路径>`，再按清单逐一移出八个「新增」文件。

## 2026-12-04 - Task: 同步 Android 双指滚轮（PR #510）

### What was done

- 在 Android 的两种鼠标模式中接入双指四向滚轮，原始比例和放大后均可使用。双指捏合缩放本地画面，放大后可用三指平移。
- 滚轮以当前光标或虚拟鼠标箭头尖端为落点，并适配 Linux X11、Wayland 的定位与方向约定。
- 同步 12 种语言的 Android 手势提示，将自用版从 1.7.8 b8 递增到 1.7.8 b9，补充真机覆盖验收说明。

### Testing

- HEAD 为 `a4800a477ff937f89a8360c27a0a2ccf8387d861`；`git diff --check` 与全部保护路径的 `git diff --exit-code HEAD -- …` 退出 0。
- `python -B localization/generate.py --check`、`python -B scripts/version.py check client` 均退出 0；确认 Android `1.7.8 / b9`，iOS b8、鸿蒙 b10003，桌面、iOS、鸿蒙生成产物零差异。
- 在仓库外使用 MSVC 编译并运行 `wire_test`、`repository_structure_test`、`controller_protocol_test`、`video_pipeline_test`，均退出 0。Wire 用例验证可选字段缺失、真值重编码和非法类型降级。
- 静态核对 9 个实现与测试 Java 文件、生成的资源映射及 27 组 Java/JNI 方法签名；两条新资源已进入 12 种语言，Android 净化审计未发现新增更新、公告或外链跳转。
- 本机无可用 JDK/Android SDK。未运行 Gradle 或 Android 仪器测试，未生成或签名 APK；覆盖升级和真实远程会话仍待验收。

### Notes

- `apps/android/app/src/main/java/cn/crossdesk/mobile/TwoFingerGesture.java`（新增）：区分双指滑动与捏合，并识别三指平移。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/TwoFingerScroll.java`（新增）：累计滚轮整格、保留余量并判定转轴。
- `apps/android/test/android/java/cn/crossdesk/mobile/TwoFingerScrollTest.java`（新增）：覆盖手势判定、滚轮余量及转轴的 15 项上游用例。
- `apps/android/test/android/java/cn/crossdesk/mobile/RemoteVideoMouseGestureTest.java`（新增）：覆盖合成触点路由和 X11/Wayland 滚轮落点、方向的 12 项用例。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/RemoteMouseInput.java`（修改）：统一滚轮发送并补充 Linux 的定位和方向处理。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/RemoteViewport.java`（修改）：在一次视口约束中处理捏合缩放和焦点平移。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/NativeSession.java`（修改）：从宿主信息读取滚轮后端。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/RemoteVideoView.java`（修改）：接入多指手势和滚轮落点，更新无障碍描述。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/MainActivity.java`（修改）：只更新三指平移提示。
- `localization/catalog.json`（修改）：保留跨端旧提示，仅更新 Android 的两条提示及对应翻译。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/LocalizationKeys.java`（再生）：更新两个 Android 文案资源 ID。
- `apps/android/app/src/main/res/values/strings.xml`（再生）：刷新默认英语的两条手势文案。
- `apps/android/app/src/main/res/values-b+zh+Hans/strings.xml`（再生）：刷新简体中文的两条手势文案。
- `apps/android/app/src/main/res/values-b+zh+Hant/strings.xml`（再生）：刷新繁体中文的两条手势文案。
- `apps/android/app/src/main/res/values-de/strings.xml`（再生）：刷新德语的两条手势文案。
- `apps/android/app/src/main/res/values-es/strings.xml`（再生）：刷新西班牙语的两条手势文案。
- `apps/android/app/src/main/res/values-fr/strings.xml`（再生）：刷新法语的两条手势文案。
- `apps/android/app/src/main/res/values-iw/strings.xml`（再生）：刷新希伯来语的两条手势文案。
- `apps/android/app/src/main/res/values-ja/strings.xml`（再生）：刷新日语的两条手势文案。
- `apps/android/app/src/main/res/values-ko/strings.xml`（再生）：刷新韩语的两条手势文案。
- `apps/android/app/src/main/res/values-pt/strings.xml`（再生）：刷新巴西葡萄牙语的两条手势文案。
- `apps/android/app/src/main/res/values-ru/strings.xml`（再生）：刷新俄语的两条手势文案。
- `apps/android/app/src/main/res/values-tr/strings.xml`（再生）：刷新土耳其语的两条手势文案。
- `libs/wire/include/remote_action.h`（修改）：为宿主信息增加可选 Wayland 鼠标能力。
- `libs/wire/src/remote_action.cpp`（修改）：透传真值、默认省略并安全读取非布尔值。
- `libs/wire/tests/wire_test.cpp`（修改）：验证默认省略、真值重编码和畸形值降级。
- `apps/android/gradle.properties`（修改）：将 Android 安装序号从 8 增至 9。
- `apps/android/README.md`（修改）：同步手势使用方法和测试范围。
- `docs/USER_GUIDE.md`（修改）：同步 Android 的滚动、缩放与平移说明。
- `docs/安卓自用版构建与交付.md`（修改）：补充四向滚动和 b8 到 b9 的真机覆盖验收。
- `progress.md`（追加）：记录实施、验证及回滚点。

- 回滚点：`a4800a477ff937f89a8360c27a0a2ccf8387d861`。需要回滚时，先核对清单和当前 diff，保存后续修改；对上述修改、再生和日志路径逐一执行 `git restore --source=a4800a477ff937f89a8360c27a0a2ccf8387d861 --worktree -- <路径>`，再对 4 个新增文件逐一执行 `Remove-Item -LiteralPath '<路径>'`。本轮保留工作区改动。

## 2026-12-04 - Task: Android 自用版客户端内 OTA 更新（阶段 2B）

### What was done

- 接入自建 HTTPS 更新源 `https://8.138.201.116/crossdesk-releases/version.json`，保持零 AndroidX 生产依赖、零 `BuildConfig` 依赖与零 JNI 改动。通过零依赖只读 `PersonalUpdateApkProvider`（`android:authorities="${applicationId}.ota.fileprovider"`、`exported="false"`、`grantUriPermissions="true"`）向系统安装器提供 `cacheDir/ota/` 内的已校验 APK，避免与官方 `cn.crossdesk.mobile` 冲突。
- 严格校验 `schema_version == 1`、ISO-8601 `published_at`、RFC 8259 JSON token 与重复键、`.apk` 文件名白名单、完整固定 HTTPS 前缀 URL、64 位小写 SHA-256、字节上限及 64 KiB 清单上限；仅按整数 `remote.version_code > localVersionCode`（经 `PackageManager` 读取，兼容 API 26–36）判定新版，绝不降级或凭 `version_name` 误报。
- 仅在已同意联网授权后每进程静默检查一次；有新版时仅在首页「设置」按钮和设置页「关于」入口亮起轻量小红点，无强制弹窗。「关于」页展示版本、体积、更新说明、进度条、取消按钮与手动检查入口；下载到 `cacheDir/ota/` 后进行流式 + 落盘双阶段 SHA-256/大小校验以及 `PackageManager.getPackageArchiveInfo` 包名/版本号/当前签名证书指纹预检，处理 Android 8.0+ 未知来源授权引导及 OEM 杀进程返回缓存复用；撤回联网授权立即停止检查/下载并熄灭红点；应用启动后台清理过期 `.apk` 与半成品。
- 仅面向 `platforms.android` 补齐 26 条 12 语言文案并生成资源，递增 Android 安装序号 `crossdeskVersionCode` 为 `10`（`1.7.8 b10`），同步更新离线隐私政策、APK/Manifest/DEX 验包门禁、Android CI JVM 单测门禁及文档。

### Testing

- 基线 `git rev-parse HEAD` 为 `e5238aa841941623a2d7ba75ffcb01bc8b391ecd`；`git diff --check`、保护路径（`deps/submodules/minirtc`、`.github/workflows/build-windows.yml`、`PRIVACY.md`、`apps/desktop`、`apps/ios`、`apps/harmony`）以及 `apps/android/native`、`apps/android/licenses` 的 `git diff --exit-code HEAD -- …` 均退出 0。
- `python -B localization/generate.py --check`（1065 键、12 语言）与 `python -B scripts/version.py check client`（确认 `1.7.8 / b10`）均退出 0；47 个主源码 Java 文件中的全部 `L10n.tr`/`L10n.format` 键与 `LocalizationKeys.java`（420 键）及 12 份 `strings.xml` 完全对齐。
- 干跑 `apps/android/scripts/generate_notices.py`（6 份构建文档与更新后 `PRIVACY.md` 逐字节一致）；对 `apps/android/test/verify_apk.py` 执行合成 16 KB 对齐 arm64 APK 验包、隐私失配反例、6 项 DEX 禁域/明文 HTTP 反例、2 项 `verify_ota_manifest` 正例（含 `aapt2` 布尔字面量与 `(type 0x12)` 十六进制形式）与 5 项反例，全部通过；`py_compile` 检查退出 0。
- `.github/workflows/build-android.yml` 通过 PyYAML 解析，全部 9 段 Shell 脚本经 Git Bash `bash -n` 通过（本机未安装 `actionlint`，未执行 `actionlint` 静态规则检查）。
- 静态审查 47 个生产 Java、1 个 JVM 单测、12 个仪器测试及 14 份 XML：生产代码零 AndroidX、零 `BuildConfig`、零 TLS 校验绕过、27 组 JNI 方法零改动，静态净化审计确认 `apps/android/` 无官方更新/下载/公告域名回流；使用本机 MSVC 17.14.45 编译并运行 `apps/desktop/tests/repository_structure_test.cpp` 退出 0。
- 本机无 JDK/Android SDK，未运行 Gradle 编译、`:app:testDebugUnitTest` / `:app:testReleaseUnitTest`、Android 仪器测试或真机 OTA 覆盖升级，留待 GitHub Actions 与真机验收。

### Notes

- `apps/android/app/src/main/java/cn/crossdesk/mobile/PersonalUpdateManifest.java`（新增）：`version.json` v1 严格解析、token/重复键校验、白名单与整数 `version_code` 比较。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/PersonalUpdateClient.java`（新增）：平台默认 TLS `HttpsURLConnection` 清单拉取、禁重定向、64 KiB 分块下载、双阶段 SHA-256 校验与可取消请求。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/PersonalUpdateApkProvider.java`（新增）：零依赖只读 `ContentProvider`，严锁 `cacheDir/ota/<safe>.apk` 路径与符号链接边界。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/PersonalUpdateInstaller.java`（新增）：API 26–36 兼容版本读取、包名/版本/当前签名证书预检与安装/授权 Intent 构造。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/PersonalUpdateManager.java`（新增）：进程级单例状态机、启动静默检查、缓存复用、授权撤回清理与过期包异步清理。
- `apps/android/test/unit/java/cn/crossdesk/mobile/PersonalUpdateCoreTest.java`（新增）：覆盖清单解析矩阵、版本比较、白名单拦截、环回 TLS 重定向/证书拒收、篡改/取消删 `.part` 的 JVM 单测。
- `apps/android/test/android/java/cn/crossdesk/mobile/PersonalUpdateInstrumentedTest.java`（新增）：覆盖只读 Provider、路径穿越拒绝、安装 Intent 与隐私门控/撤回的仪器测试。
- `apps/android/app/src/main/AndroidManifest.xml`（修改）：新增 `REQUEST_INSTALL_PACKAGES` 与 `${applicationId}.ota.fileprovider` 私有只读 Provider 声明。
- `apps/android/app/build.gradle`（修改）：保持零生产依赖，配置 `test` 源集/资源集与测试期 `junit` / `org.json`。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/CrossDeskApplication.java`（修改）：启动后台异步清理过期 OTA 缓存。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/MobileUi.java`（修改）：新增 `badgeDot()` 轻量红点控件。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/MainActivity.java`（修改）：接入首页设置与设置页关于红点、启动检查、授权撤回联动、未知来源授权返回恢复与旋转状态保持。
- `apps/android/app/src/main/java/cn/crossdesk/mobile/AboutPages.java`（修改）：显示构建号与可原地刷新的 OTA 更新卡片。
- `apps/android/test/android/java/cn/crossdesk/mobile/PrivacyConsentTest.java`（修改）：隔离启动自动 OTA 检查，保持隐私与信令用例独立。
- `localization/catalog.json`、`apps/android/app/src/main/java/cn/crossdesk/mobile/LocalizationKeys.java` 与 12 份 `apps/android/app/src/main/res/values*/strings.xml`（修改/再生）：新增 26 条 Android 平台 12 语言 OTA 文案。
- `apps/android/gradle.properties`（修改）：`crossdeskVersionCode` 由 `9` 递增至 `10`。
- `apps/android/隐私政策.md`（修改）：中英文如实说明自建更新源 `8.138.201.116` 与授权撤回边界。
- `apps/android/test/verify_apk.py`（修改）：新增 `verify_ota_manifest` 与 `verify_ota_dex` 门禁。
- `.github/workflows/build-android.yml`（修改）：Debug/Release 构建同步运行 `:app:testDebugUnitTest` / `:app:testReleaseUnitTest`。
- `apps/android/README.md`、`docs/安卓自用版构建与交付.md`、`progress.md`（修改/追加）：同步使用说明、真机 OTA 验收步骤与实施记录。

- 回滚点：`e5238aa841941623a2d7ba75ffcb01bc8b391ecd`。需要回滚时，先保存后续改动，对上述修改/再生路径执行 `git restore --source=e5238aa841941623a2d7ba75ffcb01bc8b391ecd --worktree -- <路径>`，并删除 7 个新增文件。本轮保留工作区未提交改动。
