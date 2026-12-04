#include <cstring>
#include <cstdint>
#include <iostream>
#include <limits>
#include <nlohmann/json.hpp>
#include <string>

#include <display_stream_id.h>
#include <file_transfer_format.h>
#include <preview_subscription.h>
#include <remote_action.h>
#include <stream_names.h>

namespace {

bool Expect(bool condition, const char* message) {
  if (condition) return true;
  std::cerr << message << '\n';
  return false;
}

}  // namespace

int main() {
  bool ok = true;

  ok &= Expect(static_cast<int>(crossdesk::ControlType::invalid) == -1 &&
                   static_cast<int>(crossdesk::ControlType::mouse) == 0 &&
                   static_cast<int>(crossdesk::ControlType::keyboard) == 1 &&
                   static_cast<int>(crossdesk::ControlType::audio_capture) == 2 &&
                   static_cast<int>(crossdesk::ControlType::host_infomation) == 3 &&
                   static_cast<int>(crossdesk::ControlType::display_id) == 4 &&
                   static_cast<int>(crossdesk::ControlType::service_status) == 5 &&
                   static_cast<int>(crossdesk::ControlType::service_command) == 6 &&
                   static_cast<int>(crossdesk::ControlType::keyboard_state) == 7 &&
                   static_cast<int>(crossdesk::ControlType::cursor_state) == 8 &&
                   static_cast<int>(crossdesk::ControlType::privacy_command) == 9 &&
                   static_cast<int>(crossdesk::ControlType::privacy_status) == 10 &&
                   static_cast<int>(crossdesk::ControlType::video_settings) == 11 &&
                   static_cast<int>(crossdesk::ControlType::video_settings_status) == 12 &&
                   static_cast<int>(crossdesk::ControlType::text_input) == 13 &&
                   static_cast<int>(crossdesk::ControlType::video_codec_status) == 14 &&
                   static_cast<int>(crossdesk::ControlType::display_resolution) == 15 &&
                   static_cast<int>(crossdesk::ControlType::display_resolution_status) == 16 &&
                   static_cast<int>(crossdesk::ControlType::touch_frame) == 17 &&
                   static_cast<int>(crossdesk::ControlType::gamepad_state) == 18 &&
                   static_cast<int>(crossdesk::ControlType::display_streams) == 19,
               "ControlType wire values changed");
  ok &= Expect(static_cast<int>(crossdesk::RemoteCursorShape::default_cursor) ==
                       0 &&
                   static_cast<int>(crossdesk::RemoteCursorShape::pointer) == 3 &&
                   static_cast<int>(crossdesk::RemoteCursorShape::nwse_resize) ==
                       28,
               "remote cursor wire values changed");
  ok &= Expect(sizeof(crossdesk::FileChunkHeader) == 31 &&
                   sizeof(crossdesk::FileTransferAck) == 28,
               "file transfer wire structure size changed");

  crossdesk::RemoteAction unset_action{};
  ok &= Expect(unset_action.type == crossdesk::ControlType::invalid,
               "default RemoteAction should be invalid");
  ok &= Expect(unset_action.to_json().empty(),
               "invalid RemoteAction should not be serialized");

  crossdesk::RemoteAction parsed_invalid{};
  ok &= Expect(!parsed_invalid.from_json("{\"type\":-1}"),
               "invalid RemoteAction JSON should be rejected");

  crossdesk::RemoteAction unknown_action{};
  unknown_action.type = static_cast<crossdesk::ControlType>(999);
  ok &= Expect(unknown_action.to_json().empty(),
               "unknown RemoteAction type should not be serialized");

  crossdesk::RemoteAction mouse{};
  mouse.type = crossdesk::ControlType::mouse;
  mouse.m = {0.25f, 0.75f, -1, crossdesk::MouseFlag::wheel_vertical};
  crossdesk::RemoteAction parsed_mouse{};
  ok &= Expect(parsed_mouse.from_json(mouse.to_json()),
               "mouse JSON should decode");
  ok &= Expect(parsed_mouse.type == crossdesk::ControlType::mouse &&
                   parsed_mouse.m.x == mouse.m.x &&
                   parsed_mouse.m.y == mouse.m.y &&
                   parsed_mouse.m.s == mouse.m.s &&
                   parsed_mouse.m.flag == mouse.m.flag &&
                   !parsed_mouse.m.relative &&
                   mouse.to_json().find("relative") == std::string::npos,
               "legacy mouse JSON should keep the original fields");

  ok &= Expect(parsed_mouse.m.display_id == -1 &&
                   mouse.to_json().find("display_id") == std::string::npos,
               "legacy mouse has no display id");
  mouse.m.display_id = 1;
  ok &= Expect(parsed_mouse.from_json(mouse.to_json()) && parsed_mouse.m.display_id == 1,
               "explicit mouse display id must round trip");
  for (const auto invalid : {"-2", "32", "1.5", "true", "18446744073709551615"}) {
    ok &= Expect(!parsed_mouse.from_json(
        std::string(R"({"type":0,"mouse":{"x":0,"y":0,"s":0,"flag":0,"display_id":)") +
        invalid + "}}"), "invalid mouse display id accepted");
  }
  mouse.m.display_id = -1;

  crossdesk::RemoteAction subscriptions{};
  subscriptions.type = crossdesk::ControlType::display_streams;
  subscriptions.display_streams = {2, 0, 3, 1};
  crossdesk::RemoteAction parsed_subscriptions{};
  ok &= Expect(parsed_subscriptions.from_json(subscriptions.to_json()) &&
                   parsed_subscriptions.display_streams == subscriptions.display_streams,
               "display subscription order must round trip");
  for (const auto& invalid : std::vector<std::vector<int>>{
           {}, {-1}, {32}, {0, 0}, {0, 1, 2, 3, 4}}) {
    subscriptions.display_streams = invalid;
    ok &= Expect(subscriptions.to_json().empty(), "invalid display subscription encoded");
  }
  for (const auto invalid : {"[]", "null", "1", "[1,1]", "[-1]", "[32]", "[1.5]",
                             "[18446744073709551615]", "[1,2,3,4,5]"}) {
    ok &= Expect(!parsed_subscriptions.from_json(
        std::string(R"({"type":19,"display_streams":)") + invalid + "}"),
        "invalid display subscription decoded");
  }
  ok &= Expect(crossdesk::ParseDisplayStreamId("Display1") == 0 &&
                   crossdesk::ParseDisplayStreamId("Display4") == 3 &&
                   crossdesk::ParseDisplayStreamId("Display32") == 31,
               "canonical display stream IDs must decode");
  for (const auto invalid : {"", "abc", "Display0", "Display01", "Display-1",
                             "Display1x", "Display33", "Display99999999999999"})
    ok &= Expect(!crossdesk::ParseDisplayStreamId(invalid), "invalid display stream ID accepted");

  crossdesk::RemoteAction change{};
  change.type = crossdesk::ControlType::display_resolution;
  change.resolution_change = {4, "retina", {1920, 1080}, 1};
  crossdesk::RemoteAction parsed_change{};
  const auto legacy_change = change.to_json();
  change.resolution_change.pixel_size = crossdesk::DisplayResolution{3840, 2160};
  const auto pixel_change = change.to_json();
  ok &= Expect(parsed_change.from_json(pixel_change) &&
                   parsed_change.resolution_change.pixel_size == change.resolution_change.pixel_size,
               "display resolution change must carry the physical mode");
  ok &= Expect(parsed_change.from_json(legacy_change) && !parsed_change.resolution_change.pixel_size,
               "legacy display resolution change has no physical mode");
  for (const auto invalid : {"null", R"({"width":3840})", R"({"width":3840,"height":2160.0})",
                            R"({"width":3840,"height":32769})", R"({"width":0,"height":2160})"}) {
    auto message = nlohmann::json::parse(pixel_change);
    message["display_resolution"]["pixel_size"] = nlohmann::json::parse(invalid);
    ok &= Expect(!parsed_change.from_json(message.dump()), "invalid physical mode accepted");
  }
  change.resolution_change.pixel_size = crossdesk::DisplayResolution{32769, 2160};
  ok &= Expect(change.to_json().empty(), "invalid physical mode was serialized");

  auto remembered_modes = nlohmann::json::array();
  for (int index = 0; index < crossdesk::kMaxResolutionDisplays; ++index) {
    remembered_modes.push_back({{"display_key", "display-" + std::to_string(index)},
                                {"width", 1920}, {"height", 1080}});
  }
  std::vector<crossdesk::DisplayResolutionPreference> parsed_modes;
  ok &= Expect(crossdesk::ParseDisplayResolutionPreferences(remembered_modes.dump(), parsed_modes) &&
                   parsed_modes.size() == crossdesk::kMaxResolutionDisplays, "32 wire display preferences must decode");
  remembered_modes.push_back({{"display_key", "overflow"}, {"width", 1920}, {"height", 1080}});
  ok &= Expect(!crossdesk::ParseDisplayResolutionPreferences(remembered_modes.dump(), parsed_modes),
               "a longer local history must not loosen the wire limit");
  remembered_modes.erase(remembered_modes.size() - 1);
  remembered_modes.back()["pixel_size"] = {{"width", 3840}};
  ok &= Expect(!crossdesk::ParseDisplayResolutionPreferences(remembered_modes.dump(), parsed_modes),
               "a malformed entry must still reject the entire wire list");

  crossdesk::RemoteAction relative_mouse{};
  relative_mouse.type = crossdesk::ControlType::mouse;
  relative_mouse.m = {0.0f, 0.0f, 0, crossdesk::MouseFlag::move, true, -10000.0f, 13.5f};
  ok &= Expect(parsed_mouse.from_json(relative_mouse.to_json()) &&
                   parsed_mouse.m.relative && parsed_mouse.m.dx == -10000.0f &&
                   parsed_mouse.m.dy == 13.5f &&
                   parsed_mouse.m.flag == crossdesk::MouseFlag::move,
               "relative mouse move should preserve signed deltas");
  for (const auto flag : {crossdesk::MouseFlag::left_down,
                         crossdesk::MouseFlag::right_up,
                         crossdesk::MouseFlag::middle_down,
                         crossdesk::MouseFlag::wheel_horizontal}) {
    relative_mouse.m = {0.0f, 0.0f, -1, flag, true, 0.0f, 0.0f};
    ok &= Expect(parsed_mouse.from_json(relative_mouse.to_json()) &&
                     parsed_mouse.m.relative && parsed_mouse.m.x == 0.0f &&
                     parsed_mouse.m.y == 0.0f && parsed_mouse.m.flag == flag &&
                     parsed_mouse.m.s == -1,
                 "relative mouse action should carry no position");
  }
  ok &= Expect(parsed_mouse.from_json(mouse.to_json()) && !parsed_mouse.m.relative,
               "legacy event must clear relative mode when reusing the decoder");

  relative_mouse.m = {0.0f, 0.0f, 0, crossdesk::MouseFlag::move, true, 1.0f, 10000.5f};
  ok &= Expect(relative_mouse.to_json().empty(),
               "relative mouse must not encode a delta outside the bounds");
  relative_mouse.m.dy = std::numeric_limits<float>::quiet_NaN();
  ok &= Expect(relative_mouse.to_json().empty(),
               "relative mouse must not encode a non-finite delta");
  for (const std::string dx : {"10001", "-10001", "3.5e38", "null"}) {
    ok &= Expect(!parsed_mouse.from_json(
                     "{\"type\":0,\"mouse\":{\"x\":0,\"y\":0,\"dx\":" + dx +
                     ",\"dy\":0,\"s\":0,\"flag\":0,\"relative\":true}}"),
                 "relative mouse must reject an invalid decoded delta");
  }

  ok &= Expect(!parsed_mouse.from_json(
                   "{\"type\":0,\"mouse\":{\"x\":0,\"y\":0,\"s\":0,"
                   "\"flag\":999,\"relative\":true}}"),
               "relative mouse must reject an unsupported flag");

  crossdesk::RemoteAction cursor{};
  cursor.type = crossdesk::ControlType::cursor_state;
  cursor.cs = {42, true, crossdesk::RemoteCursorShape::pointer,
               true, 0.25f, 0.75f, 0.001f, -0.002f, 1, true};
  crossdesk::RemoteAction parsed_cursor{};
  ok &= Expect(parsed_cursor.from_json(cursor.to_json()) &&
                   parsed_cursor.type == crossdesk::ControlType::cursor_state &&
                   parsed_cursor.cs.seq == cursor.cs.seq &&
                   parsed_cursor.cs.visible == cursor.cs.visible &&
                   parsed_cursor.cs.shape == cursor.cs.shape &&
                   parsed_cursor.cs.position_valid &&
                   parsed_cursor.cs.x == cursor.cs.x &&
                   parsed_cursor.cs.y == cursor.cs.y &&
                   parsed_cursor.cs.visual_offset_x ==
                       cursor.cs.visual_offset_x &&
                   parsed_cursor.cs.visual_offset_y ==
                       cursor.cs.visual_offset_y &&
                   parsed_cursor.cs.display_id == cursor.cs.display_id &&
                   parsed_cursor.cs.position_update,
               "cursor state JSON round trip changed position fields");

  crossdesk::RemoteAction legacy_cursor{};
  ok &= Expect(legacy_cursor.from_json(
                   "{\"type\":8,\"cursor_state\":{\"seq\":1,"
                   "\"visible\":true,\"shape\":0}}") &&
                   !legacy_cursor.cs.position_valid &&
                   legacy_cursor.cs.position_update &&
                   legacy_cursor.cs.display_id == -1,
               "legacy cursor state JSON should remain compatible");

  crossdesk::RemoteAction shape_only_cursor{};
  shape_only_cursor.type = crossdesk::ControlType::cursor_state;
  shape_only_cursor.cs = cursor.cs;
  shape_only_cursor.cs.position_update = false;
  crossdesk::RemoteAction parsed_shape_only_cursor{};
  ok &= Expect(parsed_shape_only_cursor.from_json(
                   shape_only_cursor.to_json()) &&
                   !parsed_shape_only_cursor.cs.position_update &&
                   parsed_shape_only_cursor.cs.shape == cursor.cs.shape,
               "shape-only cursor state should preserve update semantics");

  crossdesk::RemoteAction command{};
  command.type = crossdesk::ControlType::service_command;
  command.c.flag = crossdesk::ServiceCommandFlag::send_sas;
  crossdesk::RemoteAction parsed_command{};
  ok &= Expect(parsed_command.from_json(command.to_json()) &&
                   parsed_command.type ==
                       crossdesk::ControlType::service_command &&
                   parsed_command.c.flag ==
                       crossdesk::ServiceCommandFlag::send_sas,
               "service command JSON round trip failed");
  for (const auto flag : {crossdesk::ServiceCommandFlag::restart_host,
                          crossdesk::ServiceCommandFlag::shutdown_host}) {
    command.c.flag = flag;
    ok &= Expect(parsed_command.from_json(command.to_json()) &&
                     parsed_command.c.flag == flag,
                 "power service command JSON round trip failed");
  }
  command.c.flag = static_cast<crossdesk::ServiceCommandFlag>(99);
  ok &= Expect(command.to_json().empty(),
               "unknown service command should not be serialized");

  crossdesk::RemoteAction gamepad{};
  gamepad.type = crossdesk::ControlType::gamepad_state;
  gamepad.gp = {2, true, 0x8123, 255, 128, 1234, -2345, -1234, 32767};
  crossdesk::RemoteAction parsed_gamepad{};
  ok &= Expect(parsed_gamepad.from_json(gamepad.to_json()) &&
                   parsed_gamepad.gp.index == 2 && parsed_gamepad.gp.connected &&
                   parsed_gamepad.gp.buttons == gamepad.gp.buttons &&
                   parsed_gamepad.gp.left_trigger == 255 &&
                   parsed_gamepad.gp.right_trigger == 128 &&
                   parsed_gamepad.gp.left_x == 1234 &&
                   parsed_gamepad.gp.left_y == -2345 &&
                   parsed_gamepad.gp.right_x == -1234 &&
                   parsed_gamepad.gp.right_y == 32767,
               "gamepad state JSON round trip failed");
  gamepad.gp.index = 4;
  ok &= Expect(gamepad.to_json().empty(),
               "out-of-range gamepad index should not be serialized");
  ok &= Expect(!parsed_gamepad.from_json(
                   "{\"type\":17,\"gamepad_state\":{\"index\":4,"
                   "\"connected\":true,\"buttons\":0,\"left_trigger\":0,"
                   "\"right_trigger\":0,\"left_x\":0,\"left_y\":0,"
                   "\"right_x\":0,\"right_y\":0}}"),
               "out-of-range gamepad index should be rejected");

  char display_name[] = "Built-in Display";
  char* display_names[] = {display_name};
  int left[] = {0};
  int top[] = {0};
  int right[] = {2560};
  int bottom[] = {1600};
  crossdesk::RemoteAction host{};
  host.type = crossdesk::ControlType::host_infomation;
  std::strcpy(host.i.host_name, "Test Mac");
  std::strcpy(host.i.app_version, "1.5.3-2-20260928");
  host.i.platform = crossdesk::HostPlatform::MacOS;
  host.i.host_name_size = std::strlen(host.i.host_name);
  host.i.display_list = display_names;
  host.i.display_num = 1;
  host.i.left = left;
  host.i.top = top;
  host.i.right = right;
  host.i.bottom = bottom;
  host.i.supports_power_actions = true;
  std::strcpy(host.i.mac_address, "AA:BB:CC:DD:EE:FF");
  host.i.supports_gamepad = true;
  host.i.supports_yuv444 = true;
  crossdesk::RemoteAction parsed_host{};
  ok &= Expect(parsed_host.from_json(host.to_json()) &&
                   parsed_host.i.display_num == 1 &&
                   std::string(parsed_host.i.host_name) == "Test Mac" &&
                   std::string(parsed_host.i.app_version) == "1.5.3-2-20260928" &&
                   parsed_host.i.platform == crossdesk::HostPlatform::MacOS &&
                   std::string(parsed_host.i.display_list[0]) ==
                       "Built-in Display" &&
                   parsed_host.i.right[0] == 2560 &&
                   parsed_host.i.bottom[0] == 1600 &&
                   parsed_host.i.supports_power_actions &&
                   std::string(parsed_host.i.mac_address) ==
                       "AA:BB:CC:DD:EE:FF" &&
                   parsed_host.i.supports_gamepad &&
                   parsed_host.i.supports_yuv444,
               "host information JSON round trip failed");
  crossdesk::FreeRemoteAction(parsed_host);

  auto advertised = crossdesk::MakeHostInformation("Host", {}, true,
                                                   "1.5.3-20260928");
  advertised.i.supports_relative_mouse = true;
  advertised.i.supports_multi_display_stream = true;
  ok &= Expect(parsed_host.from_json(advertised.to_json()) &&
                   parsed_host.i.supports_relative_mouse &&
                   parsed_host.i.supports_multi_display_stream &&
                   std::string(parsed_host.i.app_version) == "1.5.3-20260928",
               "host information should keep explicit relative mouse support");
  crossdesk::FreeRemoteAction(parsed_host);
  crossdesk::FreeRemoteAction(advertised);

  auto wayland_host = crossdesk::MakeHostInformation(
      "Linux Host", {}, false, "1.7.8", crossdesk::HostPlatform::Linux);
  const auto legacy_host_info = nlohmann::json::parse(wayland_host.to_json());
  ok &= Expect(!wayland_host.i.uses_wayland_pointer &&
                   !legacy_host_info.at("host_info").contains("uses_wayland_pointer") &&
                   parsed_host.from_json(legacy_host_info.dump()) &&
                   !parsed_host.i.uses_wayland_pointer,
               "default Wayland pointer capability should be omitted and decode as false");

  wayland_host.i.uses_wayland_pointer = true;
  auto wayland_host_info = nlohmann::json::parse(wayland_host.to_json());
  ok &= Expect(wayland_host_info.at("host_info").value("uses_wayland_pointer", false) &&
                   parsed_host.from_json(wayland_host_info.dump()) &&
                   parsed_host.i.uses_wayland_pointer &&
                   parsed_host.to_json() == wayland_host.to_json(),
               "Wayland pointer capability should survive host information re-encoding");

  wayland_host_info["host_info"]["uses_wayland_pointer"] = "yes";
  ok &= Expect(parsed_host.from_json(wayland_host_info.dump()) &&
                   parsed_host.i.platform == crossdesk::HostPlatform::Linux &&
                   !parsed_host.i.uses_wayland_pointer &&
                   parsed_host.to_json() == legacy_host_info.dump(),
               "non-boolean Wayland pointer capability should fall back to false");
  crossdesk::FreeRemoteAction(parsed_host);
  crossdesk::FreeRemoteAction(wayland_host);

  host.i.mac_address[0] = 'a';
  ok &= Expect(host.to_json().empty(),
               "lowercase host MAC should be rejected");
  host.i.mac_address[0] = '\0';

  // The platform is optional metadata, not a requirement for connecting.
  for (const auto& platform : std::vector<std::string>{
           "windows", "linux", "macos", "ios", "android", "harmonyos", "unknown"}) {
    advertised = crossdesk::MakeHostInformation(
        "Host", {}, true, "1.5.3-20260928",
        crossdesk::ParseHostPlatform(platform));
    const auto message = advertised.to_json();
    ok &= Expect(message.find("\"platform\":\"" + platform + "\"") !=
                     std::string::npos,
                 "host factory must advertise the canonical platform string");
    ok &= Expect(parsed_host.from_json(message) &&
                     crossdesk::HostPlatformName(parsed_host.i.platform) == platform,
                 "host platform must survive a JSON round trip");
    crossdesk::FreeRemoteAction(parsed_host);
    crossdesk::FreeRemoteAction(advertised);
  }

  for (const auto& platform_field : std::vector<std::string>{
           "", ",\"platform\":null", ",\"platform\":123", ",\"platform\":true",
           ",\"platform\":[]", ",\"platform\":{}", ",\"platform\":\"\"",
           ",\"platform\":\"future-os\"", ",\"platform\":\"windows\\u0000extra\"",
           ",\"platform\":\"" + std::string(256, 'x') + "\""}) {
    const auto message =
        "{\"type\":3,\"host_info\":{\"host_name\":\"Legacy\","
        "\"display_num\":1,\"displays\":[{\"name\":\"Screen\",\"left\":0,"
        "\"top\":0,\"right\":1920,\"bottom\":1080}]" + platform_field + "}}";
    parsed_host.i.platform = crossdesk::HostPlatform::Windows;
    ok &= Expect(parsed_host.from_json(message) &&
                     parsed_host.i.platform == crossdesk::HostPlatform::Unknown &&
                     !parsed_host.i.supports_multi_display_stream &&
                     std::string(parsed_host.i.host_name) == "Legacy" &&
                     parsed_host.i.display_num == 1 &&
                     parsed_host.i.right[0] == 1920 && parsed_host.i.bottom[0] == 1080,
                 "missing or invalid platform must be unknown without losing host info");
    crossdesk::FreeRemoteAction(parsed_host);
  }
  advertised = crossdesk::MakeHostInformation("Legacy", {}, false);
  ok &= Expect(advertised.i.platform == crossdesk::HostPlatform::Unknown &&
                   advertised.to_json().find("\"platform\":\"unknown\"") !=
                       std::string::npos,
               "unspecified platform must be advertised as unknown");
  crossdesk::FreeRemoteAction(advertised);

  // Missing and malformed optional versions must not break legacy host info.
  for (const auto& version_field : std::vector<std::string>{
           "", ",\"app_version\":null", ",\"app_version\":123",
           ",\"app_version\":\"\"",
           ",\"app_version\":\"1.5.3\\u0000unexpected\"",
           ",\"app_version\":\"" + std::string(64, '1') + "\""}) {
    const auto message =
        "{\"type\":3,\"host_info\":{\"host_name\":\"Legacy\","
        "\"display_num\":0,\"displays\":[]" + version_field + "}}";
    ok &= Expect(parsed_host.from_json(message) &&
                     parsed_host.i.app_version[0] == '\0' &&
                     !parsed_host.i.supports_relative_mouse,
                 "legacy host information must not imply relative mouse support");
    crossdesk::FreeRemoteAction(parsed_host);
  }
  advertised = crossdesk::MakeHostInformation("Host", {}, false,
                                              std::string(64, '1'));
  ok &= Expect(advertised.i.app_version[0] == '\0',
               "oversized app version must not be truncated");
  crossdesk::FreeRemoteAction(advertised);

  const std::string name = "example.txt";
  const std::string payload = "CrossDesk wire";
  const auto encoded = crossdesk::EncodeFileChunk(
      17, 0, payload.size(), payload.data(),
      static_cast<uint32_t>(payload.size()), &name, true, true);
  crossdesk::FileChunkView chunk;
  ok &= Expect(crossdesk::DecodeFileChunk(
                   encoded.data(), encoded.size(), &chunk),
               "file chunk should decode");
  ok &= Expect(chunk.header.file_id == 17 && chunk.file_name == name &&
                   chunk.payload_size == payload.size() &&
                   std::memcmp(chunk.payload, payload.data(), payload.size()) ==
                       0,
               "file chunk round trip changed fields");
  ok &= Expect(!crossdesk::DecodeFileChunk(
                   encoded.data(), encoded.size() - 1, &chunk),
               "truncated file chunk should be rejected");
  ok &= Expect(crossdesk::EncodeFileChunk(
                   17, payload.size() + 1, payload.size(), nullptr, 0, nullptr,
                   false, false)
                   .empty(),
               "file chunk offset beyond total size should be rejected");
  ok &= Expect(crossdesk::EncodeFileChunk(
                   17, payload.size(), payload.size(), payload.data(), 1,
                   nullptr, false, false)
                   .empty(),
               "file chunk payload beyond remaining size should be rejected");
  ok &= Expect(crossdesk::EncodeFileChunk(
                   17, 0, 1, nullptr, 1, nullptr, false, false)
                   .empty(),
               "non-empty file chunk with null payload should be rejected");
  const std::string oversized_name(
      static_cast<std::size_t>(std::numeric_limits<uint16_t>::max()) + 1,
      'x');
  ok &= Expect(crossdesk::EncodeFileChunk(
                   17, 0, 0, nullptr, 0, &oversized_name, true, true)
                   .empty(),
               "oversized file name should be rejected");

  crossdesk::FileTransferAck ack{};
  ack.magic = crossdesk::kFileAckMagic;
  ack.file_id = 17;
  ack.acked_offset = payload.size();
  ack.total_size = payload.size();
  ack.flags = 1;
  const auto encoded_ack = crossdesk::EncodeFileTransferAck(ack);
  crossdesk::FileTransferAck decoded_ack{};
  ok &= Expect(crossdesk::DecodeFileTransferAck(
                   encoded_ack.data(), encoded_ack.size(), &decoded_ack) &&
                   decoded_ack.file_id == ack.file_id &&
                   decoded_ack.acked_offset == ack.acked_offset &&
                   decoded_ack.flags == ack.flags,
               "file acknowledgement round trip failed");
  ok &= Expect(!crossdesk::DecodeFileTransferAck(
                   encoded_ack.data(), encoded_ack.size() - 1, &decoded_ack),
               "short file acknowledgement should be rejected");
  auto invalid_ack = encoded_ack;
  crossdesk::FileTransferAck invalid_ack_value = ack;
  invalid_ack_value.acked_offset = invalid_ack_value.total_size + 1;
  invalid_ack =
      crossdesk::EncodeFileTransferAck(invalid_ack_value);
  ok &= Expect(!crossdesk::DecodeFileTransferAck(
                   invalid_ack.data(), invalid_ack.size(), &decoded_ack),
               "file acknowledgement beyond total size should be rejected");

  ok &= Expect(std::string(crossdesk::kControlStream) ==
                       "control_data" &&
                   std::string(crossdesk::kFileFeedbackStream) ==
                       "file_feedback",
               "stream names changed");
  ok &= Expect(crossdesk::MakeDisplayStreamId(0) == "Display1" &&
                   crossdesk::MakeDisplayStreamId(2) == "Display3" &&
                   crossdesk::IsRegisteredDisplayStreamId("Display2", 2) &&
                   !crossdesk::IsRegisteredDisplayStreamId("Display3", 2),
               "display stream identifiers changed");
  ok &= Expect(crossdesk::ResolveDisplayStreamId(nullptr, 1) == "Display1" &&
                   crossdesk::ResolveDisplayStreamId("invalid", 3, 1) ==
                       "Display2",
               "display stream fallback changed");

  for (int idx = 0; idx < 5; ++idx) {
    const int fps = crossdesk::VideoFrameRateFromIndex(idx);
    ok &= Expect(fps > 0 && crossdesk::VideoFrameRateToIndex(fps) == idx,
                 "video frame rate index mapping failed");
    crossdesk::RemoteAction vs_action{};
    vs_action.type = crossdesk::ControlType::video_settings;
    vs_action.vs = {2, fps, 1, 7, false, true};
    crossdesk::RemoteAction parsed_vs{};
    ok &= Expect(parsed_vs.from_json(vs_action.to_json()) &&
                     parsed_vs.vs.frame_rate == fps &&
                     parsed_vs.vs.quality == 2 &&
                     parsed_vs.vs.preference == 1 &&
                     parsed_vs.vs.chroma_444,
                 "high-refresh video_settings JSON round trip failed");
    const auto sub = crossdesk::PreviewSubscription::Interactive(2, fps, 1, true);
    auto sub_json = sub.ToJson();
    sub_json["request_id"] = 1;
    const auto parsed_sub = crossdesk::PreviewSubscription::Parse(sub_json);
    ok &= Expect(parsed_sub.has_value() && parsed_sub->frame_rate == fps,
                 "high-refresh preview_subscription parse failed");
  }
  ok &= Expect(!crossdesk::ValidVideoSettings({2, 45, 1, 1, false}) &&
                   !crossdesk::ValidVideoSettings({2, 240, 1, 1, false}),
               "unsupported interactive frame rates should be rejected");
  crossdesk::RemoteAction legacy_video{};
  ok &= Expect(legacy_video.from_json(
                   "{\"type\":11,\"video_settings\":{\"quality\":2,"
                   "\"frame_rate\":60,\"preference\":1,\"request_id\":1}}") &&
                   !legacy_video.vs.chroma_444,
               "legacy video settings should default to 4:2:0");
  for (bool enabled : {false, true}) {
    crossdesk::RemoteAction request{}, decoded{};
    request.type = crossdesk::ControlType::cursor_capture;
    request.a = enabled;
    ok &= Expect(decoded.from_json(request.to_json()) && decoded.type == request.type &&
                     decoded.a == enabled,
                 "cursor capture request round trip failed");
  }
  crossdesk::RemoteAction pointer{}, decoded_pointer{};
  pointer.type = crossdesk::ControlType::cursor_state;
  pointer.cs = {};
  pointer.cs.pointer_locked = true;
  pointer.cs.position_valid = pointer.cs.position_update = true;
  pointer.cs.display_id = 1;
  ok &= Expect(decoded_pointer.from_json(pointer.to_json()) &&
                   decoded_pointer.cs.pointer_locked && !decoded_pointer.cs.pointer_confined &&
                   decoded_pointer.cs.display_id == 1 && decoded_pointer.cs.position_update,
               "center lock or monitor transition did not survive wire encoding");
  pointer.cs.pointer_locked = false;
  pointer.cs.pointer_confined = true;
  ok &= Expect(decoded_pointer.from_json(pointer.to_json()) &&
                   !decoded_pointer.cs.pointer_locked && decoded_pointer.cs.pointer_confined,
               "window confinement flag was lost");
  ok &= Expect(decoded_pointer.from_json(
                   R"({"type":8,"cursor_state":{"seq":20,"visible":true,"shape":0}})") &&
                   !decoded_pointer.cs.pointer_locked && !decoded_pointer.cs.pointer_confined,
               "legacy cursor message must clear extensions");
  auto cursor_host = crossdesk::MakeHostInformation("Host", {}, false, "1.7.8");
  for (bool enabled : {true, false}) {
    cursor_host.i.supports_cursor_capture = enabled;
    auto message = nlohmann::json::parse(cursor_host.to_json());
    if (!enabled) message["host_info"].erase("supports_cursor_capture");
    crossdesk::RemoteAction decoded{};
    ok &= Expect(decoded.from_json(message.dump()) && decoded.i.supports_cursor_capture == enabled,
                 "cursor capture capability or legacy fallback failed");
    crossdesk::FreeRemoteAction(decoded);
  }
  crossdesk::FreeRemoteAction(cursor_host);
  return ok ? 0 : 1;
}
