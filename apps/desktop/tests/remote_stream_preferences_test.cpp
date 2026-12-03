#include "config_center.h"
#include "common/private_file.h"
#include "gui/features/settings/remote_resolution_store.h"
#include "gui/runtime/display_resolution_state.h"
#include "gui/runtime/preview_subscriptions.h"
#include "gui/runtime/stream_video_preferences.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>

namespace {
bool Check(bool value, const char* message) {
  if (!value) std::cerr << message << '\n';
  return value;
}

bool CheckPreviewEncoder() {
  using namespace crossdesk;
  PreviewSubscriptions subscriptions;
  auto request = PreviewSubscription::Interactive(0, 120, 2, true);
  VideoSettings encoder{0, 120, 2, 1, true, true};
  const auto accept = [](const VideoSettings&) { return true; };
  subscriptions.ApplyVideoSettings("interactive", encoder, accept);
  int encoder_updates = 0;
  const auto send_preview = [&] {
    ++request.request_id;
    const auto received = PreviewSubscription::Parse(request.ToJson());
    return received && subscriptions.ApplyPreviewEncoder("interactive", *received,
        [&](const VideoSettings& settings) {
          ++encoder_updates;
          encoder = settings;
          return true;
        }) && subscriptions.Set("interactive", *received);
  };
  bool ok = Check(send_preview(), "接收初始 4:4:4 订阅");
  request.max_bitrate_bps = 28'000'000;
  ok &= Check(send_preview() && encoder_updates == 0 && encoder.chroma_444,
              "改码率不能重新配置 4:4:4 编码器");
  request.audio = false;
  ok &= Check(send_preview() && encoder_updates == 0 && encoder.chroma_444,
              "静音不能重新配置 4:4:4 编码器");
  request.fps = 0;
  ok &= Check(send_preview(), "隐藏窗口须暂停画面");
  encoder.quality = 1;
  subscriptions.ApplyVideoSettings("interactive", encoder, accept);
  request.fps = 60;
  ok &= Check(send_preview() && encoder_updates == 0 && encoder.chroma_444 && encoder.quality == 1,
              "恢复旧订阅时，不能覆盖暂停期间独立协商的画质和 4:4:4");
  request.quality = 1;
  ok &= Check(send_preview() && encoder_updates == 0,
              "新订阅赶上已生效的画质时不应重复重设编码器");
  request.frame_rate = 60;
  ok &= Check(send_preview() && encoder_updates == 1 && encoder.frame_rate == 60 && encoder.chroma_444,
              "确需调整帧率时必须向编码器传入该控制端的 4:4:4");
  return ok;
}

bool CheckWallEncoderRestore() {
  using namespace crossdesk;
  bool ok = true;
  for (const bool paused : {false, true}) {
    for (const bool chroma_444 : {false, true}) {
      PreviewSubscriptions host;
      gui_detail::RemoteSession viewer;
      viewer.wall_managed_ = true;
      viewer.stream_window_open_ = true;
      viewer.video_settings_supported_ = true;
      const VideoSettings desktop{0, 120, 2, 1, false, chroma_444};
      const VideoSettings sibling{1, 90, 2, 1, false, true};
      VideoSettings actual = kWallPreviewVideoSettings;
      int applies = 0;
      const auto apply = [&](const VideoSettings& settings) {
        actual = settings;
        ++applies;
        return true;
      };
      auto demand = PreviewSubscription::Interactive(2, 60, 1, true);
      demand.request_id = 1;
      ok &= Check(host.ApplyPreviewEncoder("wall", demand, apply) && host.Set("wall", demand),
                  "建立与墙面同档的上一条活跃请求");
      if (paused) {
        demand.fps = 0;
        ++demand.request_id;
        ok &= Check(host.ApplyPreviewEncoder("wall", demand, apply) && host.Set("wall", demand),
                    "订阅可以暂停，独立编码请求仍可生效");
      }
      ok &= Check(host.ApplyVideoSettings("wall", desktop, apply) &&
                  host.ApplyVideoSettings("sibling", sibling, [](const auto&) { return true; }),
                  "独立改档后立即关窗，无需等待交互订阅刷新");
      const auto restore = [&](const auto& apply_wall) {
        RemoteAction request{};
        request.type = ControlType::video_settings;
        request.vs = kWallPreviewVideoSettings;
        request.vs.request_id = 2;
        RemoteAction decoded{};
        return decoded.from_json(request.to_json()) &&
               host.ApplyVideoSettings("wall", decoded.vs, apply_wall);
      };
      ReturnToWallPreview(viewer);
      ok &= Check(WallPreviewEncoderRestoreDue(viewer, 300) && SameEncoderSettings(actual, desktop),
                  "无论于暂停中改档或尚未刷新即关窗，均须明确请求墙面档");
      viewer.video_settings_request_tick_ = 300;
      viewer.video_settings_pending_ = true;
      ok &= Check(!WallPreviewEncoderRestoreDue(viewer, 600) && WallPreviewEncoderRestoreDue(viewer, 5300),
                  "传输成功后等待宿主确认，超时才重试");
      ok &= Check(!restore([](const auto&) { return false; }) && SameEncoderSettings(actual, desktop) &&
                  host.WantsChroma444({"wall"}) == chroma_444,
                  "宿主拒绝时不得把 4:2:0 记为已应用");
      const int before_restore = applies;
      ok &= Check(restore(apply) && applies == before_restore + 1 &&
                  SameEncoderSettings(actual, kWallPreviewVideoSettings) &&
                  !host.WantsChroma444({"wall"}) && host.WantsChroma444({"wall", "sibling"}),
                  "墙面实际回到 4:2:0，同时另一个有效 4:4:4 控制端仍要求 I444 采集");
      demand.fps = paused ? 0 : 15;
      ++demand.request_id;
      demand.max_bitrate_bps = 2'000'000;
      ok &= Check(host.ApplyPreviewEncoder("wall", demand, apply) && host.Set("wall", demand) &&
                  host.WantsChroma444({"wall", "sibling"}) && applies == before_restore + 1,
                  "墙面带宽或可见性刷新不能改回交互档或覆盖另一端的颜色格式");
      ok &= Check(!host.WantsChroma444({"wall"}), "已不在线的 4:4:4 控制端不再占用 I444");
      host.Remove("sibling");
      ok &= Check(!host.WantsChroma444({"wall", "sibling"}), "移除最后一个 4:4:4 档后恢复 NV12");
    }
  }
  return ok;
}

bool CheckDisplayRestore(crossdesk::RemoteResolutionStore& store) {
  using namespace crossdesk;
  DisplayResolutionState state;
  DisplayResolutionInfo screen;
  screen.display_id = 12;
  screen.display_key = "screen-one";
  screen.current = {1280, 720};
  screen.modes = {{1920, 1080}, {1280, 720}};
  screen.pixel_size = DisplayResolution{1280, 720};
  state.remembered_to_restore = store.Get("first");
  bool ok = Check(!state.BeginRemembered(10), "仅文件升级须等待本次 HostInfo");
  state.ReceiveHostInfo({screen});
  auto manual = state.BeginRemembered(20);
  if (!Check(manual.has_value(), "关闭 Auto Fit 的桌面升级应补发手选分辨率")) return false;
  RemoteAction action{};
  action.type = ControlType::display_resolution;
  action.resolution_change = *manual;
  RemoteAction received{};
  ok &= Check(received.from_json(action.to_json()) &&
              received.resolution_change.display_id == 12 &&
              received.resolution_change.display_key == "screen-one" &&
              received.resolution_change.resolution == DisplayResolution{1920, 1080},
              "通过新 HostInfo 的显示器键和有效档位发出请求");
  ok &= Check(!state.BeginRemembered(25), "前一个显示请求未确认时不能并行发下一条");
  manual->accepted = true;
  screen.current = manual->resolution;
  screen.pixel_size = DisplayResolution{3840, 2160};
  ok &= Check(!state.Complete(*manual, {screen}) && !state.BeginRemembered(30),
              "升级确认不能写档，也不能发送不可用的旧显示器模式");

  AutoFitLayout same_window;
  const auto match = [&](uint64_t now) {
    if (!same_window.Update(screen.display_id, 1280, 720, false, state.host_info_generation))
      return false;
    return state.Begin({screen.display_id, screen.display_key, {1280, 720}}, now, false);
  };
  ok &= Check(match(100), "原连接应根据窗口匹配一次");
  auto reply = state.requested;
  reply.accepted = true;
  auto resized = screen;
  resized.current = reply.resolution;
  ok &= Check(!state.Complete(reply, {resized}), "原连接自动匹配不能写档");
  state.ReceiveHostInfo({resized});
  ok &= Check(!match(101), "同一连接刷新 HostInfo 不应反复匹配");
  state.ResetConnection();
  state.ReceiveHostInfo({screen});
  ok &= Check(match(200), "自动重连保留同一窗口布局时应重新跟随宿主档位");
  reply = state.requested;
  reply.accepted = true;
  ok &= Check(!state.Complete(reply, {resized}) && !match(201), "重连匹配只应用一次且不写档");
  const auto remembered = store.Get("first");
  ok &= Check(remembered.size() == 2 && remembered.front().resolution == DisplayResolution{1920, 1080} &&
              remembered.front().pixel_size == DisplayResolution{3840, 2160},
              "文件升级和两次自动匹配均须保留原始手选档案");
  return ok;
}

bool CheckPhysicalDisplayRestore(crossdesk::RemoteResolutionStore& store) {
  using namespace crossdesk;
  using Json = nlohmann::json;
  const auto id = Json::array({"signal", "test.example", 443, "test-device"}).dump();
  const auto lan = Json::array({"lan", "test-device"}).dump();
  const DisplayResolution logical{1920, 1080}, pixels{3840, 2160};
  const DisplayResolutionInfo current{4, "retina-display", logical, {logical}, logical};
  bool ok = true;
  for (const auto& device : {id, lan}) {
    ok &= Check(store.Remember(device, {current.display_key, logical, pixels}), "保存 ID/LAN 的物理档");
    DisplayResolutionState state;
    state.remembered_to_restore = store.Get(device);
    ok &= Check(!state.BeginRemembered(10), "ID/LAN 文件转桌面均等待 HostInfo");
    state.ReceiveHostInfo({current});
    const auto request = state.BeginRemembered(20);
    if (!Check(request.has_value(), "逻辑尺寸相同而物理尺寸不同时不得跳过升级恢复")) return false;

    RemoteAction action{};
    action.type = ControlType::display_resolution;
    action.resolution_change = *request;
    RemoteAction host{};
    ok &= Check(host.from_json(action.to_json()) && host.resolution_change.pixel_size == pixels &&
                host.resolution_change.display_id == current.display_id &&
                host.resolution_change.display_key == current.display_key,
                "宿主应收到当前显示器身份和完整物理档");
    host.type = ControlType::display_resolution_status;
    host.resolution_change.accepted = device == id;
    auto actual = current;
    if (host.resolution_change.accepted) actual.pixel_size = pixels;
    host.display_resolutions = {actual};
    RemoteAction reply{};
    if (!Check(reply.from_json(host.to_json()), "接受宿主实际档位响应")) return false;
    ok &= Check(!state.Complete(reply.resolution_change, std::move(reply.display_resolutions)) &&
                !state.pending && state.failed == (device == lan) &&
                state.displays.front().pixel_size == actual.pixel_size && !state.BeginRemembered(30) &&
                store.Get(device).front().pixel_size == pixels,
                "应用成功或物理档不可用均清理请求，保留宿主实际模式且不写档");

    state.remembered_to_restore = store.Get(device);
    actual.pixel_size = pixels;
    state.ReceiveHostInfo({actual});
    ok &= Check(!state.BeginRemembered(40), "只有逻辑与物理两者都相同时才跳过");

    state.remembered_to_restore = store.Get(device);
    state.ReceiveHostInfo({current});
    const auto legacy_request = state.BeginRemembered(50);
    if (!Check(legacy_request.has_value(), "准备旧宿主回退用例")) return false;
    auto legacy_reply = *legacy_request;
    legacy_reply.pixel_size.reset();
    legacy_reply.accepted = true;
    ok &= Check(!state.Complete(legacy_reply, {current}) && !state.pending && state.failed,
                "旧宿主可确认逻辑请求，但实际像素不符时不能当成恢复成功");
  }
  return ok;
}

bool CheckWallReuse(crossdesk::ConfigCenter& config) {
  using namespace crossdesk;
  const auto saved = config.GetStreamPreferences("first");
  gui_detail::RemoteSession session;
  session.wall_managed_ = true;
  session.stream_window_open_ = false;
  session.control_mouse_ = false;
  session.enable_mouse_control_ = false;
  session.audio_capture_button_pressed_ = true;
  session.wall_preview_audio_ = true;
  session.wall_preview_display_ = 4;
  session.selected_display_ = 4;
  session.preview_bandwidth_supported_ = true;
  session.preview_fps15_supported_ = true;
  session.high_frame_rate_supported_ = true;
  gallery::StreamSettings wall;
  wall.frame_rate = 15;
  wall.resolution = 2;
  ApplyStreamPreferences(session, saved);
  const auto preview = StreamPreviewDemand(session, wall);
  bool ok = Check(session.UsesWallPreview() && !session.stream_preferences_loaded_ &&
                  session.selected_display_ == 4 && preview.fps == 15 && preview.quality == 2 &&
                  preview.max_bitrate_bps == 0 &&
                  wall.Resolution(session.UsesWallPreview(), {}, {}) == gallery::PreviewResolution{640, 360},
                  "纯墙面按自己的画质、带宽、分辨率和选屏策略工作");
  for (int cycle = 0; cycle < 2; ++cycle) {
    session.stream_window_open_ = true;
    ApplyStreamPreferences(session, config.GetStreamPreferences("first"));
    session.applied_video_settings_ = session.preferred_video_settings_;
    const auto desktop = StreamPreviewDemand(session, wall);
    ok &= Check(!session.UsesWallPreview() && session.stream_preferences_loaded_ &&
                session.stream_video_settings_need_sync_ && session.preferred_stream_display_ == 2 &&
                !session.audio_capture_button_pressed_ && !session.control_mouse_ &&
                desktop.quality == 0 && desktop.frame_rate == 120 &&
                desktop.max_bitrate_bps == 28'000'000 && session.applied_video_settings_.chroma_444 &&
                wall.Resolution(session.UsesWallPreview(), {}, {}) == gallery::PreviewResolution{},
                "同一墙面会话开窗须恢复设备保存的音频、键鼠、选屏和视频配置");
    session.selected_display_ = session.preferred_stream_display_;
    ReturnToWallPreview(session);
    const auto restored = StreamPreviewDemand(session, wall);
    ok &= Check(session.UsesWallPreview() && session.selected_display_ == 4 &&
                session.audio_capture_button_pressed_ && !session.stream_preferences_loaded_ &&
                restored.SameSettings(preview), "关窗时应恢复纯墙面策略");
  }
  const auto reloaded = config.GetStreamPreferences("first");
  ok &= Check(reloaded.frame_rate == 120 && reloaded.bitrate_mbps == 28 &&
              reloaded.display == 2 && !reloaded.audio && !reloaded.control_mouse,
              "墙面切换不能把墙面值存到设备偏好");
  return ok;
}

bool CheckDisplayHistory(const std::filesystem::path& path) {
  using namespace crossdesk;
  using Json = nlohmann::json;
  RemoteResolutionStore store;
  if (!Check(store.Load(path), "创建空的显示器历史库")) return false;
  for (int i = 0; i <= kMaxResolutionDisplays; ++i) {
    if (!Check(store.Remember("history", {"display-" + std::to_string(i), {1280, 720},
                                           DisplayResolution{2560, 1440}}),
               "累计保存 33 个历史显示器")) return false;
  }
  std::ifstream original(path);
  auto saved = Json::parse(original);
  original.close();
  auto& entries = saved["devices"]["history"];
  entries.back()["extension"] = {{"origin", "keep"}};
  entries.back()["pixel_size"]["density_name"] = "keep";
  entries.front()["other_extension"] = {1, 2, 3};
  const Json bad{{"display_key", "bad"}, {"width", 40000}, {"height", 720}, {"diagnostic", true}};
  entries.insert(entries.begin(), bad);
  { std::ofstream output(path); output << saved.dump(); }
  if (!Check(store.Load(path), "重载带扩展字段及坏项的历史库")) return false;
  const auto before = store.Get("history");
  bool ok = Check(before.size() == kMaxResolutionDisplays && before.back().display_key == "display-1",
                  "显式重存前只有最近 32 个有效键可恢复");
  ok &= Check(store.Remember("history", {"display-0", {1920, 1080}, DisplayResolution{3840, 2160}}),
              "重新保存最早的显示器档位");
  RemoteResolutionStore reload;
  ok &= Check(reload.Load(path), "从磁盘重载重存后的历史记录");
  const auto after = reload.Get("history");
  ok &= Check(after.size() == kMaxResolutionDisplays && after.front().display_key == "display-0" &&
              after.front().resolution == DisplayResolution{1920, 1080} &&
              after.front().pixel_size == DisplayResolution{3840, 2160},
              "最早一项重存后应位于重载可恢复的 32 项内且使用新档");
  auto updated_entry = entries.back();
  updated_entry["width"] = 1920;
  updated_entry["height"] = 1080;
  updated_entry["pixel_size"]["width"] = 3840;
  updated_entry["pixel_size"]["height"] = 2160;
  entries.erase(entries.size() - 1);
  entries.insert(entries.begin(), updated_entry);
  std::ifstream rewritten(path);
  ok &= Check(Json::parse(rewritten) == saved, "前移完整记录，保留其扩展键和其他条目的原有内容及顺序");
  return ok;
}
}

int main() {
  using namespace crossdesk;
  namespace fs = std::filesystem;
  const auto directory = fs::temp_directory_path() /
      ("crossdesk-stream-preferences-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  private_file::EnsureDirectory(directory);
  const auto ini = directory / "config.ini";
  const auto resolutions = directory / "resolutions.json";
  {
    std::ofstream old(ini);
    old << "[Settings]\n"
           "video_encode_format=2\n"
           "auto_match_resolution=true\n"
           "mouse_sensitivity_percent=143\n"
           "wheel_sensitivity_percent=86\n"
           "device_wheel_sensitivity={\"first\":120}\n"
           "device_stream_window_sizes={\"first\":[1040,620]}\n"
           "device_stream_preferences={\"legacy\":{\"audio\":\"invalid\",\"toolbar_position\":18446744073709551615,"
           "\"frame_rate\":45,\"stats\":true,\"extension\":true}}\n"
           "unrelated_key=keep-this\n";
  }
  bool ok = CheckPreviewEncoder();
  ok &= CheckWallEncoderRestore();
  {
    ConfigCenter config(ini.string(), ConfigCenter::LoadMode::ReadOnly);
    const auto fallback = config.GetStreamPreferences("legacy");
    const auto first = config.GetStreamPreferences("first");
    ok &= Check(fallback.audio && fallback.toolbar_position == 500 &&
                fallback.frame_rate == 60 && fallback.stats && first.control_mouse &&
                first.audio && first.clipboard && !first.fullscreen, "old/malformed preference defaults");
    ok &= Check(config.GetMouseSensitivityPercent() == 143 &&
                config.GetWheelSensitivityPercent("first") == 120 &&
                config.GetWheelSensitivityPercent("second") == 86 &&
                config.GetStreamWindowSize("first") == ConfigCenter::StreamWindowSize{1040, 620} &&
                config.IsAutoMatchResolution() &&
                config.GetVideoEncodeFormat() == ConfigCenter::VIDEO_ENCODE_FORMAT::H264_H265,
                "legacy independent settings were lost");
    ConfigCenter::StreamPreferences chosen;
    chosen.quality = 0;
    chosen.frame_rate = 120;
    chosen.video_preference = 2;
    chosen.chroma_444 = true;
    chosen.bitrate_mbps = 28;
    chosen.game_mouse_mode = 1;
    chosen.control_mouse = chosen.audio = chosen.clipboard = chosen.gamepad = false;
    chosen.stats = chosen.fullscreen = chosen.toolbar_pinned = true;
    chosen.display = 2;
    chosen.toolbar_position = 768;
    ok &= Check(config.SetStreamPreferences("first", chosen) == 0, "save all stream preferences");
    chosen.toolbar_position = 1500;
    ok &= Check(config.SetStreamPreferences("first", chosen) != 0, "reject invalid toolbar position");
    ConfigCenter::StreamPreferences edge;
    edge.display = 0;
    ok &= Check(config.SetStreamPreferences("slot-zero", edge) == 0, "显示器槽位 0 可保存");
    edge.display = kMaxResolutionDisplays - 1;
    ok &= Check(config.SetStreamPreferences("slot-edge", edge) == 0, "显示器槽位 31 可保存");
    edge.display = kMaxResolutionDisplays;
    ok &= Check(config.SetStreamPreferences("slot-edge", edge) != 0, "显示器槽位 32 应拒绝");
  }
  {
    ConfigCenter reload(ini.string(), ConfigCenter::LoadMode::ReadOnly);
    const auto saved = reload.GetStreamPreferences("first");
    ok &= Check(saved.quality == 0 && saved.frame_rate == 120 && saved.video_preference == 2 &&
                saved.chroma_444 && saved.bitrate_mbps == 28 && saved.game_mouse_mode == 1 &&
                !saved.control_mouse && !saved.audio && !saved.clipboard && !saved.gamepad &&
                saved.stats && saved.fullscreen && saved.toolbar_pinned && saved.display == 2 &&
                saved.toolbar_position == 768 && reload.GetStreamPreferences("second").audio,
                "persisted values or device isolation");
    ok &= Check(reload.GetStreamPreferences("slot-zero").display == 0 &&
                reload.GetStreamPreferences("slot-edge").display == kMaxResolutionDisplays - 1,
                "重新加载须保留两个有效边界槽位");
    ok &= CheckWallReuse(reload);
    const VideoSettings requested{saved.quality, saved.frame_rate, saved.video_preference,
                                 1, false, saved.chroma_444};
    const auto legacy = StreamVideoForHost(requested, false, false);
    const auto current = StreamVideoForHost(requested, true, true);
    ok &= Check(legacy.frame_rate == 60 && !legacy.chroma_444 && legacy.quality == 0 &&
                current.frame_rate == 120 && current.chroma_444 && saved.frame_rate == 120,
                "session fallback changed the stored preference");
    std::ifstream file(ini);
    const std::string text((std::istreambuf_iterator<char>(file)), {});
    ok &= Check(text.find("keep-this") != std::string::npos &&
                text.find("\"extension\":true") != std::string::npos,
                "unrelated INI and JSON values must survive");
  }

  using Json = nlohmann::json;
  const auto legacy = Json::parse(R"({
    "version":1,"top_extension":{"source":"old"},
    "devices":{
      "first":[
        {"display_key":"screen-one","width":1920,"height":1080,"extension":"keep",
         "pixel_size":{"width":3840,"height":2160,"scale_note":"keep"}},
        {"display_key":"invalid","width":99999,"height":720,"diagnostic":true},
        {"display_key":"screen-absent","width":1600,"height":900,"origin":"keep"}
      ],
      "second":{"device_extension":{"keep":true},"displays":[
        {"display_key":"screen-two","width":1280,"height":720,"other":"keep"}
      ]}
    }
  })");
  {
    std::ofstream old(resolutions);
    old << legacy.dump();
  }
  RemoteResolutionStore store;
  ok &= Check(store.Load(resolutions) && store.Get("first").size() == 2,
              "同设备无效的一项不能吞掉两条正常记录");
  ok &= CheckDisplayRestore(store);
  std::ifstream current(resolutions);
  ok &= Check(Json::parse(current) == legacy, "自动还原仅改变运行状态，不改原文件");
  current.close();
  ok &= Check(store.Remember("first", {"screen-one", {1600, 900}, DisplayResolution{3200, 1800}}),
              "在原始 JSON 中修改一个有效显示器");
  ok &= Check(store.Remember("second", {"screen-two", {1920, 1080}, std::nullopt}),
              "写回有设备级扩展字段的记录");
  RemoteResolutionStore reload;
  ok &= Check(reload.Load(resolutions), "重载写回的旧格式 JSON");
  const auto saved = reload.Get("first");
  ok &= Check(saved.size() == 2 && saved.front().resolution == DisplayResolution{1600, 900} &&
              saved.front().pixel_size == DisplayResolution{3200, 1800} &&
              saved.back().display_key == "screen-absent", "重新加载有效项和新修改");
  std::ifstream rewritten(resolutions);
  const auto updated = Json::parse(rewritten);
  rewritten.close();
  auto expected = legacy;
  auto& first_display = expected["devices"]["first"][0];
  first_display["width"] = 1600;
  first_display["height"] = 900;
  first_display["pixel_size"]["width"] = 3200;
  first_display["pixel_size"]["height"] = 1800;
  auto& second_display = expected["devices"]["second"]["displays"][0];
  second_display["width"] = 1920;
  second_display["height"] = 1080;
  ok &= Check(updated == expected, "只允许修改已知档位值；其他项和每层未知数据必须原样保留");
  ok &= CheckPhysicalDisplayRestore(reload);
  const auto history = directory / "history.json";
  ok &= CheckDisplayHistory(history);
  fs::remove(history);
  fs::remove(resolutions);
  fs::remove(ini);
  fs::remove(directory);
  return ok ? 0 : 1;
}
