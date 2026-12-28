Unicode true
!include "MUI2.nsh"
!include "FileFunc.nsh"
!include "nsDialogs.nsh"
!include "LogicLib.nsh"
Var UnChk
Var UnDir
Var UnDel
Var NoExt
Name "VTorrent"
OutFile "inner.exe"
!define MUI_ICON "app.ico"
!define MUI_UNICON "app.ico"
InstallDir "$PROGRAMFILES32\VTorrent"
RequestExecutionLevel admin
SetCompressor /SOLID lzma
SetCompressorDictSize 32
!define MUI_COMPONENTSPAGE_NODESC
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_RUN
!define MUI_FINISHPAGE_RUN_FUNCTION RunApp
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
UninstPage custom un.DelPage un.DelPageLeave
!insertmacro MUI_UNPAGE_INSTFILES
!define MUI_LANGDLL_ALWAYSSHOW
!define MUI_LANGDLL_WINDOWTITLE "VTorrent"
!define MUI_LANGDLL_INFO "Выберите язык / Select a language"
!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_LANGUAGE "Russian"
!insertmacro MUI_RESERVEFILE_LANGDLL
LangString UnDelTitle ${LANG_ENGLISH} "Downloads folder"
LangString UnDelTitle ${LANG_RUSSIAN} "Папка загрузок"
LangString UnDelText ${LANG_ENGLISH} "Also delete the downloads folder and everything in it"
LangString UnDelText ${LANG_RUSSIAN} "Удалить папку загрузок со всем содержимым"
LangString UnDelNote ${LANG_ENGLISH} "Leave unchecked to keep your downloaded files."
LangString UnDelNote ${LANG_RUSSIAN} "Если не отмечать, скачанные файлы останутся."
LangString SecStart ${LANG_ENGLISH} "Start menu shortcut"
LangString SecStart ${LANG_RUSSIAN} "Ярлык в меню «Пуск»"
LangString SecDesk ${LANG_ENGLISH} "Desktop shortcut"
LangString SecDesk ${LANG_RUSSIAN} "Ярлык на рабочем столе"
LangString Running ${LANG_ENGLISH} "VTorrent is running. Close it (tray icon > Exit), then press Retry."
LangString Running ${LANG_RUSSIAN} "VTorrent запущен. Закройте его (значок в трее > Выход), затем нажмите «Повтор»."
Function .onInit
  !insertmacro MUI_LANGDLL_DISPLAY
  ${GetParameters} $R0
  ClearErrors
  ${GetOptions} $R0 "/NOMENU" $R1
  ${IfNot} ${Errors}
    SectionSetFlags 1 0
  ${EndIf}
  ClearErrors
  ${GetOptions} $R0 "/NODESKTOP" $R1
  ${IfNot} ${Errors}
    SectionSetFlags 2 0
  ${EndIf}
  ClearErrors
  ${GetOptions} $R0 "/NOEXT" $R1
  ${IfNot} ${Errors}
    StrCpy $NoExt 1
  ${EndIf}
FunctionEnd
Function RunApp
  Exec '"$WINDIR\explorer.exe" "$INSTDIR\VTorrent.exe"'
FunctionEnd
!define UN "Software\Microsoft\Windows\CurrentVersion\Uninstall\VTorrent"
!macro CheckRunning un
Function ${un}CheckRunning
  FindWindow $0 "LoaderWnd"
  IntCmp $0 0 done
  SendMessage $0 0x8009 0 0 $1 /TIMEOUT=4000
  StrCpy $2 0
  wait:
  Sleep 300
  IntOp $2 $2 + 1
  FindWindow $0 "LoaderWnd"
  IntCmp $0 0 gone
  IntCmp $2 40 retry retry wait
  gone:
  Sleep 4500
  Goto done
  retry:
  FindWindow $0 "LoaderWnd"
  IntCmp $0 0 done
  MessageBox MB_RETRYCANCEL|MB_ICONEXCLAMATION "$(Running)" /SD IDCANCEL IDRETRY retry
  Abort
  done:
FunctionEnd
!macroend
!insertmacro CheckRunning ""
!insertmacro CheckRunning "un."
Section "VTorrent"
  SectionIn RO
  Call CheckRunning
  SetShellVarContext all
  Delete "$PROGRAMFILES32\Loader\Loader.exe"
  Delete "$PROGRAMFILES32\Loader\aria2c.exe"
  Delete "$PROGRAMFILES32\Loader\aria2-license.txt"
  Delete "$PROGRAMFILES32\Loader\Uninstall.exe"
  RMDir "$PROGRAMFILES32\Loader"
  Delete "$PROGRAMFILES32\Kachalka\Kachalka.exe"
  Delete "$PROGRAMFILES32\Kachalka\aria2c.exe"
  Delete "$PROGRAMFILES32\Kachalka\aria2-license.txt"
  Delete "$PROGRAMFILES32\Kachalka\Uninstall.exe"
  RMDir "$PROGRAMFILES32\Kachalka"
  Delete "$SMPROGRAMS\Качалка.lnk"
  Delete "$DESKTOP\Качалка.lnk"
  DeleteRegKey HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\Kachalka"
  Delete "$PROGRAMFILES32\ZTorrent\ZTorrent.exe"
  Delete "$PROGRAMFILES32\ZTorrent\aria2c.exe"
  Delete "$PROGRAMFILES32\ZTorrent\aria2-license.txt"
  Delete "$PROGRAMFILES32\ZTorrent\Uninstall.exe"
  RMDir "$PROGRAMFILES32\ZTorrent"
  Delete "$SMPROGRAMS\ZTorrent.lnk"
  Delete "$DESKTOP\ZTorrent.lnk"
  DeleteRegKey HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\ZTorrent"
  Delete "$SMPROGRAMS\Loader.lnk"
  Delete "$DESKTOP\Loader.lnk"
  DeleteRegKey HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\Loader"
  nsExec::Exec 'taskkill /F /IM vtd.exe'
  nsExec::Exec 'taskkill /F /IM aria2c.exe'
  nsExec::Exec 'taskkill /F /IM aria2c_old.exe'
  Sleep 300
  SetOutPath "$INSTDIR"
  File /oname=VTorrent.exe "Loader.exe"
  File "aria2c.exe"
  File "aria2c_old.exe"
  File "aria2-license.txt"
  File "third-party.txt"
  File "repo.txt"
  File "vid\qjs.exe"
  File "vid\vtd.exe"
  nsExec::Exec 'netsh advfirewall firewall delete rule name="VTorrent" program="$INSTDIR\vtd.exe"'
  nsExec::Exec 'netsh advfirewall firewall add rule name="VTorrent" dir=in action=allow program="$INSTDIR\vtd.exe" enable=yes profile=any'
  SetOutPath "$INSTDIR"
  File "com.vtorrent.host.json"
  SetOutPath "$INSTDIR\extension"
  File "ext\manifest.json"
  File "ext\background.js"
  File "ext\content.js"
  File "ext\icon16.png"
  File "ext\icon48.png"
  File "ext\icon128.png"
  SetOutPath "$INSTDIR"
  ${If} $NoExt != 1
  SetRegView 64
  WriteRegStr HKLM "Software\Google\Chrome\NativeMessagingHosts\com.vtorrent.host" "" "$INSTDIR\com.vtorrent.host.json"
  WriteRegStr HKLM "Software\Microsoft\Edge\NativeMessagingHosts\com.vtorrent.host" "" "$INSTDIR\com.vtorrent.host.json"
  SetRegView 32
  WriteRegStr HKLM "Software\Google\Chrome\NativeMessagingHosts\com.vtorrent.host" "" "$INSTDIR\com.vtorrent.host.json"
  WriteRegStr HKLM "Software\Microsoft\Edge\NativeMessagingHosts\com.vtorrent.host" "" "$INSTDIR\com.vtorrent.host.json"
  ${Else}
  SetRegView 64
  DeleteRegKey HKLM "Software\Google\Chrome\NativeMessagingHosts\com.vtorrent.host"
  DeleteRegKey HKLM "Software\Microsoft\Edge\NativeMessagingHosts\com.vtorrent.host"
  SetRegView 32
  DeleteRegKey HKLM "Software\Google\Chrome\NativeMessagingHosts\com.vtorrent.host"
  DeleteRegKey HKLM "Software\Microsoft\Edge\NativeMessagingHosts\com.vtorrent.host"
  ${EndIf}
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  WriteRegStr HKLM "${UN}" "DisplayName" "VTorrent"
  WriteRegStr HKLM "${UN}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegStr HKLM "${UN}" "DisplayIcon" "$INSTDIR\VTorrent.exe"
  DetailPrint "Загрузка видео-модулей (yt-dlp, ffmpeg)..."
  ExecWait '"$INSTDIR\VTorrent.exe" --prefetch'
  ${GetSize} "$INSTDIR" "/S=0K" $0 $1 $2
  IntFmt $0 "0x%08X" $0
  WriteRegDWORD HKLM "${UN}" "EstimatedSize" "$0"
SectionEnd
Section "$(SecStart)"
  SetShellVarContext all
  SetOutPath "$INSTDIR"
  CreateShortcut "$SMPROGRAMS\VTorrent.lnk" "$INSTDIR\VTorrent.exe"
SectionEnd
Section "$(SecDesk)"
  SetShellVarContext all
  SetOutPath "$INSTDIR"
  CreateShortcut "$DESKTOP\VTorrent.lnk" "$INSTDIR\VTorrent.exe"
SectionEnd
Function un.DelPage
  SetShellVarContext current
  StrCpy $UnDir "$PROFILE\Downloads\VTorrent"
  ClearErrors
  FileOpen $0 "$LOCALAPPDATA\Loader\folder.txt" r
  ${IfNot} ${Errors}
    FileRead $0 $1
    FileClose $0
    ${If} $1 != ""
      StrCpy $UnDir $1
    ${EndIf}
  ${EndIf}
  nsDialogs::Create 1018
  Pop $0
  ${NSD_CreateLabel} 0 0 100% 12u "$(UnDelTitle)"
  Pop $0
  ${NSD_CreateLabel} 0 16u 100% 24u "$UnDir"
  Pop $0
  ${NSD_CreateCheckbox} 0 46u 100% 12u "$(UnDelText)"
  Pop $UnChk
  ${NSD_Uncheck} $UnChk
  ${NSD_CreateLabel} 0 62u 100% 12u "$(UnDelNote)"
  Pop $0
  nsDialogs::Show
FunctionEnd
Function un.DelPageLeave
  ${NSD_GetState} $UnChk $UnDel
FunctionEnd
Section "Uninstall"
  nsExec::Exec 'netsh advfirewall firewall delete rule name="VTorrent" program="$INSTDIR\vtd.exe"'
  Call un.CheckRunning
  SetShellVarContext all
  Delete "$INSTDIR\VTorrent.exe"
  Delete "$INSTDIR\aria2c.exe"
  Delete "$INSTDIR\aria2c_old.exe"
  Delete "$INSTDIR\aria2-license.txt"
  Delete "$INSTDIR\third-party.txt"
  Delete "$INSTDIR\repo.txt"
  Delete "$INSTDIR\qjs.exe"
  Delete "$INSTDIR\vtd.exe"
  Delete "$INSTDIR\COPYING"
  Delete "$INSTDIR\README.txt"
  Delete "$INSTDIR\com.vtorrent.host.json"
  Delete "$INSTDIR\extension\manifest.json"
  Delete "$INSTDIR\extension\background.js"
  Delete "$INSTDIR\extension\content.js"
  Delete "$INSTDIR\extension\icon16.png"
  Delete "$INSTDIR\extension\icon48.png"
  Delete "$INSTDIR\extension\icon128.png"
  RMDir "$INSTDIR\extension"
  SetRegView 64
  DeleteRegKey HKLM "Software\Google\Chrome\NativeMessagingHosts\com.vtorrent.host"
  DeleteRegKey HKLM "Software\Microsoft\Edge\NativeMessagingHosts\com.vtorrent.host"
  SetRegView 32
  DeleteRegKey HKLM "Software\Google\Chrome\NativeMessagingHosts\com.vtorrent.host"
  DeleteRegKey HKLM "Software\Microsoft\Edge\NativeMessagingHosts\com.vtorrent.host"
  ${If} $UnDel == 1
    StrLen $2 $UnDir
    ${If} $2 > 6
      IfFileExists "$UnDir\*.*" 0 +2
      RMDir /r "$UnDir"
    ${EndIf}
  ${EndIf}
  Delete "$INSTDIR\Uninstall.exe"
  RMDir "$INSTDIR"
  Delete "$SMPROGRAMS\VTorrent.lnk"
  Delete "$DESKTOP\VTorrent.lnk"
  DeleteRegKey HKLM "${UN}"
  SetShellVarContext current
  ReadRegStr $0 HKCU "Software\Classes\magnet\shell\open\command" ""
  StrCmp $0 '"$INSTDIR\VTorrent.exe" "%1"' 0 +2
  DeleteRegKey HKCU "Software\Classes\magnet"
  ReadRegStr $0 HKCU "Software\Classes\.torrent" ""
  StrCmp $0 "Loader.torrent" 0 +2
  DeleteRegValue HKCU "Software\Classes\.torrent" ""
  DeleteRegKey HKCU "Software\Classes\Loader.torrent"
  DeleteRegKey HKCU "Software\Classes\Loader.magnet"
  DeleteRegKey HKCU "Software\Loader"
  DeleteRegValue HKCU "Software\RegisteredApplications" "Loader"
SectionEnd
