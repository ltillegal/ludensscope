; LudensScope Windows installer. The version placeholders are filled in by
; package-windows.ps1 (or by the release workflow).
!include "MUI2.nsh"

Name "LudensScope"
OutFile "LudensScope-windows.exe"
VIProductVersion "__VERSION4__"
VIAddVersionKey "ProductName" "LudensScope"
VIAddVersionKey "ProductVersion" "__VERSION__"
VIAddVersionKey "FileVersion" "__VERSION__"
VIAddVersionKey "FileDescription" "LudensScope stereo analyzer"
VIAddVersionKey "CompanyName" "LudensScope"
InstallDir "$COMMONFILES64\VST3"
RequestExecutionLevel admin
Unicode true

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_LANGUAGE "English"

Section "VST3" SecVst3
  SetOutPath "$INSTDIR"
  File /r "build\LudensScope_artefacts\Release\VST3\LudensScope.vst3"
  WriteUninstaller "$INSTDIR\LudensScope-uninstall.exe"
SectionEnd

Section "CLAP" SecClap
  SetOutPath "$COMMONFILES64\CLAP"
  File /r "build\LudensScope_artefacts\Release\CLAP\LudensScope.clap"
SectionEnd

Section "AAX (Pro Tools)" SecAax
  SetOutPath "$COMMONFILES64\Avid\Audio\Plug-Ins"
  File /r "build\LudensScope_artefacts\Release\AAX\LudensScope.aaxplugin"
SectionEnd

Section "Standalone" SecStandalone
  SetOutPath "$PROGRAMFILES64\LudensScope"
  File "build\LudensScope_artefacts\Release\Standalone\LudensScope.exe"
  CreateShortcut "$SMPROGRAMS\LudensScope.lnk" "$PROGRAMFILES64\LudensScope\LudensScope.exe"
SectionEnd

Section "Uninstall"
  Delete "$INSTDIR\LudensScope-uninstall.exe"
  RMDir /r "$INSTDIR\LudensScope.vst3"
  Delete "$COMMONFILES64\CLAP\LudensScope.clap"
  RMDir /r "$COMMONFILES64\Avid\Audio\Plug-Ins\LudensScope.aaxplugin"
  RMDir /r "$PROGRAMFILES64\LudensScope"
  Delete "$SMPROGRAMS\LudensScope.lnk"
SectionEnd
