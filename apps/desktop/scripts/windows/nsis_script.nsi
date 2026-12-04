; Set search path
!addincludedir "${__FILEDIR__}"

; Installer initial constants
!define PRODUCT_NAME "CrossDesk"
!define PRODUCT_DISPLAY_NAME "CrossDesk 自用版"
!define PRODUCT_VERSION "${VERSION}"
!define PRODUCT_VERSION_NUMERIC "${VERSION_NUMERIC}"
!define PRODUCT_PUBLISHER "CrossDesk"
!define UNINSTALL_REG_KEY "CrossDesk"
!define PRODUCT_SERVICE_NAME "CrossDeskService"

!ifndef BUILD_DIR
    !define BUILD_DIR "..\..\..\..\build\windows\x64\release"
!endif
!ifndef OUTPUT_DIR
    !define OUTPUT_DIR "."
!endif
!ifndef PACKAGE_TAG
    !ifdef BUILD_ID
        !error "BUILD_ID requires PACKAGE_TAG; use pkg_x64.ps1 to compute it."
    !endif
    !define PACKAGE_TAG "${PRODUCT_VERSION}"
!endif
Var OtaMode

; Installer icon path
!define MUI_ICON "${__FILEDIR__}\..\..\resources\windows\crossdesk.ico"

; Compression settings
SetCompressor /FINAL lzma

; Request admin privileges (needed to write HKLM)
RequestExecutionLevel admin

; ------ MUI Modern UI Definition ------
!include "MUI.nsh"
!define MUI_ABORTWARNING
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES

; Add run-after-install option
!define MUI_FINISHPAGE_RUN
!define MUI_FINISHPAGE_RUN_TEXT "运行 ${PRODUCT_DISPLAY_NAME}"
!define MUI_FINISHPAGE_RUN_FUNCTION LaunchApp

!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_LANGUAGE "SimpChinese"
!insertmacro MUI_RESERVEFILE_INSTALLOPTIONS
; ------ End of MUI Definition ------

; Include LogicLib for process handling
!include "LogicLib.nsh"
!include "FileFunc.nsh"

Name "${PRODUCT_DISPLAY_NAME} ${PRODUCT_VERSION}"
OutFile "${OUTPUT_DIR}\crossdesk-win-x64-${PACKAGE_TAG}.exe"
VIProductVersion "${PRODUCT_VERSION_NUMERIC}"
VIAddVersionKey /LANG=2052 "CompanyName" "CrossDesk"
VIAddVersionKey /LANG=2052 "FileDescription" "${PRODUCT_DISPLAY_NAME} 安装程序"
VIAddVersionKey /LANG=2052 "FileVersion" "${PRODUCT_VERSION}"
VIAddVersionKey /LANG=2052 "LegalCopyright" "Copyright (C) CrossDesk contributors"
VIAddVersionKey /LANG=2052 "OriginalFilename" "crossdesk-win-x64-${PACKAGE_TAG}.exe"
VIAddVersionKey /LANG=2052 "ProductName" "${PRODUCT_DISPLAY_NAME}"
VIAddVersionKey /LANG=2052 "ProductVersion" "${PRODUCT_VERSION}"
!ifdef BUILD_ID
VIAddVersionKey /LANG=2052 "SpecialBuild" "${BUILD_ID}"
!endif
InstallDir "$PROGRAMFILES64\CrossDesk"
InstallDirRegKey HKCU "Software\${PRODUCT_NAME}" "InstallDir"
ShowInstDetails show

Section "MainSection"
    ; Check if CrossDesk is running
    StrCpy $1 "CrossDesk.exe"

    ${If} $OtaMode = 1
        ; 给客户端及后台守护进程留出正常退出的时间。
        StrCpy $R1 40
ota_wait:
        nsProcess::_FindProcess "$1"
        Pop $R0
        StrCmp $R0 0 0 installApp
        Sleep 250
        IntOp $R1 $R1 - 1
        StrCmp $R1 0 closeApp ota_wait
    ${EndIf}

    nsProcess::_FindProcess "$1"
    Pop $R0
    ${If} $R0 = 0  ;
        MessageBox MB_ICONQUESTION|MB_YESNO "CrossDesk is running. Do you want to close it and continue the installation?" IDYES closeApp IDNO cancelInstall
    ${Else}
        Goto installApp
    ${EndIf}

closeApp:
    nsProcess::_KillProcess "$1"
    Pop $R0
    Sleep 500
    Goto installApp

cancelInstall:
    SetDetailsPrint both
    MessageBox MB_ICONEXCLAMATION|MB_OK "Installation has been aborted."
    Abort

installApp:
    Call StopInstalledService
    ${If} $OtaMode = 1
        Call WaitForOtaServiceStopped
        ${If} ${Errors}
            SetErrorLevel 1
            Abort
        ${EndIf}
    ${EndIf}

    ; 覆盖安装时只清理旧版升级助手。
    Delete /REBOOTOK "$INSTDIR\crossdesk_updater.exe"

    SetOutPath "$INSTDIR"
    ; The signed release determines file versions, not filesystem timestamps.
    SetOverwrite on

    ; Main application executable path
    File /oname=CrossDesk.exe "${BUILD_DIR}\crossdesk.exe"
    ; Bundle service-side binaries required by the Windows service flow
    File "${BUILD_DIR}\crossdesk_service.exe"
    File "${BUILD_DIR}\crossdesk_session_helper.exe"
    File "${BUILD_DIR}\crossdesk_privacy_cursor_helper.exe"
    File "${BUILD_DIR}\crossdesk_privacy_window.dll"
    ; Require the Slint runtime so an incomplete build cannot be packaged.
    File "${BUILD_DIR}\slint_cpp.dll"
    ; Bundle the remaining runtime DLLs from the release output directory
    File /x crossdesk_privacy_window.dll /x slint_cpp.dll "${BUILD_DIR}\*.dll"
    ; Amyuni usbmmidd_v2 virtual display driver for headless hosts. xmake
    ; copies apps\desktop\resources\windows\usbmmidd_v2 into the release
    ; output directory after building crossdesk; its License.txt ships with it.
    File /r "${BUILD_DIR}\usbmmidd_v2"

    Call RegisterInstalledService

    ; Import the previous user's startup preference after installing service
    ; binaries.
    ClearErrors
    ExecWait '"$INSTDIR\CrossDesk.exe" --autostart-migrate' $0
    ${If} ${Errors}
    ${OrIf} $0 != 0
        DetailPrint "CrossDesk will retry auto-start migration on the next launch."
        IfSilent +2
        MessageBox MB_ICONEXCLAMATION|MB_OK "CrossDesk will retry auto-start migration when you next open it."
    ${EndIf}

    ; Write uninstall information
    WriteUninstaller "$INSTDIR\uninstall.exe"

    WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}" "DisplayName" "${PRODUCT_DISPLAY_NAME}"
    WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}" "UninstallString" "$INSTDIR\uninstall.exe"
    WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}" "DisplayVersion" "${PRODUCT_VERSION}"
    WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}" "InstallLocation" "$INSTDIR"
    WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}" "Publisher" "${PRODUCT_PUBLISHER}"
    DeleteRegValue HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}" "URLInfoAbout"
    WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}" "DisplayIcon" "$INSTDIR\CrossDesk.exe"
    WriteRegDWORD HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}" "NoModify" 1
    WriteRegDWORD HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}" "NoRepair" 1
    WriteRegStr HKCU "Software\${PRODUCT_NAME}" "InstallDir" "$INSTDIR"
SectionEnd

Section -AdditionalIcons
    ; Desktop shortcut
    CreateShortCut "$DESKTOP\${PRODUCT_NAME}.lnk" "$INSTDIR\CrossDesk.exe" "" "$INSTDIR\CrossDesk.exe"

    ; Start menu shortcut
    CreateShortCut "$SMPROGRAMS\${PRODUCT_NAME}.lnk" "$INSTDIR\CrossDesk.exe" "" "$INSTDIR\CrossDesk.exe"
SectionEnd

Section "Uninstall"
    ; Check if CrossDesk is running
    StrCpy $1 "CrossDesk.exe"
    
    nsProcess::_FindProcess "$1"
    Pop $R0
    ${If} $R0 = 0
        MessageBox MB_ICONQUESTION|MB_YESNO "CrossDesk is running. Do you want to close it and uninstall?" IDYES closeApp IDNO cancelUninstall
    ${Else}
        Goto uninstallApp
    ${EndIf}

closeApp:
    nsProcess::_KillProcess "$1"
    Pop $R0
    Sleep 500
    Goto uninstallApp

cancelUninstall:
    SetDetailsPrint both
    MessageBox MB_ICONEXCLAMATION|MB_OK "Uninstallation has been aborted."
    Abort

uninstallApp:
    ClearErrors
    ExecWait '"$INSTDIR\CrossDesk.exe" --autostart-uninstall' $0
    ${If} ${Errors}
    ${OrIf} $0 != 0
        MessageBox MB_ICONEXCLAMATION|MB_OK "Could not remove CrossDesk auto-start. Remove any remaining CrossDesk Autostart tasks in Task Scheduler."
    ${EndIf}
    Call un.UnregisterInstalledService
    SetShellVarContext all
    IfFileExists "$APPDATA\CrossDeskUnattended" 0 keepMachineProfile
    MessageBox MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2 "Delete the machine device ID, saved password and trusted devices? Choose No to keep them for reinstallation." /SD IDNO IDNO keepMachineProfile
    ClearErrors
    ExecWait '"$INSTDIR\CrossDesk.exe" --purge-unattended-profile' $0
    ${If} ${Errors}
    ${OrIf} $0 != 0
        MessageBox MB_ICONSTOP|MB_OK "Could not delete the machine profile. Close all CrossDesk processes and retry the uninstall."
        Abort
    ${EndIf}
keepMachineProfile:
    SetShellVarContext current
    Call un.RemoveUsbmmiddDriver

    ; Delete main executable and uninstaller
    Delete "$INSTDIR\CrossDesk.exe"
    Delete "$INSTDIR\crossdesk_updater.exe"
    Delete "$INSTDIR\crossdesk_service.exe"
    Delete "$INSTDIR\crossdesk_session_helper.exe"
    Delete "$INSTDIR\crossdesk_privacy_cursor_helper.exe"
    Delete "$INSTDIR\crossdesk_privacy_window.dll"
    Delete "$INSTDIR\uninstall.exe"

    ; Leave the install directory before removing it
    SetOutPath "$TEMP"

    ; Recursively delete installation directory
    RMDir /r "$INSTDIR"

    ; Delete desktop and start menu shortcuts
    Delete "$DESKTOP\${PRODUCT_NAME}.lnk"
    Delete "$SMPROGRAMS\${PRODUCT_NAME}.lnk"

    ; Delete registry uninstall entry
    DeleteRegKey HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}"

    ; Delete remembered install dir
    DeleteRegKey HKCU "Software\${PRODUCT_NAME}"

    ; Recursively delete CrossDesk folder in user AppData
    RMDir /r "$APPDATA\CrossDesk"
    RMDir /r "$LOCALAPPDATA\CrossDesk"
SectionEnd

; ------ Functions ------
Function .onInit
    StrCpy $OtaMode 0
    IfSilent 0 ota_init_done
    ${GetParameters} $0
    ${GetOptions} $0 "/CROSSDESK_OTA" $1
    ${IfNot} ${Errors}
        StrCpy $OtaMode 1
    ${EndIf}
ota_init_done:
FunctionEnd

Function .onInstSuccess
    ${If} $OtaMode = 1
        ; 安装器已提权，直接以安装版清单要求的管理员权限启动。
        ClearErrors
        SetOutPath "$INSTDIR"
        Exec '"$INSTDIR\CrossDesk.exe"'
        ${If} ${Errors}
            SetErrorLevel 2
        ${EndIf}
    ${EndIf}
FunctionEnd

Function LaunchApp
    Exec "$INSTDIR\CrossDesk.exe"
FunctionEnd

Function .onInstFailed
    SetErrorLevel 1
FunctionEnd

Function StopInstalledService
    IfFileExists "$INSTDIR\CrossDesk.exe" 0 stop_with_sc
    IfFileExists "$INSTDIR\crossdesk_service.exe" 0 stop_with_sc

    DetailPrint "Stopping existing CrossDesk service"
    ClearErrors
    ExecWait '"$INSTDIR\CrossDesk.exe" --service-stop' $0
    ${IfNot} ${Errors}
    ${AndIf} $0 = 0
        Return
    ${EndIf}

stop_with_sc:
    DetailPrint "Stopping existing CrossDesk service via Service Control Manager"
    ExecWait '"$SYSDIR\sc.exe" stop ${PRODUCT_SERVICE_NAME}' $0
    ${If} $OtaMode = 1
        ; 旧版服务可能正在停止，由 SCM 状态检查决定能否覆盖。
        Return
    ${EndIf}
    ${If} $0 != 0
    ${AndIf} $0 != 1060
    ${AndIf} $0 != 1062
        MessageBox MB_ICONSTOP|MB_OK "Failed to stop the existing CrossDesk service. The installation will be aborted."
        Abort
    ${EndIf}
    Sleep 1500
FunctionEnd

Function WaitForOtaServiceStopped
    System::Call 'advapi32::OpenSCManagerW(p 0, p 0, i 1) p.r6'
    StrCmp $6 0 ota_service_failed
    System::Call 'advapi32::OpenServiceW(p r6, w "${PRODUCT_SERVICE_NAME}", i 4) p.r7 ?e'
    Pop $9
    ${If} $7 = 0
        System::Call 'advapi32::CloseServiceHandle(p r6)'
        StrCmp $9 1060 ota_service_stopped ota_service_failed
    ${EndIf}
    ; SERVICE_STATUS 的第二个 DWORD 为当前状态，1 表示已停止。
    System::Alloc 28
    Pop $8
    StrCpy $4 0
    StrCpy $5 40
ota_service_wait:
    System::Call 'advapi32::QueryServiceStatus(p r7, p r8) i.r9'
    StrCmp $9 0 ota_service_close
    System::Call '*$8(i, i .r4)'
    StrCmp $4 1 ota_service_close
    Sleep 250
    IntOp $5 $5 - 1
    StrCmp $5 0 ota_service_close ota_service_wait
ota_service_close:
    System::Free $8
    System::Call 'advapi32::CloseServiceHandle(p r7)'
    System::Call 'advapi32::CloseServiceHandle(p r6)'
    StrCmp $4 1 ota_service_stopped
ota_service_failed:
    DetailPrint "CrossDeskService did not stop; OTA cannot overwrite the files."
    SetErrors
    Return
ota_service_stopped:
    ClearErrors
FunctionEnd

Function WaitForOtaServiceRunning
    StrCpy $4 0
    System::Call 'advapi32::OpenSCManagerW(p 0, p 0, i 1) p.r6'
    StrCmp $6 0 ota_service_not_ready
    System::Call 'advapi32::OpenServiceW(p r6, w "${PRODUCT_SERVICE_NAME}", i 4) p.r7'
    StrCmp $7 0 ota_service_close_manager
    System::Alloc 28
    Pop $8
    StrCmp $8 0 ota_service_close_handle

    ; 用单调时钟限制等待时间，避免每轮查询和调度的耗时累积。
    System::Call 'kernel32::GetTickCount64() l.r5'
ota_service_wait_running:
    System::Call 'kernel32::GetTickCount64() l.r9'
    System::Int64Op $9 - $5
    Pop $9
    IntCmp $9 30000 ota_service_free_status 0 ota_service_free_status
    System::Call 'advapi32::QueryServiceStatus(p r7, p r8) i.r9'
    StrCmp $9 0 ota_service_free_status
    ; SERVICE_STATUS 偏移 4 的 DWORD 是当前状态，只在 START_PENDING（2）时等候。
    System::Call '*$8(i, i .r4)'
    StrCmp $4 2 0 ota_service_free_status
    Sleep 250
    Goto ota_service_wait_running

ota_service_free_status:
    System::Free $8
ota_service_close_handle:
    System::Call 'advapi32::CloseServiceHandle(p r7)'
ota_service_close_manager:
    System::Call 'advapi32::CloseServiceHandle(p r6)'
    StrCmp $4 4 ota_service_running
ota_service_not_ready:
    SetErrors
    Return
ota_service_running:
    ClearErrors
FunctionEnd

Function RegisterInstalledService
    IfFileExists "$INSTDIR\CrossDesk.exe" 0 missing_service_binary
    IfFileExists "$INSTDIR\crossdesk_service.exe" 0 missing_service_binary
    IfFileExists "$INSTDIR\crossdesk_session_helper.exe" 0 missing_service_binary

    DetailPrint "Registering CrossDesk service"
    ${If} $OtaMode = 1
        ; 在注册服务前检查无人值守设置，纳入对注册命令本身的检查。
        SetRegView 64
        ReadRegDWORD $1 HKLM "Software\CrossDesk\Unattended" "Enabled"
        SetRegView 32
        StrCmp $1 1 restore_ota_service
    ${EndIf}
    ExecWait '"$INSTDIR\CrossDesk.exe" --service-install' $0
    ${If} $0 != 0
        IfSilent +2
        MessageBox MB_ICONSTOP|MB_OK "Failed to register the CrossDesk service. The installation will be aborted."
        SetErrorLevel 1
        Abort
    ${EndIf}

    ; 静默 OTA 只使用注册前读取到的无人值守设置。
    StrCmp $OtaMode 1 service_registered

    ; Preserve an existing unattended opt-in and resume it after upgrades.
    ; A fresh install still registers the ordinary on-demand lock-screen service.
    SetRegView 64
    ReadRegDWORD $1 HKLM "Software\CrossDesk\Unattended" "Enabled"
    SetRegView 32
    ${If} $1 = 1
        ExecWait '"$INSTDIR\CrossDesk.exe" --service-start' $0
        ${If} $0 != 0
            MessageBox MB_ICONEXCLAMATION|MB_OK "Could not restart the unattended host. Run CrossDesk.exe --service-start from an administrator terminal."
        ${EndIf}
    ${EndIf}
service_registered:
    DetailPrint "CrossDesk service registered"

    Return

restore_ota_service:
    ClearErrors
    ExecWait '"$INSTDIR\CrossDesk.exe" --service-install' $0
    IfErrors ota_service_restore_failed
    StrCmp $0 0 0 ota_service_restore_failed

    ClearErrors
    ExecWait '"$INSTDIR\CrossDesk.exe" --service-start' $0
    IfErrors ota_service_restore_failed
    StrCmp $0 0 0 ota_service_restore_failed

    Call WaitForOtaServiceRunning
    IfErrors ota_service_restore_failed
    Goto service_registered

ota_service_restore_failed:
    DetailPrint "CrossDeskService could not be restored. OTA will not restart CrossDesk."
    SetErrorLevel 1
    Abort

missing_service_binary:
    IfSilent +2
    MessageBox MB_ICONSTOP|MB_OK "CrossDesk service files are missing from the installer package. The installation will be aborted."
    SetErrorLevel 1
    Abort
FunctionEnd

Function un.UnregisterInstalledService
    ; Also disarm unattended startup when removal must fall back to sc.exe.
    SetRegView 64
    DeleteRegKey HKLM "Software\CrossDesk\Unattended"
    SetRegView 32
    IfFileExists "$INSTDIR\CrossDesk.exe" 0 unregister_with_sc

    DetailPrint "Stopping CrossDesk service"
    ExecWait '"$INSTDIR\CrossDesk.exe" --service-stop' $0
    ${If} $0 = 0
        DetailPrint "Removing CrossDesk service"
        ExecWait '"$INSTDIR\CrossDesk.exe" --service-uninstall' $0
        ${If} $0 = 0
            Return
        ${EndIf}
    ${EndIf}

unregister_with_sc:
    DetailPrint "Removing CrossDesk service via Service Control Manager"
    ExecWait '"$SYSDIR\sc.exe" stop ${PRODUCT_SERVICE_NAME}' $0
    ${If} $0 != 0
    ${AndIf} $0 != 1060
    ${AndIf} $0 != 1062
        MessageBox MB_ICONSTOP|MB_OK "Failed to stop the CrossDesk service. Uninstall will be aborted."
        Abort
    ${EndIf}
    Sleep 1500

    ExecWait '"$SYSDIR\sc.exe" delete ${PRODUCT_SERVICE_NAME}' $0
    ${If} $0 != 0
    ${AndIf} $0 != 1060
        MessageBox MB_ICONSTOP|MB_OK "Failed to remove the CrossDesk service. Uninstall will be aborted."
        Abort
    ${EndIf}
FunctionEnd

; The session helper (or an elevated CrossDesk) installs the bundled usbmmidd
; driver on first headless use and records HKLM\SOFTWARE\CrossDesk\
; UsbmmiddDriverInstalled in the 64-bit registry view. Only a driver CrossDesk
; installed is removed here; one set up by the user for other software stays.
; deviceinstaller64.exe resolves usbmmIdd.dll relative to the working
; directory, so run it from the driver folder. Failures are logged, not fatal:
; the driver can still be removed from Device Manager.
Function un.RemoveUsbmmiddDriver
    IfFileExists "$INSTDIR\usbmmidd_v2\deviceinstaller64.exe" 0 done

    SetRegView 64
    ClearErrors
    ReadRegDWORD $0 HKLM "Software\${PRODUCT_NAME}" "UsbmmiddDriverInstalled"
    ${If} ${Errors}
    ${OrIf} $0 != 1
        SetRegView lastused
        Return
    ${EndIf}

    DetailPrint "Removing the usbmmidd virtual display driver installed by CrossDesk"
    SetOutPath "$INSTDIR\usbmmidd_v2"
    ; Unplug every virtual monitor first (the driver allows up to four).
    StrCpy $1 0
unplug_loop:
    nsExec::ExecToLog '"$INSTDIR\usbmmidd_v2\deviceinstaller64.exe" enableidd 0'
    Pop $2
    IntOp $1 $1 + 1
    ${If} $2 = 0
    ${AndIf} $1 < 4
        Goto unplug_loop
    ${EndIf}
    nsExec::ExecToLog '"$INSTDIR\usbmmidd_v2\deviceinstaller64.exe" stop usbmmidd'
    Pop $2
    nsExec::ExecToLog '"$INSTDIR\usbmmidd_v2\deviceinstaller64.exe" remove usbmmidd'
    Pop $2
    ${If} $2 != 0
        DetailPrint "usbmmidd driver removal returned $2; remove 'USB Mobile Monitor Virtual Display' from Device Manager if it remains"
    ${EndIf}
    SetOutPath "$TEMP"

    DeleteRegValue HKLM "Software\${PRODUCT_NAME}" "UsbmmiddDriverInstalled"
    DeleteRegKey /ifempty HKLM "Software\${PRODUCT_NAME}"
    SetRegView lastused

done:
FunctionEnd
