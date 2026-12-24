param([string]$Xmake = "xmake")

$ErrorActionPreference = "Stop"
# 每个目标独立编译和执行，保留失败证据，同时跑完其余回归。
$targets = @(
  "crossdesk_wire_test", "keyboard_state_wire_test", "turn_policy_test",
  "path_manager_portable_test", "macos_keyboard_modifier_state_test", "cursor_position_test",
  "remote_stream_preferences_test", "remote_privacy_preferences_test", "repository_structure_test",
  "connection_status_protocol_test", "video_callback_lifetime_test", "windows_manifest_resource_test",
  "windows_service_mouse_ipc_test", "windows_unattended_policy_test", "windows_mouse_controller_safety_test",
  "personal_updater_test", "windows_keyboard_capturer_test", "windows_game_mouse_batch_test", "windows_cursor_probe_test", "windows_install_transaction_test", "windows_sas_guard_test", "windows_unattended_security_test",
  "windows_service_lifetime_test", "windows_autostart_test", "version_checker_test", "update_checker_test",
  "slint_stream_render_test", "slint_popup_render_test", "slint_ui_smoke_test"
)
$failed = @()
$sourceTargets = @(
  "repository_structure_test", "connection_status_protocol_test", "video_callback_lifetime_test",
  "windows_manifest_resource_test", "windows_service_mouse_ipc_test",
  "windows_mouse_controller_safety_test", "windows_sas_guard_test"
)
$savedBackend = $env:SLINT_BACKEND
try {
  $env:SLINT_BACKEND = "winit-software"
  foreach ($name in $targets) {
    & $Xmake b $name
    if ($LASTEXITCODE) { $failed += "$name (build)"; continue }
    if ($name -in $sourceTargets) {
      & $Xmake r -w $PSScriptRoot\.. $name
    } else {
      & $Xmake r $name
    }
    if ($LASTEXITCODE) { $failed += "$name (run)"; continue }
    Write-Host "PASS $name"
  }
} finally {
  $env:SLINT_BACKEND = $savedBackend
}
if ($failed) {
  Write-Error ("未通过：" + ($failed -join ", ")) -ErrorAction Continue
  exit 1
}
exit 0
