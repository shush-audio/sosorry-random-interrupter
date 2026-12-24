Unicode true
!include "MUI2.nsh"
!include "LogicLib.nsh"
!include "FileFunc.nsh"
!include "nsDialogs.nsh"
!include "Sections.nsh"
!include "x64.nsh"

!ifndef SOURCE_DIR
  !error "SOURCE_DIR is required"
!endif
!ifndef PAYLOAD_DIR
  !error "PAYLOAD_DIR is required"
!endif
!ifndef OUTPUT_FILE
  !error "OUTPUT_FILE is required"
!endif
!ifndef VERSION
  !define VERSION "1.1.1"
!endif

!ifndef PUBLISHER
  !error "PUBLISHER is required"
!endif
!ifndef AUTHOR
  !error "AUTHOR is required"
!endif
!ifndef COPYRIGHT
  !error "COPYRIGHT is required"
!endif

; The isolated test build cannot write to production install or registry roots.
!ifdef TEST_ROOT
  !define INSTALL_HIVE HKCU
  !define TEST_RECORD "${TEST_ROOT}\install-record.ini"
  !define APP_DIR "${TEST_ROOT}\Program Files\${PUBLISHER}\SoSorry"
  !define COMMON_DIR "${TEST_ROOT}\Program Files\Common Files"
  RequestExecutionLevel user
!else
  !define INSTALL_HIVE HKLM
  !define PRODUCT_KEY "Software\Shush Audio\SoSorry"
  !define UNINSTALL_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\ShushAudio.SoSorry"
  !define APP_DIR "$PROGRAMFILES64\${PUBLISHER}\SoSorry"
  !define COMMON_DIR "$COMMONFILES64"
  RequestExecutionLevel admin
!endif

!macro ReadInstallPath out name
!ifdef TEST_ROOT
  ReadINIStr ${out} "${TEST_RECORD}" "Paths" "${name}"
!else
  ReadRegStr ${out} ${INSTALL_HIVE} "${PRODUCT_KEY}" "${name}"
!endif
!macroend

!macro WriteInstallPath name value
!ifdef TEST_ROOT
  WriteINIStr "${TEST_RECORD}" "Paths" "${name}" "${value}"
!else
  WriteRegStr ${INSTALL_HIVE} "${PRODUCT_KEY}" "${name}" "${value}"
!endif
!macroend

!ifdef SIGN_TOOL
  !uninstfinalize '"${SIGN_TOOL}" sign ${SIGN_STORE_FLAG} /sha1 ${SIGN_THUMBPRINT} /fd SHA256 /tr "${SIGN_TIMESTAMP}" /td SHA256 "%1"' = 0
  !uninstfinalize '"${SIGN_TOOL}" verify /pa /v /tw "%1"' = 0
!endif

Name "SoSorry ${VERSION}"
OutFile "${OUTPUT_FILE}"
InstallDir "${APP_DIR}"
SetCompressor /SOLID lzma
ShowInstDetails show
ShowUninstDetails show
VIProductVersion "${VERSION}.0"
VIAddVersionKey "ProductName" "SoSorry"
VIAddVersionKey "FileVersion" "${VERSION}"
VIAddVersionKey "ProductVersion" "${VERSION}"
VIAddVersionKey "CompanyName" "${PUBLISHER}"
VIAddVersionKey "Author" "${AUTHOR}"
VIAddVersionKey "LegalCopyright" "${COPYRIGHT}"
VIAddVersionKey "FileDescription" "SoSorry Windows x64 Setup"

Var VstDir
Var ClapDir
Var VstField
Var ClapField
Var Dialog
Var CommandLine
Var BrowseButton
Var InstalledApp
Var InstalledVst
Var InstalledClap

!define MUI_ABORTWARNING
!define MUI_ICON "${SOURCE_DIR}\resources\SoSorry.ico"
!define MUI_UNICON "${SOURCE_DIR}\resources\SoSorry.ico"
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "${SOURCE_DIR}\LICENSE"
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_DIRECTORY
Page custom PluginPathsCreate PluginPathsLeave
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_LANGUAGE "SimpChinese"

LangString PluginTitle ${LANG_ENGLISH} "Plugin folders"
LangString PluginTitle ${LANG_SIMPCHINESE} "插件文件夹"
LangString PluginSubtitle ${LANG_ENGLISH} "Choose folders scanned by your audio host. Defaults install for all users."
LangString PluginSubtitle ${LANG_SIMPCHINESE} "请选择音频宿主扫描的文件夹。默认安装到系统级目录。"

LangString OldInstall ${LANG_ENGLISH} "An earlier per-user SoSorry installation was found. Uninstall it from Windows Installed Apps before installing this release to avoid duplicate plugins."
LangString OldInstall ${LANG_SIMPCHINESE} "发现旧版 SoSorry 的当前用户安装。请先在 Windows 已安装的应用中卸载旧版，避免宿主扫描到重复插件。"
LangString UpgradePaths ${LANG_ENGLISH} "Uninstall the current SoSorry installation before moving it to other folders."
LangString UpgradePaths ${LANG_SIMPCHINESE} "如需更改已安装组件的路径，请先卸载当前版本。"

Function .onInit
!ifdef TEST_ROOT
  SetShellVarContext current
!else
  SetShellVarContext all
!endif
  SetRegView 64
  ${IfNot} ${RunningX64}
    MessageBox MB_ICONSTOP "SoSorry requires 64-bit Windows." /SD IDOK
    SetErrorLevel 1
    Abort
  ${EndIf}
  StrCpy $VstDir "${COMMON_DIR}\VST3\${PUBLISHER}"
  StrCpy $ClapDir "${COMMON_DIR}\CLAP\${PUBLISHER}"
  !insertmacro ReadInstallPath $InstalledApp InstallDir
  !insertmacro ReadInstallPath $InstalledVst VST3Dir
  !insertmacro ReadInstallPath $InstalledClap CLAPDir

!ifndef TEST_ROOT
  SetShellVarContext current
  ReadRegStr $0 HKCU "Software\SoSorry" "InstallDir"
  ReadRegStr $1 HKCU "Software\SoSorry" "VST3Dir"
  ReadRegStr $2 HKCU "Software\SoSorry" "CLAPDir"
  ${If} $0 == ""
    StrCpy $0 "$LOCALAPPDATA\Programs\SoSorry"
  ${EndIf}
  ${If} $1 == ""
    StrCpy $1 "$LOCALAPPDATA\Programs\Common\VST3"
  ${EndIf}
  ${If} $2 == ""
    StrCpy $2 "$LOCALAPPDATA\Programs\Common\CLAP"
  ${EndIf}
  ${If} ${FileExists} "$0\Uninstall.exe"
  ${OrIf} ${FileExists} "$1\SoSorry.vst3\Contents\x86_64-win\SoSorry.vst3"
  ${OrIf} ${FileExists} "$2\SoSorry.clap"
    MessageBox MB_ICONEXCLAMATION "$(OldInstall)" /SD IDOK
    SetErrorLevel 1
    Abort
  ${EndIf}
  SetShellVarContext all
!endif

  ; /D overrides the app directory. Otherwise keep the registered system path.
  ${If} $InstalledApp != ""
  ${AndIf} $INSTDIR == "${APP_DIR}"
    StrCpy $INSTDIR "$InstalledApp"
  ${EndIf}
  ${If} $InstalledVst != ""
    StrCpy $VstDir "$InstalledVst"
  ${EndIf}
  ${If} $InstalledClap != ""
    StrCpy $ClapDir "$InstalledClap"
  ${EndIf}
  ${GetParameters} $CommandLine
!ifndef TEST_ROOT
  ${GetOptions} $CommandLine "/VST3DIR=" $0
  ${If} $0 != ""
    StrCpy $VstDir $0
  ${EndIf}
  ${GetOptions} $CommandLine "/CLAPDIR=" $0
  ${If} $0 != ""
    StrCpy $ClapDir $0
  ${EndIf}
!else
  StrCpy $INSTDIR "${APP_DIR}"
!endif
FunctionEnd

Function PluginPathsCreate
  !insertmacro MUI_HEADER_TEXT "$(PluginTitle)" "$(PluginSubtitle)"
  nsDialogs::Create 1018
  Pop $Dialog
  ${If} $Dialog == error
    Abort
  ${EndIf}
  ${NSD_CreateLabel} 0 0 100% 12u "VST3"
  Pop $0
  ${NSD_CreateDirRequest} 0 16u 80% 14u "$VstDir"
  Pop $VstField
  ${NSD_CreateBrowseButton} 82% 16u 18% 14u "..."
  Pop $BrowseButton
  ${NSD_OnClick} $BrowseButton BrowseVst
  ${NSD_CreateLabel} 0 42u 100% 12u "CLAP"
  Pop $0
  ${NSD_CreateDirRequest} 0 58u 80% 14u "$ClapDir"
  Pop $ClapField
  ${NSD_CreateBrowseButton} 82% 58u 18% 14u "..."
  Pop $BrowseButton
  ${NSD_OnClick} $BrowseButton BrowseClap
  nsDialogs::Show
FunctionEnd

Function BrowseVst
  Pop $0
  nsDialogs::SelectFolderDialog "VST3" "$VstDir"
  Pop $0
  ${If} $0 != error
    ${NSD_SetText} $VstField $0
  ${EndIf}
FunctionEnd

Function BrowseClap
  Pop $0
  nsDialogs::SelectFolderDialog "CLAP" "$ClapDir"
  Pop $0
  ${If} $0 != error
    ${NSD_SetText} $ClapField $0
  ${EndIf}
FunctionEnd

Function PluginPathsLeave
  ${NSD_GetText} $VstField $VstDir
  ${NSD_GetText} $ClapField $ClapDir
  ${If} $VstDir == ""
  ${OrIf} $ClapDir == ""
    MessageBox MB_ICONSTOP "Choose both plugin folders."
    Abort
  ${EndIf}
FunctionEnd

Section "-Validate installation paths"
  ${If} $InstalledApp != ""
  ${AndIf} $InstalledApp != $INSTDIR
    Goto incompatible
  ${EndIf}
  ${If} $InstalledVst != ""
  ${AndIf} $InstalledVst != $VstDir
    Goto incompatible
  ${EndIf}
  ${If} $InstalledClap != ""
  ${AndIf} $InstalledClap != $ClapDir
    Goto incompatible
  ${EndIf}
!ifdef TEST_ROOT
  ${If} $INSTDIR != "${APP_DIR}"
  ${OrIf} $VstDir != "${COMMON_DIR}\VST3\${PUBLISHER}"
  ${OrIf} $ClapDir != "${COMMON_DIR}\CLAP\${PUBLISHER}"
    Goto incompatible
  ${EndIf}
!endif
  Goto valid
  incompatible:
    MessageBox MB_ICONSTOP "$(UpgradePaths)" /SD IDOK
    SetErrorLevel 1
    Abort
  valid:
!ifdef TEST_ROOT
    IfFileExists "${TEST_RECORD}" +5
      CreateDirectory "${TEST_ROOT}"
      FileOpen $0 "${TEST_RECORD}" w
      FileWriteUTF16LE /BOM $0 "[Paths]$\r$\n"
      FileClose $0
!endif
SectionEnd

Section "Standalone app" Standalone
  ClearErrors
  SetOutPath "$INSTDIR"
  File "${PAYLOAD_DIR}\SoSorry.exe"
  IfErrors 0 +4
    MessageBox MB_ICONSTOP "Cannot write the app. Close SoSorry and check the selected directory." /SD IDOK
    SetErrorLevel 1
    Abort
SectionEnd

Section "VST3" VST3
  ClearErrors
  SetOutPath "$VstDir\SoSorry.vst3\Contents\x86_64-win"
  File "${PAYLOAD_DIR}\SoSorry.vst3\Contents\x86_64-win\SoSorry.vst3"
  IfErrors 0 +4
    MessageBox MB_ICONSTOP "Cannot write the plugin. Close your audio host and check the selected directory." /SD IDOK
    SetErrorLevel 1
    Abort
  !insertmacro WriteInstallPath VST3Dir $VstDir
SectionEnd

Section "CLAP" CLAP
  ClearErrors
  SetOutPath "$ClapDir"
  File "${PAYLOAD_DIR}\SoSorry.clap"
  IfErrors 0 +4
    MessageBox MB_ICONSTOP "Cannot write the plugin. Close your audio host and check the selected directory." /SD IDOK
    SetErrorLevel 1
    Abort
  !insertmacro WriteInstallPath CLAPDir $ClapDir
SectionEnd

Section /o "Start Menu shortcuts" Shortcuts
!ifndef TEST_ROOT
  CreateDirectory "$SMPROGRAMS\${PUBLISHER}\SoSorry"
  IfFileExists "$INSTDIR\SoSorry.exe" 0 +2
    CreateShortcut "$SMPROGRAMS\${PUBLISHER}\SoSorry\SoSorry.lnk" "$INSTDIR\SoSorry.exe"
  CreateShortcut "$SMPROGRAMS\${PUBLISHER}\SoSorry\Uninstall SoSorry.lnk" "$INSTDIR\Uninstall.exe"
!endif
SectionEnd

Section "-Registration"
  ClearErrors
  SetOutPath "$INSTDIR\licenses"
  File /r "${PAYLOAD_DIR}\licenses\*.*"
  SetOutPath "$INSTDIR"
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  !insertmacro WriteInstallPath InstallDir $INSTDIR
!ifdef TEST_ROOT
  WriteINIStr "${TEST_RECORD}" "Registration" "Publisher" "${PUBLISHER}"
  WriteINIStr "${TEST_RECORD}" "Registration" "InstallLocation" "$INSTDIR"
!else
  WriteRegStr ${INSTALL_HIVE} "${UNINSTALL_KEY}" "DisplayName" "SoSorry"
  WriteRegStr ${INSTALL_HIVE} "${UNINSTALL_KEY}" "DisplayVersion" "${VERSION}"
  WriteRegStr ${INSTALL_HIVE} "${UNINSTALL_KEY}" "Publisher" "${PUBLISHER}"
  WriteRegStr ${INSTALL_HIVE} "${UNINSTALL_KEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr ${INSTALL_HIVE} "${UNINSTALL_KEY}" "UninstallString" '$\"$INSTDIR\Uninstall.exe$\"'
  WriteRegStr ${INSTALL_HIVE} "${UNINSTALL_KEY}" "QuietUninstallString" '$\"$INSTDIR\Uninstall.exe$\" /S'
  WriteRegStr ${INSTALL_HIVE} "${UNINSTALL_KEY}" "DisplayIcon" "$INSTDIR\SoSorry.exe"
  WriteRegDWORD ${INSTALL_HIVE} "${UNINSTALL_KEY}" "NoModify" 1
  WriteRegDWORD ${INSTALL_HIVE} "${UNINSTALL_KEY}" "NoRepair" 1
!endif
  ${If} ${Errors}
    MessageBox MB_ICONSTOP "Could not register the installation. Check the installation folder and permissions." /SD IDOK
    SetErrorLevel 1
    Abort
  ${EndIf}
SectionEnd

!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
  !insertmacro MUI_DESCRIPTION_TEXT ${Standalone} "Run SoSorry directly. UI resources and runtime are included."
  !insertmacro MUI_DESCRIPTION_TEXT ${VST3} "64-bit VST3 audio effect for compatible hosts."
  !insertmacro MUI_DESCRIPTION_TEXT ${CLAP} "64-bit CLAP audio effect for compatible hosts."
  !insertmacro MUI_DESCRIPTION_TEXT ${Shortcuts} "Add Start Menu shortcuts for all users."
!insertmacro MUI_FUNCTION_DESCRIPTION_END

Function un.onInit
  SetRegView 64
!ifdef TEST_ROOT
  SetShellVarContext current
!else
  SetShellVarContext all
!endif
  ; Read paths from the privileged installer record, not a user-editable INI.
  !insertmacro ReadInstallPath $InstalledApp InstallDir
  ${If} $InstalledApp != $INSTDIR
    SetErrorLevel 1
    Abort
  ${EndIf}
  !insertmacro ReadInstallPath $VstDir VST3Dir
  !insertmacro ReadInstallPath $ClapDir CLAPDir
FunctionEnd

Section "Uninstall"
  ClearErrors
  Delete "$INSTDIR\SoSorry.exe"
  ${If} $VstDir != ""
    Delete "$VstDir\SoSorry.vst3\Contents\x86_64-win\SoSorry.vst3"
    RMDir "$VstDir\SoSorry.vst3\Contents\x86_64-win"
    RMDir "$VstDir\SoSorry.vst3\Contents"
    RMDir "$VstDir\SoSorry.vst3"
  ${EndIf}
  ${If} $ClapDir != ""
    Delete "$ClapDir\SoSorry.clap"
  ${EndIf}
  ${If} ${Errors}
    MessageBox MB_ICONSTOP "Close SoSorry and your audio host before uninstalling. Run the uninstaller again." /SD IDOK
    SetErrorLevel 1
    Abort
  ${EndIf}
  Delete "$INSTDIR\licenses\SoSorry-MIT.txt"
  Delete "$INSTDIR\licenses\iPlug2.txt"
  Delete "$INSTDIR\licenses\VST3-SDK.txt"
  Delete "$INSTDIR\licenses\CLAP-SDK.txt"
  Delete "$INSTDIR\licenses\CLAP-Helpers.txt"
  Delete "$INSTDIR\licenses\LICENSE-Roboto.txt"
  Delete "$INSTDIR\licenses\OFL-LXGWWenKai.txt"
  Delete "$INSTDIR\licenses\OFL-PatrickHand.txt"
  Delete "$INSTDIR\licenses\OFL-SpaceMono.txt"
  Delete "$INSTDIR\licenses\THIRD-PARTY-NOTICES.txt"
  RMDir "$INSTDIR\licenses"
!ifndef TEST_ROOT
  Delete "$SMPROGRAMS\${PUBLISHER}\SoSorry\SoSorry.lnk"
  Delete "$SMPROGRAMS\${PUBLISHER}\SoSorry\Uninstall SoSorry.lnk"
  RMDir "$SMPROGRAMS\${PUBLISHER}\SoSorry"
  RMDir "$SMPROGRAMS\${PUBLISHER}"
!endif
!ifdef TEST_ROOT
  Delete "${TEST_RECORD}"
!else
  DeleteRegKey ${INSTALL_HIVE} "${UNINSTALL_KEY}"
  DeleteRegKey ${INSTALL_HIVE} "${PRODUCT_KEY}"
!endif
  Delete "$INSTDIR\Uninstall.exe"
  RMDir "$INSTDIR"
SectionEnd
