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
