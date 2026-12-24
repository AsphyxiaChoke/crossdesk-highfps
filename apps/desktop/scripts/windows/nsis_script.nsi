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
Var OtaOriginalStartType
Var UnlockStaged
Var UnlockBackup
Var UnlockInstalled
Var OtaRollbackFailed
Var RestoreLegacyService
Var ServiceWasRunning
Var DriverSetupResult
Var UnattendedBeforeInstall
Var ServiceFailure
Var InstallFailureCode
Var TxReady
Var TxCommit
Var TxRollback
Var TxDone
Var TxFailed
Var TxVerified
Var TxParent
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

; Keep a single installer or uninstaller in the file replacement and service
; registration steps. Windows releases this handle when the process exits.
!macro LockInstallation
    System::Call 'kernel32::CreateMutexW(p 0, i 0, w "Global\CrossDeskInstaller") p .r0 ?e'
    Pop $1
    ${If} $0 = 0
    ${OrIf} $1 = 183
        MessageBox MB_ICONSTOP|MB_OK "$(InstallFilesFailed)" /SD IDOK
        StrCpy $InstallFailureCode 43
        SetErrorLevel 43
        Abort
    ${EndIf}
!macroend

!macro StageAppFile Folder Name
    SetOutPath "$PLUGINSDIR\payload${Folder}"
    IfErrors failed_payload
    File "/oname=${Name}" "${APP_BUILD_DIR}${Folder}\${Name}"
    IfErrors failed_payload
!macroend

; 只在本机系统目录内暂存及备份解锁 DLL，应用目录完全由文件助手管理。
Function ReplaceUnlock
    StrCpy $0 "$SYSDIR\crossdesk_unlock.dll"
    ClearErrors
    GetTempFileName $UnlockStaged "$SYSDIR"
    IfErrors unlock_failed
    System::Call 'kernel32::CopyFileW(w "$PLUGINSDIR\crossdesk_unlock.dll", w "$UnlockStaged", i 0) i.r2'
    StrCmp $2 0 unlock_failed
    System::Call 'kernel32::GetFileAttributesW(w r0) i.r2 ?e'
    Pop $3
    ${If} $2 = -1
        StrCmp $3 2 0 unlock_failed
    ${Else}
        IntOp $2 $2 & 0x410
        StrCmp $2 0 0 unlock_failed
        System::Call 'kernel32::CreateFileW(w r0, i 0x40010000, i 0, p 0, i 3, i 0x00200000, p 0) p.r2'
        StrCmp $2 -1 unlock_failed
        System::Call 'kernel32::CloseHandle(p r2)'
        ClearErrors
        GetTempFileName $1 "$SYSDIR"
        IfErrors unlock_failed
        System::Call 'kernel32::MoveFileExW(w r0, w r1, i 1) i.r2'
        ${If} $2 = 0
            Delete "$1"
            Goto unlock_failed
        ${EndIf}
        StrCpy $UnlockBackup $1
    ${EndIf}
    System::Call 'kernel32::MoveFileW(w "$UnlockStaged", w r0) i.r2'
    StrCmp $2 0 unlock_failed
    StrCpy $UnlockInstalled 1
    StrCpy $UnlockStaged ""
    ClearErrors
    Return
unlock_failed:
    SetErrors
FunctionEnd

Function RestoreUnlock
    StrCpy $0 "$SYSDIR\crossdesk_unlock.dll"
    ${If} $UnlockStaged != ""
        Delete "$UnlockStaged"
    ${EndIf}
    ${If} $UnlockBackup != ""
        System::Call 'kernel32::MoveFileExW(w "$UnlockBackup", w r0, i 1) i.r2'
        ${If} $2 = 0
            DetailPrint "无法恢复 $0，保留备份 $UnlockBackup"
            StrCpy $OtaRollbackFailed 1
        ${EndIf}
    ${ElseIf} $UnlockInstalled = 1
        ClearErrors
        Delete "$0"
        ${If} ${Errors}
            StrCpy $OtaRollbackFailed 1
        ${EndIf}
    ${EndIf}
FunctionEnd

!macro MakeTransactionEvent var
    System::Call 'kernel32::CreateEventW(p 0, i 1, i 0, p 0) p.s'
    Pop ${var}
    StrCmp ${var} 0 failed_payload
!macroend

Function RollbackTransaction
    System::Call 'kernel32::SetEvent(p $TxRollback)'
    System::Call '* (p $TxDone, p $TxFailed) p.r4'
    System::Call 'kernel32::WaitForMultipleObjects(i 2, p r4, i 0, i 30000) i.r5'
    System::Free $4
    ${If} $5 != 0
        StrCpy $OtaRollbackFailed 1
    ${EndIf}
FunctionEnd

Section "MainSection"
    SetAutoClose true
    StrCpy $TxVerified 0
    !insertmacro LockInstallation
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
    StrCpy $RestoreLegacyService 0
    StrCpy $OtaRollbackFailed 0
    StrCpy $UnlockBackup ""
    StrCpy $UnlockStaged ""
    StrCpy $UnlockInstalled 0
    StrCpy $InstallFailureCode 43
    ${If} $OtaMode = 1
        StrCpy $InstallFailureCode 45
    ${EndIf}
    ClearErrors
    InitPluginsDir
    SetOutPath "$PLUGINSDIR"
    SetOverwrite try
    AllowSkipFiles off
    File "${APP_BUILD_DIR}\crossdesk_install_files.exe"
    File "${APP_BUILD_DIR}\crossdesk_unlock.dll"
    IfErrors failed_payload
    !include "${OTA_FILE_LIST}"
    SetOutPath "$PLUGINSDIR\payload"
    File "/oname=${REPAIR_FILENAME}" "${REPAIR_SCRIPT}"
    WriteUninstaller "$PLUGINSDIR\payload\uninstall.exe"
    IfErrors failed_payload
    SetOutPath "$PLUGINSDIR"
    CreateDirectory "$INSTDIR"
    IfErrors failed_payload
    SetOverwrite on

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
    ${If} $UpdateMode = 0
        Call RememberRunningService
    ${EndIf}
    ${If} $OtaMode = 1
        StrCpy $OtaServiceProbeOnly 1
        Call WaitForOtaServiceState
        IfErrors cancel_ota
        StrCpy $OtaServiceProbeOnly 0
        ${If} $4 = 4
            ; 禁用前已在运行的服务一旦停止就无法原样启动。
            StrCmp $OtaOriginalStartType "4" cancel_ota
            StrCpy $RestoreLegacyService 1
        ${EndIf}
    ${EndIf}
    ClearErrors
    Call StopInstalledService
    ${If} $OtaMode = 1
        IfErrors cancel_ota
        StrCpy $OtaServiceState 1
        Call WaitForOtaServiceState
        IfErrors cancel_ota
        ${If} $OtaAdmissionHandle != 0
            System::Call 'kernel32::WaitForSingleObject(p $OtaAdmissionHandle, i 0) i.r9'
            StrCmp $9 0 0 cancel_ota
        ${EndIf}
        ; 即使已等到发起端退出，仍须确认同目录的其他实例也已结束。
        StrCpy $OtaParent ""
        Call WaitForOtaParent
        IfErrors cancel_ota
    ${EndIf}

    !if "${TARGET_ARCH}" == "x64"
        ${DisableX64FSRedirection}
        Call ReplaceUnlock
        ${EnableX64FSRedirection}
        StrCmp $UnlockInstalled 1 0 failed_payload
    !else
        ${IfNot} ${RunningX64}
            Call ReplaceUnlock
            IfErrors failed_payload
        ${EndIf}
    !endif
    ClearErrors
    System::Call 'kernel32::GetCurrentProcessId() i.s'
    Pop $TxParent
    !insertmacro MakeTransactionEvent $TxReady
    !insertmacro MakeTransactionEvent $TxCommit
    !insertmacro MakeTransactionEvent $TxRollback
    !insertmacro MakeTransactionEvent $TxDone
    !insertmacro MakeTransactionEvent $TxFailed
    ClearErrors
    Exec '"$PLUGINSDIR\crossdesk_install_files.exe" "$INSTDIR\." $TxParent $TxReady $TxCommit $TxRollback $TxDone $TxFailed'
    IfErrors failed_payload
    System::Call '* (p $TxReady, p $TxDone, p $TxFailed) p.r4'
    System::Call 'kernel32::WaitForMultipleObjects(i 3, p r4, i 0, i 90000) i.r5'
    System::Free $4
    StrCmp $5 0 files_installed
    StrCmp $5 1 failed_payload
    Call RollbackTransaction
    Goto failed_payload

files_installed:
    !if "${TARGET_ARCH}" == "x64"
        SetRegView 64
        ${DisableX64FSRedirection}
    !else
        ${IfNot} ${RunningX64}
    !endif
        ClearErrors
        WriteRegStr HKLM "${UNLOCK_COM}\InprocServer32" "" "$SYSDIR\crossdesk_unlock.dll"
        WriteRegStr HKLM "${UNLOCK_COM}\InprocServer32" "ThreadingModel" "Apartment"
        WriteRegStr HKLM "${UNLOCK_PROVIDER}" "" "CrossDesk"
        IfErrors 0 +2
        StrCpy $OtaRollbackFailed 2
    !if "${TARGET_ARCH}" == "x64"
        ${EnableX64FSRedirection}
        SetRegView 32
    !else
        ${EndIf}
    !endif
    SetOutPath "$INSTDIR"
    StrCmp $OtaRollbackFailed 2 rollback_registration
    ClearErrors
    StrCpy $InstallFailureCode 1
    SetErrorLevel 0

    ${If} $OtaMode = 0
        Call PrepareBundledDrivers
    ${EndIf}
    Call RegisterInstalledService
    IfErrors rollback_registration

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

    ClearErrors
    ; Write uninstall information

    WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}" "DisplayName" "${PRODUCT_NAME}"
    WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}" "UninstallString" "$INSTDIR\uninstall.exe"
    WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}" "DisplayVersion" "${PRODUCT_VERSION}"
    WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}" "InstallLocation" "$INSTDIR"
    WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}" "Publisher" "${PRODUCT_PUBLISHER}"
    WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}" "DisplayIcon" "$INSTDIR\CrossDesk.exe"
    WriteRegDWORD HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}" "NoModify" 1
    WriteRegDWORD HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}" "NoRepair" 1
    WriteRegStr HKCU "Software\${PRODUCT_NAME}" "InstallDir" "$INSTDIR"
    IfErrors rollback_registration
    Call VerifyUnattendedUpgrade
    IfErrors rollback_registration
    System::Call 'kernel32::SetEvent(p $TxCommit) i.r0'
    StrCmp $0 0 rollback_registration
    System::Call 'kernel32::WaitForSingleObject(p $TxDone, i 30000) i.r0'
    ${If} $0 != 0
        StrCpy $InstallFailureCode 42
        Goto abort_install
    ${EndIf}
    StrCpy $TxVerified 1
    ${If} $UnlockBackup != ""
        !if "${TARGET_ARCH}" == "x64"
            ${DisableX64FSRedirection}
        !endif
        Delete "$UnlockBackup"
        !if "${TARGET_ARCH}" == "x64"
            ${EnableX64FSRedirection}
        !endif
    ${EndIf}
    Delete "$INSTDIR\crossdesk_updater.exe"
    SetShellVarContext all
    !insertmacro RemoveRepairShortcuts
    CreateShortCut "$SMPROGRAMS\$(RepairShortcut).lnk" "$INSTDIR\${REPAIR_FILENAME}" "" "$INSTDIR\CrossDesk.exe"
    SetShellVarContext current
    DeleteRegValue HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}" "URLInfoAbout"
    DeleteRegValue HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}" "URLUpdateInfo"
    DeleteRegValue HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}" "HelpLink"
    ClearErrors
    Goto main_done
rollback_registration:
    StrCpy $InstallFailureCode 42
    StrCpy $OtaRollbackFailed 0
    Call RollbackTransaction
    Goto failed_payload
cancel_ota:
    StrCpy $InstallFailureCode 44
    DetailPrint "无法确认服务状态或程序仍在使用，升级未覆盖程序。"
    Goto restore_ota_service
failed_payload:
    !if "${TARGET_ARCH}" == "x64"
        ${DisableX64FSRedirection}
        Call RestoreUnlock
        ${EnableX64FSRedirection}
    !else
        ${IfNot} ${RunningX64}
            Call RestoreUnlock
        ${EndIf}
    !endif
    ${If} $OtaRollbackFailed = 1
        ${If} $OtaMode != 1
            StrCpy $InstallFailureCode 44
        ${EndIf}
        DetailPrint "$(RestoreFilesFailed) $INSTDIR"
        MessageBox MB_ICONSTOP|MB_OK "$(RestoreFilesFailed)$\r$\n$INSTDIR" /SD IDOK
        Goto abort_install
    ${EndIf}
    DetailPrint "$(InstallFilesFailed) $INSTDIR"
    MessageBox MB_ICONSTOP|MB_OK "$(InstallFilesFailed)$\r$\n$INSTDIR" /SD IDOK
    ${If} $ServiceWasRunning = 1
        StrCpy $RestoreLegacyService 1
    ${EndIf}
restore_ota_service:
    ${If} $RestoreLegacyService = 1
        DetailPrint "尝试恢复升级前正在运行的服务。"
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
abort_install:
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
    !insertmacro LockInstallation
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
    ; A damaged installation may not be able to load the GUI's Slint DLL.
    nsExec::ExecToLog '"$INSTDIR\crossdesk_service.exe" --autostart-uninstall'
    Pop $0
    ${If} $0 S!= "0"
        MessageBox MB_ICONEXCLAMATION|MB_OK "$(RemoveAutostartFailed)" /SD IDOK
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
        nsExec::ExecToLog '"$INSTDIR\crossdesk_service.exe" --purge-local-data'
        Pop $0
        ${If} $0 S!= "0"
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
        IfSilent silent_driver_result
        StrCmp $TxVerified 1 0 launch_done
        ClearErrors
        ExecWait '"$PLUGINSDIR\crossdesk_install_files.exe" --same-user' $0
        IfErrors launch_done
        StrCmp $0 0 0 launch_done
        Exec '"$INSTDIR\CrossDesk.exe"'
        IfErrors 0 launch_done
        SetErrorLevel 46
        Goto launch_done
    silent_driver_result:
        SetErrorLevel $DriverSetupResult
    launch_done:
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

Function .onInstFailed
    SetErrorLevel $InstallFailureCode
FunctionEnd

Function RememberRunningService
    StrCpy $ServiceWasRunning 0
    System::Call 'advapi32::OpenSCManagerW(p 0, p 0, i 1) p .r0'
    ${If} $0 = 0
        Return
    ${EndIf}
    System::Call 'advapi32::OpenServiceW(p r0, w "${PRODUCT_SERVICE_NAME}", i 4) p .r1'
    System::Call 'advapi32::CloseServiceHandle(p r0)'
    ${If} $1 = 0
        Return
    ${EndIf}
    ; SERVICE_STATUS is seven DWORDs, with dwCurrentState in the second.
    System::Alloc 28
    Pop $2
    ${If} $2 != 0
        System::Call 'advapi32::QueryServiceStatus(p r1, p r2) i .r3'
        ${If} $3 != 0
            System::Call '*$2(i, i .r4)'
            ${If} $4 = 4 ; SERVICE_RUNNING
            ${OrIf} $4 = 2 ; SERVICE_START_PENDING
                StrCpy $ServiceWasRunning 1
            ${EndIf}
        ${EndIf}
        System::Free $2
    ${EndIf}
    System::Call 'advapi32::CloseServiceHandle(p r1)'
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
    StrCpy $3 4
    ${If} $OtaServiceProbeOnly = 1
        StrCpy $3 5
        StrCpy $OtaOriginalStartType ""
    ${EndIf}
    System::Call 'advapi32::OpenServiceW(p r6, w "${PRODUCT_SERVICE_NAME}", i r3) p.r7 ?e'
    Pop $9
    StrCpy $4 0
    ${If} $7 = 0
        ${If} $9 = 1060
            StrCpy $4 1
            ${If} $OtaServiceProbeOnly = 1
                StrCpy $OtaOriginalStartType "missing"
            ${EndIf}
        ${EndIf}
        Goto ota_scm_close
    ${EndIf}
    System::Alloc 8192
    Pop $8
    StrCmp $8 0 ota_scm_close_service
    ${If} $OtaServiceProbeOnly = 1
        System::Call 'advapi32::QueryServiceConfigW(p r7, p r8, i 8192, *i .r3) i.r9'
        StrCmp $9 0 ota_scm_free
        System::Call '*$8(i, i .r3)'
        StrCpy $OtaOriginalStartType $3
    ${EndIf}
    System::Call 'kernel32::GetTickCount() i.r5'
ota_scm_poll:
    System::Call 'advapi32::QueryServiceStatus(p r7, p r8) i.r9'
    StrCmp $9 0 ota_scm_free
    System::Call '*$8(i, i .r4)'
    ${If} $OtaServiceProbeOnly = 1
        ; 首次只接受稳定的已停或运行状态。过渡中等待，未知或超时均禁止停服。
        StrCmp $4 1 ota_scm_free
        StrCmp $4 4 ota_scm_free
    ${Else}
        StrCmp $4 $OtaServiceState ota_scm_free
    ${EndIf}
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
    ${If} $OtaServiceProbeOnly = 1
        StrCmp $4 1 ota_scm_ok
        StrCmp $4 4 ota_scm_ok ota_scm_failed
    ${EndIf}
    StrCmp $4 $OtaServiceState ota_scm_ok
ota_scm_failed:
    SetErrors
    Return
ota_scm_ok:
    ClearErrors
FunctionEnd

Function StopInstalledService
    StrCmp $OtaMode 1 stop_with_sc
    IfFileExists "$INSTDIR\crossdesk_service.exe" 0 stop_with_sc

    DetailPrint "$(StopService)"
    nsExec::ExecToLog '"$INSTDIR\crossdesk_service.exe" --stop'
    Pop $0
    ${If} $0 S== "0"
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
    ${If} $OtaMode = 1
    ${AndIf} $OtaOriginalStartType == "4"
    ${AndIf} $UnattendedBeforeInstall != 1
        nsExec::ExecToLog '"$INSTDIR\crossdesk_service.exe" --install --preserve-disabled'
    ${Else}
        nsExec::ExecToLog '"$INSTDIR\crossdesk_service.exe" --install'
    ${EndIf}
    Pop $0
    StrCmp $0 "0" registered
    ${If} $0 == "error"
        StrCpy $ServiceFailure "$(ServiceLaunchFailed)"
    ${Else}
        StrCpy $ServiceFailure "$(RegistrationFailed)$\r$\n$LOCALAPPDATA\CrossDesk\logs\crossdesk-service-cli.log"
    ${EndIf}
    DetailPrint "$ServiceFailure"
    Call FailUnattendedUpgrade
    Return

registered:
    DetailPrint "$(ServiceRegistered)"
    ClearErrors
    Return

missing_service_binary:
    StrCpy $ServiceFailure "$(NoServiceFiles)"
    Call FailUnattendedUpgrade
FunctionEnd

Function FailUnattendedUpgrade
    DetailPrint "$ServiceFailure"
    SetErrors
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
        nsExec::ExecToLog '"$INSTDIR\crossdesk_service.exe" --start'
        Pop $0
        ${If} $0 == "0"
            ${If} $OtaMode = 1
                StrCpy $OtaServiceState 4
                Call WaitForOtaServiceState
                ${If} ${Errors}
                    StrCpy $ServiceFailure "$(UpgradeIncomplete)"
                    Call FailUnattendedUpgrade
                    Return
                ${EndIf}
            ${EndIf}
            nsExec::ExecToLog '"$INSTDIR\crossdesk_service.exe" --verify-upgrade "${SERVICE_BUILD_ID}"'
            Pop $0
            StrCmp $0 "0" verified_upgrade
        ${EndIf}
        StrCpy $ServiceFailure "$(UpgradeIncomplete)"
        Call FailUnattendedUpgrade
        Return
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
        Return
    ${EndIf}
verified_upgrade:
    ClearErrors
FunctionEnd

Function un.UnregisterInstalledService
    ; Also disarm unattended startup when removal must fall back to sc.exe.
    ${If} ${RunningX64}
        SetRegView 64
    ${EndIf}
    DeleteRegKey HKLM "Software\CrossDesk\Unattended"
    SetRegView 32
    IfFileExists "$INSTDIR\crossdesk_service.exe" 0 unregister_with_sc

    ; --uninstall waits for the service to stop before deleting it.
    DetailPrint "$(RemoveService)"
    nsExec::ExecToLog '"$INSTDIR\crossdesk_service.exe" --uninstall'
    Pop $0
    ${If} $0 S== "0"
        Return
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
