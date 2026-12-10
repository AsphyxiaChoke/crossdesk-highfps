; Set search path
!addincludedir "${__FILEDIR__}"
!addplugindir /x86-unicode "${__FILEDIR__}"
!define /ifndef TARGET_ARCH x64
!define /ifndef APP_BUILD_DIR "..\..\..\..\build\windows\${TARGET_ARCH}\release"
!define /ifndef PACKAGE_TAG "${VERSION}"
!define /ifndef PACKAGE_OUTPUT "crossdesk-win-${TARGET_ARCH}-${PACKAGE_TAG}.exe"
!define /ifndef BUILD_ID ""
!ifndef SERVICE_BUILD_ID
    !error "Package the installer with pkg.ps1 to supply the expected service build."
!endif

; Installer initial constants
!define PRODUCT_NAME "CrossDesk"
!define PRODUCT_VERSION "${VERSION}"
!define PRODUCT_VERSION_NUMERIC "${VERSION_NUMERIC}"
!define PRODUCT_PUBLISHER "CrossDesk"
!define APP_NAME "CrossDesk"
!define UNINSTALL_REG_KEY "CrossDesk"
!define UNINSTALL_REG_PATH "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}"
!define UNLOCK_CLSID "{FBEC31A3-7425-4EB0-9A95-C0F61B79CF3A}"
!define UNLOCK_PROVIDER "Software\Microsoft\Windows\CurrentVersion\Authentication\Credential Providers\${UNLOCK_CLSID}"
!define UNLOCK_COM "Software\Classes\CLSID\${UNLOCK_CLSID}"
!define PRODUCT_SERVICE_NAME "CrossDeskService"
!define REPAIR_FILENAME "Repair-CrossDesk-Service.cmd"
!define REPAIR_SHORTCUT "CrossDesk 服务修复.lnk"

; Installer icon path
!define MUI_ICON "${__FILEDIR__}\..\..\resources\windows\crossdesk.ico"

; Compression settings
SetCompressor /FINAL lzma

; Request admin privileges (needed to write HKLM)
RequestExecutionLevel admin
AllowSkipFiles off

; ------ MUI Modern UI Definition ------
!include "MUI.nsh"
!include "nsDialogs.nsh"
!define MUI_ABORTWARNING
!define MUI_WELCOMEPAGE_TEXT "安装程序将安装 CrossDesk，并准备 Amyuni 虚拟显示驱动和 VB-Audio 的 VB-CABLE 虚拟声卡。已有驱动将直接复用。"
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES

; Add run-after-install option
!define MUI_FINISHPAGE_RUN
!define MUI_FINISHPAGE_RUN_TEXT "Run ${PRODUCT_NAME}"
!define MUI_FINISHPAGE_RUN_FUNCTION LaunchApp
!define MUI_FINISHPAGE_NOREBOOTSUPPORT

!insertmacro MUI_PAGE_FINISH
UninstPage custom un.DataPage un.LeaveDataPage
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "SimpChinese"
!insertmacro MUI_RESERVEFILE_INSTALLOPTIONS
; ------ End of MUI Definition ------

; Include LogicLib for process handling
!include "LogicLib.nsh"
!include "WinVer.nsh"
!include "x64.nsh"
!include "FileFunc.nsh"
Var UpdateMode
Var OtaMode
Var OtaParent
Var OtaAdmissionHandle
Var OtaServiceState
Var OtaServiceProbeOnly
Var RestoreLegacyService
Var DriverSetupResult
Var UnattendedBeforeInstall
Var InstallFailureCode
Var PurgeCheckbox
Var PurgeLocalData

Function .onInit
    StrCpy $InstallFailureCode 1
    ${IfNot} ${AtLeastWin10}
        MessageBox MB_ICONSTOP|MB_OK "CrossDesk 需要 Windows 10 或更高版本。" /SD IDOK
        SetErrorLevel 1
        Abort
    ${EndIf}
    !if "${TARGET_ARCH}" == "x64"
        ${IfNot} ${RunningX64}
            MessageBox MB_ICONSTOP|MB_OK "For 32-bit Windows, use the CrossDesk x86 installer." /SD IDOK
            SetErrorLevel 1
            Abort
        ${EndIf}
    !endif
    ${GetParameters} $0
    StrCpy $OtaAdmissionHandle 0
    ClearErrors
    ${GetOptions} $0 "/CROSSDESK_UPDATE" $1
    StrCpy $UpdateMode 0
    ${IfNot} ${Errors}
        StrCpy $UpdateMode 1
    ${EndIf}
    StrCpy $OtaMode 0
    ClearErrors
    ${GetOptions} $0 "/CROSSDESK_OTA" $1
    ${IfNot} ${Errors}
        IfSilent 0 ota_init_failed
        StrCpy $OtaMode 1
        StrCpy $UpdateMode 1
        ClearErrors
        ${GetOptions} $0 "/OTA_PARENT=" $OtaParent
        Push $0
        Call ValidateOtaDirectory
        IfErrors ota_init_failed
        Pop $0
        ClearErrors
        ${GetOptions} $0 "/OTA_HANDOFF" $1
        ${IfNot} ${Errors}
            StrCmp $OtaParent "" ota_init_failed
            ; 接力持有前端的全局门禁，直到覆盖和验证结束。
            System::Call 'kernel32::OpenEventW(i 0x00100000, i 0, w "Global\CrossDeskOtaAdmission-v1") p.s'
            Pop $OtaAdmissionHandle
            StrCmp $OtaAdmissionHandle 0 ota_init_failed
            System::Call 'kernel32::WaitForSingleObject(p $OtaAdmissionHandle, i 0) i.r9'
            StrCmp $9 0 0 ota_init_failed
            StrCpy $3 "Local\CrossDeskOtaReady-v1-$OtaParent"
            System::Call 'kernel32::OpenEventW(i 2, i 0, w r3) p.r6'
            StrCmp $6 0 ota_init_failed
            System::Call 'kernel32::SetEvent(p r6) i.r9'
            System::Call 'kernel32::CloseHandle(p r6)'
            StrCmp $9 0 ota_init_failed
        ${EndIf}
    ${EndIf}
    Return
ota_init_failed:
    SetErrorLevel 43
    Abort
FunctionEnd

Name "${PRODUCT_NAME} ${PRODUCT_VERSION}"
OutFile "${PACKAGE_OUTPUT}"
VIProductVersion "${PRODUCT_VERSION_NUMERIC}"
VIAddVersionKey /LANG=2052 "CompanyName" "CrossDesk"
VIAddVersionKey /LANG=2052 "FileDescription" "CrossDesk Installer"
VIAddVersionKey /LANG=2052 "FileVersion" "${PRODUCT_VERSION}"
VIAddVersionKey /LANG=2052 "LegalCopyright" "Copyright (C) CrossDesk contributors"
VIAddVersionKey /LANG=2052 "OriginalFilename" "crossdesk-win-${TARGET_ARCH}-${PACKAGE_TAG}.exe"
VIAddVersionKey /LANG=2052 "ProductName" "${PRODUCT_NAME}"
VIAddVersionKey /LANG=2052 "ProductVersion" "${PRODUCT_VERSION}"
VIAddVersionKey /LANG=2052 "SpecialBuild" "${BUILD_ID}"
!if "${TARGET_ARCH}" == "x64"
    InstallDir "$PROGRAMFILES64\CrossDesk"
!else
    InstallDir "$PROGRAMFILES\CrossDesk"
!endif
InstallDirRegKey HKCU "Software\${PRODUCT_NAME}" "InstallDir"
ShowInstDetails show

Section "MainSection"
    ; The updater has already coordinated shutdown. Never kill unrelated
    ; instances by name during an unattended upgrade.
    ${If} $UpdateMode = 1
        Goto installApp
    ${EndIf}
    ; Check if CrossDesk is running
    StrCpy $1 "CrossDesk.exe"
    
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
    ${If} ${RunningX64}
        SetRegView 64
    ${EndIf}
    ReadRegDWORD $UnattendedBeforeInstall HKLM "Software\CrossDesk\Unattended" "Enabled"
    SetRegView 32
    ${If} $OtaMode = 1
    ${AndIf} $OtaParent != ""
        Call WaitForOtaParent
        IfErrors cancel_ota
        ${If} $OtaAdmissionHandle != 0
            System::Call 'kernel32::WaitForSingleObject(p $OtaAdmissionHandle, i 0) i.r9'
            StrCmp $9 0 0 cancel_ota
        ${EndIf}
    ${EndIf}
    StrCpy $RestoreLegacyService 0
    ${If} $OtaMode = 1
    ${AndIf} $OtaParent == ""
        StrCpy $OtaServiceState 4
        StrCpy $OtaServiceProbeOnly 1
        Call WaitForOtaServiceState
        ${IfNot} ${Errors}
            StrCpy $RestoreLegacyService 1
        ${EndIf}
        StrCpy $OtaServiceProbeOnly 0
    ${EndIf}
    Call StopInstalledService
    ${If} $OtaMode = 1
        StrCpy $OtaServiceState 1
        Call WaitForOtaServiceState
        IfErrors cancel_ota
        ${If} $OtaParent == ""
            Call WaitForOtaParent
            IfErrors cancel_ota
        ${EndIf}
    ${EndIf}

    StrCpy $InstallFailureCode 45
    SetErrorLevel $InstallFailureCode
    ClearErrors
    ; 避免静默安装遇到占用时弹出重试对话框。try 会设置错误标记，
    ; 每组 File 紧随 IfErrors，写入失败必须中止。
    SetOverwrite try
    SetOutPath "$INSTDIR"
    File "/oname=${REPAIR_FILENAME}" "${REPAIR_SCRIPT}"
    IfErrors failed_payload
    SetShellVarContext all
    CreateShortCut "$SMPROGRAMS\${REPAIR_SHORTCUT}" "$INSTDIR\${REPAIR_FILENAME}" "" "$INSTDIR\CrossDesk.exe"
    SetShellVarContext current
    ClearErrors
    ; Main application executable path
    File /oname=CrossDesk.exe "${APP_BUILD_DIR}\crossdesk.exe"
    IfErrors failed_payload
    ; Bundle service-side binaries required by the Windows service flow
    File "${APP_BUILD_DIR}\crossdesk_service.exe"
    IfErrors failed_payload
    File "${APP_BUILD_DIR}\crossdesk_session_helper.exe"
    IfErrors failed_payload
    File "${APP_BUILD_DIR}\crossdesk_privacy_cursor_helper.exe"
    File "${APP_BUILD_DIR}\crossdesk_privacy_window.dll"
    IfErrors failed_payload
    ; Require the Slint runtime so an incomplete build cannot be packaged.
    File "${APP_BUILD_DIR}\slint_cpp.dll"
    ; Bundle the remaining runtime DLLs from the release output directory
    File "${APP_BUILD_DIR}\wgc_plugin.dll"
    IfErrors failed_payload
    File /nonfatal /x crossdesk_unlock.dll /x crossdesk_privacy_window.dll /x slint_cpp.dll /x wgc_plugin.dll "${APP_BUILD_DIR}\*.dll"
    ; Amyuni usbmmidd_v2 virtual display driver for headless hosts. xmake
    ; copies apps\desktop\resources\windows\usbmmidd_v2 into the release
    ; output directory after building crossdesk; its License.txt ships with it.
    File /r "${APP_BUILD_DIR}\usbmmidd_v2"
    File "${APP_BUILD_DIR}\VBCABLE_Driver_Pack46.zip"
    IfErrors failed_payload
    Delete "$INSTDIR\crossdesk_updater.exe"
    ClearErrors

    ; LogonUI loads this DLL as SYSTEM. Always use the native, protected
    ; system directory even when the user chooses a custom application folder.
    !if "${TARGET_ARCH}" == "x64"
        SetRegView 64
        ${DisableX64FSRedirection}
    !else
        ${IfNot} ${RunningX64}
    !endif
        SetOutPath "$SYSDIR"
        File "${APP_BUILD_DIR}\crossdesk_unlock.dll"
        IfErrors failed_unlock_payload
        WriteRegStr HKLM "${UNLOCK_COM}\InprocServer32" "" "$SYSDIR\crossdesk_unlock.dll"
        WriteRegStr HKLM "${UNLOCK_COM}\InprocServer32" "ThreadingModel" "Apartment"
        WriteRegStr HKLM "${UNLOCK_PROVIDER}" "" "CrossDesk"
        SetOutPath "$INSTDIR"
    !if "${TARGET_ARCH}" == "x64"
        ${EnableX64FSRedirection}
        SetRegView 32
    !else
        ${EndIf}
    !endif
    SetOverwrite on
    SetErrorLevel 0

    ${If} $OtaMode = 0
        Call PrepareBundledDrivers
    ${EndIf}
    Call RegisterInstalledService

    ; Import the previous user's startup preference after installing service
    ; binaries. The migration CLI also runs during a silent updater install.
    ClearErrors
    ${If} $OtaMode = 0
        ExecWait '"$INSTDIR\CrossDesk.exe" --autostart-migrate' $0
    ${Else}
        StrCpy $0 0
    ${EndIf}
    ${If} ${Errors}
    ${OrIf} $0 != 0
        DetailPrint "CrossDesk will retry auto-start migration on the next launch."
        IfSilent +2
        MessageBox MB_ICONEXCLAMATION|MB_OK "CrossDesk will retry auto-start migration when you next open it."
    ${EndIf}

    ; Write uninstall information
    WriteUninstaller "$INSTDIR\uninstall.exe"

    WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}" "DisplayName" "${PRODUCT_NAME}"
    WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}" "UninstallString" "$INSTDIR\uninstall.exe"
    WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}" "DisplayVersion" "${PRODUCT_VERSION}"
    WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}" "InstallLocation" "$INSTDIR"
    WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}" "Publisher" "${PRODUCT_PUBLISHER}"
    DeleteRegValue HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}" "URLInfoAbout"
    DeleteRegValue HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}" "URLUpdateInfo"
    DeleteRegValue HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}" "HelpLink"
    WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}" "DisplayIcon" "$INSTDIR\CrossDesk.exe"
    WriteRegDWORD HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}" "NoModify" 1
    WriteRegDWORD HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}" "NoRepair" 1
    WriteRegStr HKCU "Software\${PRODUCT_NAME}" "InstallDir" "$INSTDIR"
    Call VerifyUnattendedUpgrade
    Goto main_done
cancel_ota:
    ${If} $RestoreLegacyService = 1
        DetailPrint "覆盖尚未开始，尝试恢复升级前正在运行的服务。"
        ClearErrors
        ExecWait '"$SYSDIR\sc.exe" start ${PRODUCT_SERVICE_NAME}' $0
        ${If} ${Errors}
            DetailPrint "未能启动原服务恢复命令，仍检查服务状态。"
        ${Else}
            DetailPrint "原服务恢复命令返回：$0"
        ${EndIf}
        StrCpy $OtaServiceState 4
        StrCpy $OtaServiceProbeOnly 0
        Call WaitForOtaServiceState
        ${If} ${Errors}
            DetailPrint "未确认原服务已恢复运行，请用管理员权限在 Windows 服务中检查并启动 ${PRODUCT_SERVICE_NAME}。"
        ${Else}
            DetailPrint "已确认原服务恢复至 SERVICE_RUNNING。"
        ${EndIf}
    ${EndIf}
    DetailPrint "原有界面或服务未在时限内停止，升级未覆盖程序。"
    StrCpy $InstallFailureCode 44
    Abort
failed_unlock_payload:
    !if "${TARGET_ARCH}" == "x64"
        ${EnableX64FSRedirection}
        SetRegView 32
    !endif
failed_payload:
    DetailPrint "必需文件写入失败，升级未登记。释放占用后重新运行安装包修复。"
    SetErrorLevel $InstallFailureCode
    Abort
main_done:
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

    ; LogonUI loads this DLL as SYSTEM. Always use the native, protected
    ; system directory even when the user chooses a custom application folder.
    !if "${TARGET_ARCH}" == "x64"
        SetRegView 64
        ${DisableX64FSRedirection}
    !else
        ${IfNot} ${RunningX64}
    !endif
        DeleteRegKey HKLM "${UNLOCK_PROVIDER}"
        DeleteRegKey HKLM "${UNLOCK_COM}"
        Delete /REBOOTOK "$SYSDIR\crossdesk_unlock.dll"
    !if "${TARGET_ARCH}" == "x64"
        ${EnableX64FSRedirection}
        SetRegView 32
    !else
        ${EndIf}
    !endif

    Call un.UnregisterInstalledService
    ${If} $PurgeLocalData == ${BST_CHECKED}
        ClearErrors
        ExecWait '"$INSTDIR\CrossDesk.exe" --purge-local-data' $0
        ${If} ${Errors}
        ${OrIf} $0 != 0
            MessageBox MB_ICONSTOP|MB_OK "未能清除全部 CrossDesk 数据。请关闭占用这些文件的程序，然后重新运行卸载。" /SD IDOK
            SetErrorLevel 1
            Quit
        ${EndIf}
    ${EndIf}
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
    SetShellVarContext all
    Delete "$SMPROGRAMS\${REPAIR_SHORTCUT}"
    SetShellVarContext current

    ; Delete registry uninstall entry
    DeleteRegKey HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}"

    ; Delete remembered install dir
    DeleteRegKey HKCU "Software\${PRODUCT_NAME}"
SectionEnd

; ------ Functions ------
!macro PrepareDriver name argument
    DetailPrint "正在准备 ${name}"
    ClearErrors
    ExecWait '"$INSTDIR\CrossDesk.exe" ${argument}' $0
    ${If} ${Errors}
        StrCpy $0 1603
    ${EndIf}
    ${If} $0 = 3010
        DetailPrint "${name} 驱动已安装，等待 Windows 完成设备初始化（3010）。"
        ${If} $DriverSetupResult = 0
            StrCpy $DriverSetupResult 3010
        ${EndIf}
    ${ElseIf} $0 = 3017
        ${If} $DriverSetupResult != 1603
            StrCpy $DriverSetupResult 3017
        ${EndIf}
        DetailPrint "${name} 旧驱动尚未完成卸载，本次已暂缓安装（3017）。"
    ${ElseIf} $0 != 0
        StrCpy $DriverSetupResult 1603
        DetailPrint "${name} 驱动准备失败，错误码 $0。"
        MessageBox MB_ICONEXCLAMATION|MB_OK "${name} 驱动准备失败（错误码 $0）。CrossDesk 将继续安装。可以重新运行安装包重试。" /SD IDOK
    ${Else}
        DetailPrint "${name} 驱动已安装。"
    ${EndIf}
!macroend

Function PrepareBundledDrivers
    StrCpy $DriverSetupResult 0
    !insertmacro PrepareDriver "Amyuni 虚拟显示" "--install-display-driver"
    !insertmacro PrepareDriver "VB-CABLE" "--install-audio-driver"
FunctionEnd

Function .onInstSuccess
    ; Released CrossDesk updaters require zero after a successful app upgrade.
    ${If} $OtaMode = 1
    ${AndIf} $UnattendedBeforeInstall = 1
        ; 沿用安装器的管理员上下文，避免再次弹出 UAC。
        ClearErrors
        Exec '"$INSTDIR\CrossDesk.exe"'
        IfErrors 0 +3
        DetailPrint "覆盖验证已通过，但界面启动失败，请手动启动 CrossDesk。"
        SetErrorLevel 46
    ${ElseIf} $UpdateMode = 0
        IfSilent 0 +2
        SetErrorLevel $DriverSetupResult
    ${EndIf}
FunctionEnd

Function un.DataPage
    !insertmacro MUI_HEADER_TEXT "卸载 CrossDesk" "默认保留本地数据，供重新安装时使用。"
    nsDialogs::Create 1018
    Pop $0
    ${If} $0 == error
        Abort
    ${EndIf}
    ${NSD_CreateCheckbox} 0 4u 100% 14u "同时删除 CrossDesk 本地数据"
    Pop $PurgeCheckbox
    ${NSD_CreateLabel} 12u 23u 94% 42u "删除本机设备 ID、保存的密码、可信设备、当前用户的设置和连接记录，以及应用和服务日志。删除后无法恢复。"
    Pop $0
    nsDialogs::Show
FunctionEnd

Function un.LeaveDataPage
    ${NSD_GetState} $PurgeCheckbox $PurgeLocalData
FunctionEnd

Function LaunchApp
    ${If} $UpdateMode = 1
        Return
    ${EndIf}
    Exec "$INSTDIR\CrossDesk.exe"
FunctionEnd

Function .onInstFailed
    SetErrorLevel $InstallFailureCode
FunctionEnd

Function ValidateOtaDirectory
    ; 只接受已经登记的目录；两个注册表视图若冲突则停止。
    ReadRegStr $1 HKLM "${UNINSTALL_REG_PATH}" "InstallLocation"
    StrCpy $2 ""
    ${If} ${RunningX64}
        SetRegView 64
        ReadRegStr $2 HKLM "${UNINSTALL_REG_PATH}" "InstallLocation"
        SetRegView 32
    ${EndIf}
    ${If} $1 == ""
        StrCpy $1 $2
    ${EndIf}
    ${If} $1 == ""
    ${OrIf} $1 != $INSTDIR
        Goto invalid_ota_directory
    ${EndIf}
    ${If} $2 != ""
    ${AndIf} $2 != $INSTDIR
        Goto invalid_ota_directory
    ${EndIf}
    IfFileExists "$INSTDIR\CrossDesk.exe" 0 invalid_ota_directory
    IfFileExists "$INSTDIR\crossdesk_service.exe" 0 invalid_ota_directory
    ReadRegStr $1 HKLM "SYSTEM\CurrentControlSet\Services\${PRODUCT_SERVICE_NAME}" "ImagePath"
    ${If} $1 != ""
    ${AndIf} $1 != '"$INSTDIR\crossdesk_service.exe" --service'
        Goto invalid_ota_directory
    ${EndIf}
    ClearErrors
    Return
invalid_ota_directory:
    SetErrors
FunctionEnd

Function WaitForOtaParent
    ${If} $OtaParent != ""
        System::Call 'kernel32::OpenProcess(i 0x00100000, i 0, i $OtaParent) p.r6 ?e'
        Pop $9
        ${If} $6 != 0
            System::Call 'kernel32::WaitForSingleObject(p r6, i 30000) i.r9'
            System::Call 'kernel32::CloseHandle(p r6)'
            StrCmp $9 0 ota_parent_ok ota_parent_error
        ${EndIf}
        ; ERROR_INVALID_PARAMETER 表示发起进程已经正常退出。
        StrCmp $9 87 ota_parent_ok ota_parent_error
    ${EndIf}
    ; 旧自用版不传 PID，只等待，不结束任何进程。
    StrCpy $5 120
ota_legacy_wait:
    nsProcess::_FindProcess "CrossDesk.exe"
    Pop $9
    StrCmp $9 603 ota_parent_ok
    Sleep 250
    IntOp $5 $5 - 1
    IntCmp $5 0 ota_parent_error ota_parent_error ota_legacy_wait
ota_parent_error:
    SetErrors
    Return
ota_parent_ok:
    ClearErrors
FunctionEnd

Function WaitForOtaServiceState
    System::Call 'advapi32::OpenSCManagerW(p 0, p 0, i 1) p.r6'
    StrCmp $6 0 ota_scm_failed
    System::Call 'advapi32::OpenServiceW(p r6, w "${PRODUCT_SERVICE_NAME}", i 4) p.r7 ?e'
    Pop $9
    StrCpy $4 0
    ${If} $7 = 0
        ${If} $9 = 1060
        ${AndIf} $OtaServiceState = 1
            StrCpy $4 1
        ${EndIf}
        Goto ota_scm_close
    ${EndIf}
    System::Alloc 28
    Pop $8
    StrCmp $8 0 ota_scm_close_service
    System::Call 'kernel32::GetTickCount() i.r5'
ota_scm_poll:
    System::Call 'advapi32::QueryServiceStatus(p r7, p r8) i.r9'
    StrCmp $9 0 ota_scm_free
    System::Call '*$8(i, i .r4)'
    StrCmp $4 $OtaServiceState ota_scm_free
    StrCmp $OtaServiceProbeOnly 1 ota_scm_free
    System::Call 'kernel32::GetTickCount() i.r9'
    IntOp $9 $9 - $5
    IntCmpU $9 30000 ota_scm_free 0 ota_scm_free
    Sleep 250
    Goto ota_scm_poll
ota_scm_free:
    System::Free $8
ota_scm_close_service:
    System::Call 'advapi32::CloseServiceHandle(p r7)'
ota_scm_close:
    System::Call 'advapi32::CloseServiceHandle(p r6)'
    StrCmp $4 $OtaServiceState ota_scm_ok
ota_scm_failed:
    SetErrors
    Return
ota_scm_ok:
    ClearErrors
FunctionEnd

Function StopInstalledService
    StrCmp $OtaMode 1 stop_with_sc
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
    ClearErrors
    ExecWait '"$SYSDIR\sc.exe" stop ${PRODUCT_SERVICE_NAME}' $0
    ${If} ${Errors}
        StrCpy $0 -1
    ${EndIf}
    ${If} $0 != 0
    ${AndIf} $0 != 1060
    ${AndIf} $0 != 1062
    ${AndIf} $0 != 1061
        MessageBox MB_ICONSTOP|MB_OK "Failed to stop the existing CrossDesk service. The installation will be aborted." /SD IDOK
        Abort
    ${EndIf}
    ${If} $OtaMode = 0
        Sleep 1500
    ${EndIf}
FunctionEnd

Function RegisterInstalledService
    IfFileExists "$INSTDIR\CrossDesk.exe" 0 missing_service_binary
    IfFileExists "$INSTDIR\crossdesk_service.exe" 0 missing_service_binary
    IfFileExists "$INSTDIR\crossdesk_session_helper.exe" 0 missing_service_binary

    DetailPrint "Registering CrossDesk service"
    ClearErrors
    ExecWait '"$INSTDIR\CrossDesk.exe" --service-install' $0
    ${If} ${Errors}
    ${OrIf} $0 != 0
        DetailPrint "Failed to register the CrossDesk service."
        ${If} $UnattendedBeforeInstall = 1
            Call FailUnattendedUpgrade
        ${EndIf}
        MessageBox MB_ICONSTOP|MB_OK "Failed to register the CrossDesk service. The installation will be aborted." /SD IDOK
        Abort
    ${EndIf}

    DetailPrint "CrossDesk service registered"
    Return

missing_service_binary:
    MessageBox MB_ICONSTOP|MB_OK "CrossDesk service files are missing from the installer package. The installation will be aborted." /SD IDOK
    Abort
FunctionEnd

Function FailUnattendedUpgrade
    DetailPrint "服务升级未完成。请从开始菜单打开“CrossDesk 服务修复”，或双击 $INSTDIR\${REPAIR_FILENAME}。"
    MessageBox MB_ICONSTOP|MB_OK "服务升级未完成。请从开始菜单打开“CrossDesk 服务修复”，并允许管理员授权。也可以双击以下文件：$\r$\n$INSTDIR\${REPAIR_FILENAME}" /SD IDOK
    StrCpy $InstallFailureCode 42
    SetErrorLevel 42
    Abort
FunctionEnd

Function VerifyUnattendedUpgrade
    ; Migration can enable a legacy installation. An existing opt-in must also
    ; be verified if the migration unexpectedly lost that preference.
    ${If} ${RunningX64}
        SetRegView 64
    ${EndIf}
    ReadRegDWORD $1 HKLM "Software\CrossDesk\Unattended" "Enabled"
    SetRegView 32
    ${If} $1 = 1
    ${OrIf} $UnattendedBeforeInstall = 1
        ClearErrors
        ExecWait '"$INSTDIR\CrossDesk.exe" --service-start' $0
        ${IfNot} ${Errors}
        ${AndIf} $0 = 0
            ${If} $OtaMode = 1
                StrCpy $OtaServiceState 4
                Call WaitForOtaServiceState
                IfErrors 0 +2
                Call FailUnattendedUpgrade
            ${EndIf}
            nsExec::ExecToLog '"$INSTDIR\crossdesk_service.exe" --verify-upgrade "${SERVICE_BUILD_ID}"'
            Pop $0
            StrCmp $0 "0" verified_upgrade
        ${EndIf}
        Call FailUnattendedUpgrade
    ${EndIf}
verified_upgrade:
FunctionEnd

Function un.UnregisterInstalledService
    ; Also disarm unattended startup when removal must fall back to sc.exe.
    ${If} ${RunningX64}
        SetRegView 64
    ${EndIf}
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

; The installer or first headless session records HKLM\SOFTWARE\CrossDesk\
; UsbmmiddDriverInstalled in the 64-bit registry view. Only a driver CrossDesk
; installed is removed here; one set up by the user for other software stays.
; The native driver installer resolves usbmmIdd.dll relative to the working
; directory, so run it from the driver folder. Failures are logged, not fatal:
; the driver can still be removed from Device Manager.
Function un.RemoveUsbmmiddDriver
    ${If} ${RunningX64}
        StrCpy $3 "$INSTDIR\usbmmidd_v2\deviceinstaller64.exe"
        SetRegView 64
    ${Else}
        StrCpy $3 "$INSTDIR\usbmmidd_v2\deviceinstaller.exe"
    ${EndIf}
    ClearErrors
    ReadRegDWORD $0 HKLM "Software\${PRODUCT_NAME}" "UsbmmiddDriverInstalled"
    ${If} ${Errors}
        Goto done
    ${EndIf}

    ; 1 = installed by CrossDesk, 2 = removal attempted or pending.
    ; A device with the same hardware ID may have been installed since the
    ; last uninstall. A pending marker permits only a read-only query.
    ${If} $0 == 1
        ; Record the attempt first so interruption cannot authorize another removal.
        ClearErrors
        WriteRegDWORD HKLM "Software\${PRODUCT_NAME}" "UsbmmiddDriverInstalled" 2
        ${If} ${Errors}
            DetailPrint "Could not record pending usbmmidd removal; leaving the driver untouched"
            Goto done
        ${EndIf}
    ${ElseIf} $0 != 2
        Goto done
    ${EndIf}

    IfFileExists "$3" 0 done
    SetOutPath "$INSTDIR\usbmmidd_v2"
    ${If} $0 == 2
        Goto confirm_absence
    ${EndIf}

    DetailPrint "Removing the usbmmidd virtual display driver installed by CrossDesk"
    ; Unplug every virtual monitor first (the driver allows up to four).
    StrCpy $1 0
unplug_loop:
    nsExec::ExecToLog '"$3" enableidd 0'
    Pop $2
    IntOp $1 $1 + 1
    ${If} $2 = 0
    ${AndIf} $1 < 4
        Goto unplug_loop
    ${EndIf}
    nsExec::ExecToLog '"$3" stop usbmmidd'
    Pop $2
    nsExec::ExecToLog '"$3" remove usbmmidd'
    Pop $2
    ${If} $2 = 1
        DetailPrint "usbmmidd driver removal requires a restart; keeping its installation marker"
        Goto leave_driver_dir
    ${ElseIf} $2 != 0
        DetailPrint "usbmmidd driver removal returned $2; keeping its installation marker. Remove 'USB Mobile Monitor Virtual Display' from Device Manager if it remains"
        Goto leave_driver_dir
    ${EndIf}

confirm_absence:
    ; DevCon may return zero even when a per-device removal failed. Check all
    ; devices (including non-present ones) and require the bundled tool's exact
    ; absence message; errors, unknown or truncated output must keep ownership.
    nsExec::ExecToStack '"$3" findall usbmmidd'
    Pop $2
    Pop $4
    ${If} $2 != 0
    ${OrIf} $4 S!= "No matching devices found.$\r$\n"
        DetailPrint "Could not confirm usbmmidd removal (query returned $2); keeping its installation marker"
        DetailPrint "$4"
        Goto leave_driver_dir
    ${EndIf}

    DeleteRegValue HKLM "Software\${PRODUCT_NAME}" "UsbmmiddDriverInstalled"
    DeleteRegKey /ifempty HKLM "Software\${PRODUCT_NAME}"

leave_driver_dir:
    SetOutPath "$TEMP"
done:
    SetRegView 32
FunctionEnd
