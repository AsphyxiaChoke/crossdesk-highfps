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

Unicode true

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
Var DriverName

; Installer icon path
!define MUI_ICON "${__FILEDIR__}\..\..\resources\windows\crossdesk.ico"

; Compression settings
SetCompressor /FINAL lzma

; Request admin privileges (needed to write HKLM)
RequestExecutionLevel admin
AllowSkipFiles off

; ------ MUI Modern UI Definition ------
!include "MUI2.nsh"
!include "nsDialogs.nsh"
!define MUI_ABORTWARNING
!define MUI_WELCOMEPAGE_TITLE_3LINES
!define MUI_WELCOMEPAGE_TEXT "$(WelcomeDrivers)"
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES

; Add run-after-install option
!define MUI_FINISHPAGE_RUN
!define MUI_FINISHPAGE_TITLE_3LINES
!define MUI_FINISHPAGE_RUN_FUNCTION LaunchApp
!define MUI_FINISHPAGE_NOREBOOTSUPPORT

!insertmacro MUI_PAGE_FINISH
UninstPage custom un.DataPage un.LeaveDataPage
!insertmacro MUI_UNPAGE_INSTFILES
!include "installer_languages.nsh"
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
Var ServiceFailure
Var InstallFailureCode
Var PurgeCheckbox
Var PurgeLocalData

; NSIS matches the UI language before .onInit. The primary language alone
; cannot distinguish Hong Kong and Macao from other Chinese variants.
!macro SelectChineseVariant
    ${If} $LANGUAGE = ${LANG_SIMPCHINESE}
    ${OrIf} $LANGUAGE = ${LANG_TRADCHINESE}
        System::Call 'kernel32::GetUserDefaultUILanguage() i .r0'
        ${If} $0 = 0x0c04 ; zh-HK
        ${OrIf} $0 = 0x1404 ; zh-MO
        ${OrIf} $0 = ${LANG_TRADCHINESE}
            StrCpy $LANGUAGE ${LANG_TRADCHINESE}
        ${Else}
            StrCpy $LANGUAGE ${LANG_SIMPCHINESE}
        ${EndIf}
    ${EndIf}
!macroend

Function un.onInit
    !insertmacro SelectChineseVariant
FunctionEnd

Function .onInit
    !insertmacro SelectChineseVariant
    StrCpy $InstallFailureCode 1
    ${IfNot} ${AtLeastWin10}
        MessageBox MB_ICONSTOP|MB_OK "$(WindowsVersion)" /SD IDOK
        SetErrorLevel 1
        Abort
    ${EndIf}
    !if "${TARGET_ARCH}" == "x64"
        ${IfNot} ${RunningX64}
            MessageBox MB_ICONSTOP|MB_OK "$(UseX86)" /SD IDOK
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
    StrCpy $InstallFailureCode 43
    SetErrorLevel 43
    Abort
FunctionEnd

Name "${PRODUCT_NAME} ${PRODUCT_VERSION}"
OutFile "${PACKAGE_OUTPUT}"
VIProductVersion "${PRODUCT_VERSION_NUMERIC}"
VIAddVersionKey /LANG=${LANG_ENGLISH} "CompanyName" "CrossDesk"
VIAddVersionKey /LANG=${LANG_ENGLISH} "FileDescription" "CrossDesk Installer"
VIAddVersionKey /LANG=${LANG_ENGLISH} "FileVersion" "${PRODUCT_VERSION}"
VIAddVersionKey /LANG=${LANG_ENGLISH} "LegalCopyright" "Copyright (C) CrossDesk contributors"
VIAddVersionKey /LANG=${LANG_ENGLISH} "OriginalFilename" "crossdesk-win-${TARGET_ARCH}-${PACKAGE_TAG}.exe"
VIAddVersionKey /LANG=${LANG_ENGLISH} "ProductName" "${PRODUCT_NAME}"
VIAddVersionKey /LANG=${LANG_ENGLISH} "ProductVersion" "${PRODUCT_VERSION}"
VIAddVersionKey /LANG=${LANG_ENGLISH} "SpecialBuild" "${BUILD_ID}"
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
        MessageBox MB_ICONQUESTION|MB_YESNO "$(CloseToInstall)" IDYES closeApp IDNO cancelInstall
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
    MessageBox MB_ICONEXCLAMATION|MB_OK "$(MUI_TEXT_ABORT_TITLE)"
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
        StrCpy $OtaServiceState 4
        StrCpy $OtaServiceProbeOnly 1
        Call WaitForOtaServiceState
        ${IfNot} ${Errors}
            StrCpy $RestoreLegacyService 1
        ${EndIf}
        StrCpy $OtaServiceProbeOnly 0
    ${EndIf}
    ClearErrors
    Call StopInstalledService
    ${If} $OtaMode = 1
        IfErrors cancel_ota
        StrCpy $OtaServiceState 1
        Call WaitForOtaServiceState
        IfErrors cancel_ota
        ; 即使已等到发起端退出，仍须确认同目录的其他实例也已结束。
        StrCpy $OtaParent ""
        Call WaitForOtaParent
        IfErrors cancel_ota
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
    !insertmacro RemoveRepairShortcuts
    CreateShortCut "$SMPROGRAMS\$(RepairShortcut).lnk" "$INSTDIR\${REPAIR_FILENAME}" "" "$INSTDIR\CrossDesk.exe"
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
    StrCpy $InstallFailureCode 1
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
        DetailPrint "$(RetryAutostart)"
        IfSilent +2
        MessageBox MB_ICONEXCLAMATION|MB_OK "$(RetryAutostart)"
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
    SetErrorLevel 44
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
        MessageBox MB_ICONQUESTION|MB_YESNO "$(CloseToUninstall)" IDYES closeApp IDNO cancelUninstall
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
    MessageBox MB_ICONEXCLAMATION|MB_OK "$(MUI_UNTEXT_ABORT_TITLE)"
    Abort

uninstallApp:
    ClearErrors
    ExecWait '"$INSTDIR\CrossDesk.exe" --autostart-uninstall' $0
    ${If} ${Errors}
    ${OrIf} $0 != 0
        MessageBox MB_ICONEXCLAMATION|MB_OK "$(RemoveAutostartFailed)"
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
            MessageBox MB_ICONSTOP|MB_OK "$(PurgeFailed)" /SD IDOK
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
    !insertmacro RemoveRepairShortcuts
    SetShellVarContext current

    ; Delete registry uninstall entry
    DeleteRegKey HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}"

    ; Delete remembered install dir
    DeleteRegKey HKCU "Software\${PRODUCT_NAME}"
SectionEnd

; ------ Functions ------
!macro PrepareDriver name argument
    StrCpy $DriverName "${name}"
    DetailPrint "$(PrepareDriver)"
    ClearErrors
    ExecWait '"$INSTDIR\CrossDesk.exe" ${argument}' $0
    ${If} ${Errors}
        StrCpy $0 1603
    ${EndIf}
    ${If} $0 = 3010
        DetailPrint "$(DriverPending)"
        ${If} $DriverSetupResult = 0
            StrCpy $DriverSetupResult 3010
        ${EndIf}
    ${ElseIf} $0 = 3017
        ${If} $DriverSetupResult != 1603
            StrCpy $DriverSetupResult 3017
        ${EndIf}
        DetailPrint "$(DriverDeferred)"
    ${ElseIf} $0 != 0
        StrCpy $DriverSetupResult 1603
        DetailPrint "$(DriverFailed)"
        MessageBox MB_ICONEXCLAMATION|MB_OK "$(DriverFailed)$\r$\n$(DriverRetry)" /SD IDOK
    ${Else}
        DetailPrint "$(DriverInstalled)"
    ${EndIf}
!macroend

Function PrepareBundledDrivers
    StrCpy $DriverSetupResult 0
    !insertmacro PrepareDriver "Amyuni usbmmidd" "--install-display-driver"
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
    !insertmacro MUI_HEADER_TEXT "$(^UninstallCaption)" "$(KeepData)"
    nsDialogs::Create 1018
    Pop $0
    ${If} $0 == error
        Abort
    ${EndIf}
    nsDialogs::SetRTL $(^RTL)
    ${NSD_CreateCheckbox} 0 4u 100% 18u "$(PurgeData)"
    Pop $PurgeCheckbox
    ${NSD_CreateLabel} 12u 27u 94% 90u "$(PurgeWarning)"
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

Function CheckOtaProcess
    ; 与上游一致：忽略已退出的进程和打不开的零线程旧条目，查询失败按占用处理。
    ; 安装器是 32 位 Unicode，PROCESSENTRY32W 由 9 个 DWORD 和 260 个 WCHAR 组成。
    StrCpy $9 1
    System::Call 'kernel32::CreateToolhelp32Snapshot(i 2, i 0) p.r6'
    StrCmp $6 -1 ota_check_done
    System::Alloc 556
    Pop $7
    StrCmp $7 0 ota_check_close
    System::Call '*$7(i 556)'
    System::Call 'kernel32::Process32FirstW(p r6, p r7) i.r8'
    StrCmp $8 0 ota_check_free
  ota_check_entry:
    System::Call '*$7(i, i, i .r0, i, i, i .r1, i, i, i, &w260 .r2)'
    StrCmp $2 "CrossDesk.exe" 0 ota_check_next
    System::Call 'kernel32::OpenProcess(i 0x00101000, i 0, i r0) p.r3'
    ${If} $3 = 0
        StrCmp $1 0 ota_check_next ota_check_free
    ${EndIf}
    System::Call 'kernel32::WaitForSingleObject(p r3, i 0) i.r4'
    ${If} $4 != 0
        System::Call 'kernel32::QueryFullProcessImageNameW(p r3, i 0, w .r2, *i ${NSIS_MAX_STRLEN}) i.r8'
        System::Call 'kernel32::CloseHandle(p r3)'
        StrCmp $8 0 ota_check_free
        StrCmp $2 "$INSTDIR\CrossDesk.exe" ota_check_free
    ${Else}
        System::Call 'kernel32::CloseHandle(p r3)'
    ${EndIf}
  ota_check_next:
    System::Call 'kernel32::Process32NextW(p r6, p r7) i.r8 ?e'
    Pop $4
    StrCmp $8 0 0 ota_check_entry
    ; ERROR_NO_MORE_FILES 表示已经核完列表。
    StrCmp $4 18 0 ota_check_free
    StrCpy $9 0
  ota_check_free:
    System::Free $7
  ota_check_close:
    System::Call 'kernel32::CloseHandle(p r6)'
  ota_check_done:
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
    ; 停服后检查安装目录内的所有实例，只等待，不结束任何进程。
    StrCpy $5 120
ota_legacy_wait:
    Call CheckOtaProcess
    StrCmp $9 0 ota_parent_ok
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

    DetailPrint "$(StopService)"
    ClearErrors
    ExecWait '"$INSTDIR\CrossDesk.exe" --service-stop' $0
    ${IfNot} ${Errors}
    ${AndIf} $0 = 0
        Return
    ${EndIf}

stop_with_sc:
    DetailPrint "$(StopService) (SCM)"
    ClearErrors
    ExecWait '"$SYSDIR\sc.exe" stop ${PRODUCT_SERVICE_NAME}' $0
    ${If} ${Errors}
        StrCpy $0 -1
    ${EndIf}
    ${If} $0 != 0
    ${AndIf} $0 != 1060
    ${AndIf} $0 != 1062
    ${AndIf} $0 != 1061
        ${If} $OtaMode = 1
            SetErrors
            Return
        ${EndIf}
        MessageBox MB_ICONSTOP|MB_OK "$(StopFailed)$\r$\n$(MUI_TEXT_ABORT_TITLE)" /SD IDOK
        Abort
    ${EndIf}
    ${If} $OtaMode = 0
        Sleep 1500
    ${EndIf}
    ClearErrors
FunctionEnd

Function RegisterInstalledService
    IfFileExists "$INSTDIR\CrossDesk.exe" 0 missing_service_binary
    IfFileExists "$INSTDIR\crossdesk_service.exe" 0 missing_service_binary
    IfFileExists "$INSTDIR\crossdesk_session_helper.exe" 0 missing_service_binary

    ; Register without loading the GUI and media runtime. Keep the command's
    ; output in the installer details even if it cannot open the user log.
    DetailPrint "$(RegisterService)"
    nsExec::ExecToLog '"$INSTDIR\crossdesk_service.exe" --install'
    Pop $0
    StrCmp $0 "0" registered
    ${If} $0 == "error"
        StrCpy $ServiceFailure "$(ServiceLaunchFailed)"
    ${Else}
        StrCpy $ServiceFailure "$(RegistrationFailed)$\r$\n$LOCALAPPDATA\CrossDesk\logs\crossdesk-service-cli.log"
    ${EndIf}
    DetailPrint "$ServiceFailure"
    ${If} $UnattendedBeforeInstall = 1
        Call FailUnattendedUpgrade
    ${EndIf}
    MessageBox MB_ICONSTOP|MB_OK "$ServiceFailure$\r$\n$(MUI_TEXT_ABORT_TITLE)" /SD IDOK
    Abort

registered:
    DetailPrint "$(ServiceRegistered)"
    Return

missing_service_binary:
    MessageBox MB_ICONSTOP|MB_OK "$(NoServiceFiles)$\r$\n$(MUI_TEXT_ABORT_TITLE)" /SD IDOK
    Abort
FunctionEnd

Function FailUnattendedUpgrade
    DetailPrint "$(UpgradeIncomplete)$\r$\n$(RepairHint)$\r$\n$INSTDIR\${REPAIR_FILENAME}"
    MessageBox MB_ICONSTOP|MB_OK "$ServiceFailure$\r$\n$(RepairHint)$\r$\n$INSTDIR\${REPAIR_FILENAME}" /SD IDOK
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
                ${If} ${Errors}
                    StrCpy $ServiceFailure "$(UpgradeIncomplete)"
                    Call FailUnattendedUpgrade
                ${EndIf}
            ${EndIf}
            nsExec::ExecToLog '"$INSTDIR\crossdesk_service.exe" --verify-upgrade "${SERVICE_BUILD_ID}"'
            Pop $0
            StrCmp $0 "0" verified_upgrade
        ${EndIf}
        StrCpy $ServiceFailure "$(UpgradeIncomplete)"
        Call FailUnattendedUpgrade
    ${ElseIf} $RestoreLegacyService = 1
        ; 手动服务只恢复原运行状态，不能借升级打开无人值守。
        nsExec::ExecToLog '"$INSTDIR\crossdesk_service.exe" --start'
        Pop $0
        ${If} $0 == "0"
            StrCpy $OtaServiceState 4
            Call WaitForOtaServiceState
            ${IfNot} ${Errors}
                nsExec::ExecToLog '"$INSTDIR\crossdesk_service.exe" --verify-repair "${SERVICE_BUILD_ID}"'
                Pop $0
                StrCmp $0 "0" verified_upgrade
            ${EndIf}
        ${EndIf}
        StrCpy $ServiceFailure "$(UpgradeIncomplete)"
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

    DetailPrint "$(StopService)"
    ExecWait '"$INSTDIR\CrossDesk.exe" --service-stop' $0
    ${If} $0 = 0
        DetailPrint "$(RemoveService)"
        ExecWait '"$INSTDIR\CrossDesk.exe" --service-uninstall' $0
        ${If} $0 = 0
            Return
        ${EndIf}
    ${EndIf}

unregister_with_sc:
    DetailPrint "$(RemoveService) (SCM)"
    ExecWait '"$SYSDIR\sc.exe" stop ${PRODUCT_SERVICE_NAME}' $0
    ${If} $0 != 0
    ${AndIf} $0 != 1060
    ${AndIf} $0 != 1062
        MessageBox MB_ICONSTOP|MB_OK "$(StopFailed)$\r$\n$(MUI_UNTEXT_ABORT_TITLE)"
        Abort
    ${EndIf}
    Sleep 1500

    ExecWait '"$SYSDIR\sc.exe" delete ${PRODUCT_SERVICE_NAME}' $0
    ${If} $0 != 0
    ${AndIf} $0 != 1060
        MessageBox MB_ICONSTOP|MB_OK "$(RemoveFailed)$\r$\n$(MUI_UNTEXT_ABORT_TITLE)"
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
            DetailPrint "$(DriverMarkerFailed)"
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

    DetailPrint "$(RemoveDriver)"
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
        DetailPrint "$(RestartToRemove)"
        Goto leave_driver_dir
    ${ElseIf} $2 != 0
        DetailPrint "$(DriverRemovalFailed)"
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
        DetailPrint "$(DriverRemovalUnknown)"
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
