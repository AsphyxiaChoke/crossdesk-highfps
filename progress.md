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

## 2026-12-04 - Task: 官方修复阶段 2，批次 1：P0 首帧与静止画面恢复

### What was done

- 补回设备 ID 控制端的视频接收回调；控制端只注册收看所需流。显示窗口独立记录渲染完成的唤醒，消费一次后清除，后续静止帧仍可触发同步。

### Testing

- `connection_status_protocol_test`：标准构建/运行、CUDA 构建/运行 = 0 / 0 / 0 / 0。
- `slint_stream_render_test`：标准构建/运行、CUDA 构建/运行 = 0 / 0 / 0 / 0。
- P0-A 是源码断言；P0-B 使用实际 Presenter 及模拟渲染完成，不涉及真实 GPU。

### Notes

- `apps/desktop/src/gui/runtime/connection_runtime.cpp`：为 viewer 设置接收回调，并注册零条本地显示发送流。
- `apps/desktop/src/gui/runtime/gui_runtime.cpp`：被控连接模板明确不订阅视频帧。
- `apps/desktop/src/gui/rendering/slint_video_presenter.cpp`：用 release/acquire 同步每窗渲染完成与待刷新状态。
- `apps/desktop/src/gui/rendering/slint_video_presenter.h`：声明仅测试构建使用的渲染完成模拟入口。
- `apps/desktop/tests/connection_status_protocol_test.cpp`：锁定 viewer 回调位置、参数构造及零发送显示流。
- `apps/desktop/tests/slint_stream_render_test.cpp`：测试首帧唤醒、刷新清零、第二帧和跨窗口隔离。
- `apps/desktop/xmake/targets.lua`：让 Windows 离屏流测试编译同一套 Presenter 及它所需的标准和 CUDA 头文件。
- 回滚点为 `b20d62d8346a6ba0a6712f952905eb98758b31cd`；先执行 `git apply --reverse --check "D:\cd1204\rollback-1204.patch"`，退出 0 后去掉 --check 撤回本轮源码和文档。保留进度日志历史。

## 2026-12-04 - Task: 官方修复阶段 2，批次 2：MiniRTC 五笔源码移植

### What was done

- 先逐文件并入 9096c8b、aa3f9c9，再并入 0ff622d、5daea15、967a55b。RTP 入站去重、Quick Sync 动态参数、H.265 超时中止与上报落地；保留 8M/12M/144 FPS、I444/Ex API、饱和统计和解码门控。

### Testing

- `io_statistics_bitrate_test`：标准构建/运行、CUDA 构建/运行 = 0 / 0 / 0 / 0。
- `video_decode_gate_test`：标准构建/运行、CUDA 构建/运行 = 0 / 0 / 0 / 0。
- `video_callback_lifetime_test`：标准构建/运行、CUDA 构建/运行 = 0 / 0 / 0 / 0。
- 标准/CUDA 真实构建 MiniRTC。饱和统计和解码门控测试见上。

### Notes

- `deps/submodules/minirtc/src/api/minirtc.h`：在流量回调末尾补充持续 H.265 超时的流 ID。
- `deps/submodules/minirtc/src/media/media_codec.h`：增加帧率原地更新和超时查询的虚接口，保留原档位和色度选项。
- `deps/submodules/minirtc/src/media/video/encode/wmf/windows_capture_encoder.cpp`：原地更新帧率上限时校验 I444，并转报编码器状态。
- `deps/submodules/minirtc/src/media/video/encode/wmf/wmf_video_encoder.cpp`：合入驱动缓冲重试、Quick Sync 调优、动态码率与 HEVC 连续超时控制。
- `deps/submodules/minirtc/src/media/video/encode/wmf/wmf_video_encoder.h`：声明帧率限制更新和持久超时查询。
- `deps/submodules/minirtc/src/transport/channel/audio_channel_receive.cpp`：删除音频通道入口的重复字节计数。
- `deps/submodules/minirtc/src/transport/channel/rtp_video_receiver.cpp`：归一视频 RTP 字节与包数的统计入口。
- `deps/submodules/minirtc/src/transport/channel/rtp_video_receiver.h`：去掉对照上游已不再使用的重复计数状态。
- `deps/submodules/minirtc/src/transport/channel/video_channel_receive.cpp`：删除视频通道入口的重复字节计数。
- `deps/submodules/minirtc/src/transport/ice_transport_controller.cpp`：帧率快速路径比较色度，汇总最近捕获流的 HEVC 超时。
- `deps/submodules/minirtc/xmake.lua`：把已有饱和码率测试注册为可独立运行的构建目标。
- 回滚点为 `b20d62d8346a6ba0a6712f952905eb98758b31cd`；先执行 `git apply --reverse --check "D:\cd1204\rollback-1204.patch"`，退出 0 后去掉 --check 撤回本轮源码和文档。保留进度日志历史。

## 2026-12-04 - Task: 官方修复阶段 2，批次 3：桌面文案统一生成

### What was done

- 为渲染器、配对和持续 H.265 超时补充四条桌面文案（12 种语言），保持 Slint 固定索引表与移动资源无差异。

### Testing

- python -B localization/generate.py --check 退出 0；固定 Slint 索引块与移动端保护路径无差异。

### Notes

- `localization/catalog.json`：登记四条及其桌面目标，不改移动端清单或 Slint 索引表。
- `apps/desktop/src/gui/assets/localization/localization_data.h`：运行生成器得到桌面文案资源。
- 回滚点为 `b20d62d8346a6ba0a6712f952905eb98758b31cd`；先执行 `git apply --reverse --check "D:\cd1204\rollback-1204.patch"`，退出 0 后去掉 --check 撤回本轮源码和文档。保留进度日志历史。

## 2026-12-04 - Task: 官方修复阶段 2，批次 4：Windows 键盘、采集和安装目录

### What was done

- 补齐 MinGW Unicode 家目录，修复 Num Lock、左右修饰键和 Caps Lock 事件。Windows 采集异步停止期间保护辅屏，多显卡环境补充 GDI 回退。x64 首装使用 Program Files，保留旧安装路径和清理脚本。

### Testing

- `windows_keyboard_capturer_test`：标准构建/运行、CUDA 构建/运行 = 0 / 0 / 0 / 0。
- `windows_mouse_controller_safety_test`：标准构建/运行、CUDA 构建/运行 = 0 / 0 / 0 / 0。
- `macos_keyboard_modifier_state_test`：标准构建/运行、CUDA 构建/运行 = 0 / 0 / 0 / 0。
- `windows_manifest_resource_test`：标准构建/运行、CUDA 构建/运行 = 0 / 0 / 0 / 0。
- Slint 八补丁顺序应用退出 0；标准/CUDA WGC 五导出及 ScreenCapturer 17 槽一致。

### Notes

- `apps/desktop/scripts/windows/nsis_script.nsi`：将首次安装目录设为 Program Files 64 位，保留 InstallDirRegKey。
- `apps/desktop/src/platform/macos/input/keyboard/keyboard_capturer.cpp`：根据左右修饰键状态清理丢失的释放事件。
- `apps/desktop/src/platform/macos/input/keyboard/keyboard_capturer.h`：同步 macOS 修饰键状态结构。
- `apps/desktop/tests/windows_keyboard_capturer_test.cpp`：覆盖 Num Lock、左右修饰键和普通扫描码。
- `apps/desktop/src/platform/windows/input/windows_keyboard_input.h`：集中定义普通键、特殊键、左右修饰键的注入编码。
- `apps/desktop/src/platform/windows/input/keyboard/keyboard_capturer.cpp`：复用键盘注入构造，并保留左右原生按键的标识。
- `apps/desktop/src/platform/windows/service/session_helper_main.cpp`：服务会话使用同一键盘构造，避免行为差异。
- `apps/desktop/src/platform/windows/screen_capturer/screen_capturer_dxgi.cpp`：标记 Intel/NVIDIA DXGI 不支持时的 GDI 回退。
- `apps/desktop/src/platform/windows/screen_capturer/screen_capturer_dxgi.h`：保存请求回退的采集后端并保留 I444 状态。
- `apps/desktop/src/platform/windows/screen_capturer/screen_capturer_win.cpp`：将采集停止交给既有采集任务，清理辅路后再释放后端。
- `apps/desktop/src/platform/windows/screen_capturer/screen_capturer_win.h`：通过非虚 TryStop 与管理任务暴露异步停止进度。
- `apps/desktop/src/gui/features/devices/session_device_manager.cpp`：异步等待时持续处理 UI，保护多屏不被提前拉起。
- `apps/desktop/src/gui/features/devices/session_device_manager.h`：保存当前采集停止状态。
- `apps/desktop/src/gui/features/input/keyboard_controller.cpp`：恢复 Linux Caps Lock 抬起与左右键转换。
- `apps/desktop/src/gui/features/input/remote_input_dispatcher.cpp`：查询排队、运行和阻塞的输入任务。
- `apps/desktop/src/gui/features/input/remote_input_dispatcher.h`：暴露完整待处理输入查询。
- `deps/thirdparty/slint/xmake.lua`：为 Linux 登记两个精确哈希的补丁。
- `deps/thirdparty/slint/patches/1.17.1-winit-caps-lock.patch`：恢复 Linux Caps Lock，原样保留 Unix LF。
- `deps/thirdparty/slint/patches/1.17.1-winit-right-alt.patch`：区分右 Alt，原样保留 Unix LF。
- `libs/controller/src/file_browser.cpp`：补齐 MinGW 主目录环境变量的宽字符读取。
- 回滚点为 `b20d62d8346a6ba0a6712f952905eb98758b31cd`；先执行 `git apply --reverse --check "D:\cd1204\rollback-1204.patch"`，退出 0 后去掉 --check 撤回本轮源码和文档。保留进度日志历史。

## 2026-12-04 - Task: 官方修复阶段 2，批次 5：渲染器、配对与持续编码警告

### What was done

- 沿用环境变量优先的 Slint 选择，为 Win10 Radeon 自动规避工具条闪烁。配对拒绝给出下一步；视频设置等确认时保留请求。H.265 持续超时仅提示对应显示器窗口，避开 UU 工具条，不由 3 秒定时器自动隐藏。

### Testing

- `crossdesk_wire_test`：标准构建/运行、CUDA 构建/运行 = 0 / 0 / 0 / 0。
- `remote_stream_preferences_test`：标准构建/运行、CUDA 构建/运行 = 0 / 0 / 0 / 0。
- `slint_ui_smoke_test`：标准构建/运行、CUDA 构建/运行 = 0 / 0 / 0 / 0。
- `slint_popup_render_test`：标准构建/运行、CUDA 构建/运行 = 0 / 0 / 0 / 0。
- 设置、配对、持久编码提示与上一版基础界面均完成离屏检查，厂商 GPU 与双机留待实机。

### Notes

- `apps/desktop/src/config_center/config_center.cpp`：读取并原子持久化渲染后端设置。
- `apps/desktop/src/config_center/config_center.h`：声明渲染后端的读写接口。
- `apps/desktop/src/config_center/slint_backend_preference.h`：定义三个渲染后端选项和存储值。
- `apps/desktop/tests/remote_stream_preferences_test.cpp`：覆盖默认后端、持久化与未知值回退。
- `apps/desktop/tests/slint_ui_smoke_test.cpp`：验证设置项、配对和编码警告属性。
- `apps/desktop/src/platform/windows/gui/slint_backend.cpp`：按覆盖顺序选择后端，并处理 Radeon 探针结果。
- `apps/desktop/src/platform/windows/gui/slint_backend.h`：对接后端选择和探针返回码。
- `apps/desktop/src/platform/windows/gui/slint_renderer_probe.cpp`：检测符合闪烁回退条件的 Win10 Radeon 环境。
- `apps/desktop/src/gui/application/gui_application.cpp`：协调主窗设置、配对拒绝、待确认设置和每显示器编码提示。
- `apps/desktop/src/gui/runtime/device_trust_runtime.cpp`：对明确支持的未信任对端发送配对提示，并保留有界拒绝流程。
- `apps/desktop/src/gui/runtime/gui_runtime.h`：记录对端的拒绝通知能力及关闭期限。
- `apps/desktop/src/gui/runtime/net_traffic_stats_cache.h`：缓存远端编码器与持续超时流。
- `apps/desktop/src/gui/runtime/peer_data_callbacks.cpp`：读入远端超时状态供窗口匹配。
- `apps/desktop/src/gui/runtime/peer_event_handler.cpp`：随现有码率报告发送持续 H.265 超时流。
- `apps/desktop/src/gui/runtime/remote_session.h`：记录配对拒绝状态。
- `apps/desktop/src/gui/ui/main_window.slint`：渲染后端设置和配对提示绑定至主窗。
- `apps/desktop/src/gui/ui/settings_controls.slint`：复用设置行的提示区域。
- `apps/desktop/src/gui/ui/stream_window.slint`：将持续编码提示放在 UU 工具条下面。
- `apps/desktop/src/gui/ui/trusted_devices.slint`：为配对指引暴露翻译属性。
- `apps/desktop/src/gui/ui/ui_localization.h`：从生成资源填充渲染器与配对文案。
- `libs/wire/include/remote_action.h`：扩展视频编码状态可选字段。
- `libs/wire/src/remote_action.cpp`：验证、读取和发送有界的超时流 ID。
- `libs/wire/tests/wire_test.cpp`：验证新旧消息往返及无效流 ID。
- 回滚点为 `b20d62d8346a6ba0a6712f952905eb98758b31cd`；先执行 `git apply --reverse --check "D:\cd1204\rollback-1204.patch"`，退出 0 后去掉 --check 撤回本轮源码和文档。保留进度日志历史。

## 2026-12-04 - Task: 官方修复阶段 2，批次 6：文件任务分组、单卡通知与整体验收

### What was done

- 归并同次文件操作和分片进度，取消首块前的预留，归档断线任务。保留 10 万条传输上限、六路发送、CF_HDROP、目录分页和仅文件直连；每次刷新最多展示 256 个顶层及共 256 个展开子项。使用单一进度卡显示汇总并进入任务列表。

### Testing

- `clipboard_file_sync_test`：标准构建/运行、CUDA 构建/运行 = 0 / 0 / 0 / 0。
- `slint_ui_smoke_test`：标准构建/运行、CUDA 构建/运行 = 0 / 0 / 0 / 0。
- `repository_structure_test`：标准构建/运行、CUDA 构建/运行 = 0 / 0 / 0 / 0。
- `path_manager_portable_test`：标准构建/运行、CUDA 构建/运行 = 0 / 0 / 0 / 0。
- 四种 Windows x64 Release 配置、制包与 30 项测试的逐项退出码见阶段 2 仓外报告；git diff --check 退出 0。

### Notes

- `apps/desktop/src/gui/application/gui_application.cpp`：以 150 ms 节流汇总本地传输并复用同一通知窗。
- `apps/desktop/src/gui/application/gui_application.h`：为文件管理器增加直接展开任务区的参数。
- `apps/desktop/src/gui/features/file_transfer/file_browser_window.cpp`：生成优先展示进行中和失败项的有界分组任务模型。
- `apps/desktop/src/gui/features/file_transfer/file_browser_window.h`：声明分组行、展开状态与刷新接口。
- `apps/desktop/src/gui/features/file_transfer/file_transfer_manager.cpp`：按同一父任务累计分片，跟踪预留、完成、取消及断线结果。
- `apps/desktop/src/gui/features/file_transfer/file_transfer_manager.h`：声明批次与接收预留行的管理接口。
- `apps/desktop/src/gui/runtime/connection_runtime.cpp`：关闭远程会话时保留可汇总的传输记录。
- `apps/desktop/src/gui/runtime/remote_session.h`：记录任务父组、分片统计和请求标识。
- `apps/desktop/src/gui/ui/file_browser.slint`：为任务增加展开按钮、子行和缩进。
- `apps/desktop/src/gui/ui/file_transfer_notification.slint`：让有文件管理能力的通知卡可以打开详情。
- `apps/desktop/src/tools/file_transfer.h`：向文件管理器提供接收取消入口。
- `apps/desktop/tests/clipboard_file_sync_test.cpp`：验证单批、257 条分片、旧对端、4097 个实际文件和首块前取消。
- `apps/desktop/tests/slint_ui_smoke_test.cpp`：验证分组属性和进度卡详情回调。
- `apps/desktop/xmake/targets.lua`：让文件传输测试链接实际 FileBrowser 实现。
- `libs/controller/include/file_browser.h`：新增进度回调，保留旧版四参构造。
- `libs/controller/include/file_transfer_core.h`：被取消的未开传预留也报告结束状态。
- `libs/controller/src/file_browser.cpp`：保持分片预算，为单批和子批带上进度信息并支持旧端。
- `docs/自用纯净版使用与验收.md`：补充安装目录、显示和输入、分组传输及实机验证步骤。
- `progress.md`：在末尾追加本轮六条记录与回滚点。
- 回滚点为 `b20d62d8346a6ba0a6712f952905eb98758b31cd`；先执行 `git apply --reverse --check "D:\cd1204\rollback-1204.patch"`，退出 0 后去掉 --check 撤回本轮源码和文档。保留进度日志历史。

## 2026-12-04 - Task: 自用版客户端内 OTA 推送更新系统（阶段 2A：Windows 端 + 本地原子发布脚本）

### What was done

- 新增独立 `personal_updater` 模块（`apps/desktop/src/gui/features/updater/` + `apps/desktop/src/platform/windows/gui/personal_update_platform.cpp`），固定接入自建 HTTPS 更新源 `https://8.138.201.116/crossdesk-releases/version.json`，使用 Windows 原生 WinHTTP（Schannel 严校 TLS 1.2/1.3、禁重定向、禁证书忽略标志）与 OpenSSL `EVP_sha256` + 精确字节数双校验（不匹配立即删除临时 `.part` 文件）。
- 区分 Windows 安装版（`windows_installer`）与便携版（`windows_portable`）通道：启动静默检查一次（失败不弹窗不亮红点），有新版时在主窗口菜单按钮和「关于」项展示轻量小红点，并在「关于」页提供手动检查、进度/取消与一键操作；安装版通过 `/S /CROSSDESK_OTA /D=<当前目录>` 原位静默覆盖并由桌面 Shell 重拉起（保留 `crossdesk.manifest` 管理员清单兼容无人值守共享身份），便携版仅校验 `.zip` 后高亮打开文件位置并提示退出覆盖。
- 扩展 `CROSSDESK_BUILD_ID` 注入二进制宏、PE `SpecialBuild` 资源、`pkg_x64.ps1` 与 `.github/workflows/build-windows.yml`，落地 `scripts/publish_ota_release.py` + `scripts/publish_ota_release.ps1` 本地一键原子发布与回滚脚本（无硬编码私钥，支持 Windows PE/ZIP 与 Android AXML+APK 签名块预演和远端 `flock`+`mv -Tf` 原子切换）。

### Testing

- `git rev-parse HEAD` = `6d6a6f6cad66662b00348dfbaea5f87396d19b1e`；`git diff --check` 退出 0；受保护路径（`deps/submodules/minirtc`、`apps/android`、`apps/ios`、`apps/harmony`、`.github/workflows/build-android.yml`、`PRIVACY.md`）零差异（退出 0）；`python -B localization/generate.py --check` 退出 0（1060 条文案，12 语种）。
- Windows x64 Release 四套变体（标准安装、标准便携、CUDA 安装、CUDA 便携）整机编译与制包均退出 0；标准安装与 CUDA 安装各 22 项测试目标（含新增 `personal_updater_test`、更新后的 `repository_structure_test`、`windows_manifest_resource_test`、`slint_ui_smoke_test`、`slint_popup_render_test`、`slint_stream_render_test`、`path_manager_portable_test` 等）均构建并运行退出 0；两版便携变体 `path_manager_portable_test` 与 `personal_updater_test` 均退出 0。
- `personal_updater_test --live`（标准安装通道与标准便携通道）针对真实线上 `https://8.138.201.116/crossdesk-releases/version.json` 均返回 WinHTTP HTTP 200 / `code=0` 并判定 `UpToDate`（退出 0）；`scripts/publish_ota_release.ps1 --auto-latest --dry-run` 及对本次新构建安装/便携包的预演均退出 0；四版 `wgc_plugin.dll` 5 个导出（序号 1~5）与 `ScreenCapturer` 17 槽虚表保持一致。
- 实机 UAC 覆盖升级、无人值守服务停启及 `8.138.201.116` 真实发布推包按流程留待终审与主人指令。

### Notes

- `apps/desktop/src/gui/features/updater/personal_update_core.{h,cpp}`：清单 v1 严格解析、Origin/URL/文件名白名单、Windows 六元版本比较与 `EVP_sha256` 校验。
- `apps/desktop/src/gui/features/updater/personal_update_platform.h` & `apps/desktop/src/platform/windows/gui/personal_update_platform.cpp`：WinHTTP 严校 TLS 异步传输、安装器提权拉起、Explorer 桌面壳重拉起与过期更新文件清理。
- `apps/desktop/src/gui/features/updater/personal_update_controller.{h,cpp}`：异步状态机控制器与安全取消/线程回收。
- `apps/desktop/src/app/main.cpp`、`apps/desktop/src/gui/application/gui_application.{h,cpp}`、`apps/desktop/src/gui/ui/main_window.slint`、`apps/desktop/src/gui/ui/ui_localization.h`：接入 `--ota-relaunch`、主窗红点与关于页极简更新卡片。
- `localization/catalog.json`、`apps/desktop/src/gui/assets/localization/localization_data.h`：仅桌面端新增 17 条 12 语种 OTA 文案，不动 `GalleryStrings` 与移动端。
- `apps/desktop/resources/windows/version_info.rcinc`、`apps/desktop/scripts/windows/nsis_script.nsi`、`apps/desktop/scripts/windows/pkg_x64.ps1`、`apps/desktop/xmake/options.lua`、`apps/desktop/xmake/targets.lua`、`.github/workflows/build-windows.yml`：接入 `CROSSDESK_BUILD_ID` / `SpecialBuild`、`/CROSSDESK_OTA` 原位静默升级与 `personal_updater_test` CI 门禁。
- `apps/desktop/tests/personal_updater_test.cpp`、`apps/desktop/tests/repository_structure_test.cpp`、`apps/desktop/tests/windows_manifest_resource_test.cpp`：补齐 OTA 单元/线上联调测试与自用源安全守卫。
- `scripts/publish_ota_release.py`、`scripts/publish_ota_release.ps1`、`docs/自用纯净版使用与验收.md`、`progress.md`：落地原子发布/回滚脚本并更新使用与验收文档。
- 回滚点：`6d6a6f6cad66662b00348dfbaea5f87396d19b1e`（当前改动均保留在工作区未提交，供阶段 3 独立只读终审）。

## 2026-12-05 - Task: 修补并复验自用 OTA 阶段 3A 第 1 轮 B1、M1 至 M4

### What was done

- 安装版静默升级成功并恢复服务后，由已提权的安装器从安装目录直接启动新版；安装版沿用管理员清单，便携版按独立 ZIP 流程使用普通权限。
- 同一发布日的 Windows 安装包和便携包均按构建号生成独立文件名，历史包名仍可离线解析。
- 安卓发布前验证 v2/v3 签名、APK 内容摘要及证书指纹；限制单份 Manifest 解压大小，无验签环境即停止。Windows 的 SDK 备用路径仅启动原生 Java。
- 新上传包先在远端暂存目录完成大小和哈希校验，再上传临时清单；保留持锁复验与正式清单原子切换。

### Testing

- HEAD 为 `6d6a6f6cad66662b00348dfbaea5f87396d19b1e`；Git 空白和保护路径检查通过；本地化检查通过（1060 条、12 语种）。
- 仓外 Windows x64 Release 四套变体复建、制包和归档校验均为 0；两套安装版各 11 项核心测试、两套便携版各 2 项测试的构建与运行均为 0。源清单、WGC 5 导出及基类和 WGC 派生类的 17 槽虚表无变化。
- 发布脚本 10 项单测通过。真实 b10 的 v2/v3 密码学验签证书 SHA-256 为 `4b9a248a171d39fa4683d19b11c7efc612104cde87e45d10328eb5b054ec9cfa`；篡改内容及签名、伪造 ZIP、重复或超限 Manifest 均拒绝。缺件、大小或哈希不符时，暂存校验清理且不上传临时清单。
- 实际 Windows `20261204.1`、`20261204.2`、同目录自动选择及历史 Windows 包和 Android b10 的离线预演均为 0。证据在 `D:\cd-ota3a`；实机安装、服务恢复及真实推包留待后续验收。

### Notes

- `.github/workflows/build-windows.yml`：安装和便携统一使用带序号的包标签和上传路径。
- `apps/desktop/scripts/windows/pkg_x64.ps1`：根据构建号生成默认包标签并核对显式传入值。
- `apps/desktop/scripts/windows/nsis_script.nsi`：按包标签输出安装器，由安装器在升级成功时直接启动新版。
- `apps/desktop/src/app/main.cpp`：移除阶段 2A 的桌面壳重启维护入口，此文件恢复到 HEAD 内容。
- `apps/desktop/src/gui/features/updater/personal_update_platform.h`：移除旧重启接口声明。
- `apps/desktop/src/platform/windows/gui/personal_update_platform.cpp`：移除旧重启实现，保留提权安装入口与便携包文件定位。
- `scripts/publish_ota_release.py`：新增 APK 密码学验签、证书指纹校验、原生 Java 备用路径和远端暂存前置校验。
- `scripts/test_publish_ota_release.py`：新增包名、APK、原生命令及远端暂存顺序的离线回归。
- `docs/自用纯净版使用与验收.md`：同步安装版重启权限、包名、安卓验签和发布验收口径。
- `progress.md`：追加本轮修补与复验证据。
- 回滚：先运行 `pwsh -NoProfile -File D:\cd-ota3a\rollback.ps1` 检查范围和文件哈希；需要撤回本轮时加 `-Apply`。保留阶段 2A 改动和进度历史。

## 2026-12-05 - Task: 修补静默 OTA 无人值守服务就绪检查（M5）

### What was done

- 已启用无人值守的静默 OTA 分别检查服务注册和启动命令的执行错误及退出码，再通过 Windows 服务管理器每 250 ms 查询一次状态，以单调时钟限制 30 秒等待。仅确认 SERVICE_RUNNING 才继续；失败或超时以 1 中止，不触发成功回调。普通安装与按需服务沿用原流程。

### Testing

- NSIS 3.11 以 /WX 预处理并重打标准安装包（20261204.1）和 CUDA 安装包（20261204.2），均退出 0、零警告和错误；两包的 7-Zip 归档检查与各自的 repository_structure_test 均为 0。
- 仓外 NSIS 夹具复用实际分支：START_PENDING → RUNNING 退出 0 并触发成功回调；START_PENDING → STOPPED、超时、查询失败、意外状态，以及两个服务命令无法执行或返回非零，均退出 1 且只触发失败回调。按需和常规路径均退出 0、不轮询。证据：D:\cd-ota3a-m5-54af3442\fixture-results.tsv；未运行实际安装包或改动本机服务。
- git diff --check 与受保护路径对 HEAD 的差异检查退出 0；对照施工前哈希，C++ 和发布脚本无本轮变化。

### Notes

- `apps/desktop/scripts/windows/nsis_script.nsi`：仅在静默 OTA 且无人值守已启用时严格校验服务恢复，退出前释放状态缓冲和 SCM 句柄。
- `progress.md`：追加 M5 修补和验证记录。
- 回滚：在工作区根目录运行 `git apply --reverse --check D:\cd-ota3a-m5-54af3442\M5-only.patch`，退出 0 后去掉 `--check` 撤回本轮 NSIS 修改，保留进度日志。
