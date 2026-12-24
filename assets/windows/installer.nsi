; Xenia Dashboard - The Windows installer: for the one player, no administrator.
; Copyright (C) 2026 mfrafael
; SPDX-License-Identifier: GPL-3.0-or-later
; makensis -DVERSION=2.0.0 -DSOURCE=<the app's folder> -DOUT=<file> installer.nsi
Unicode true
!include "LogicLib.nsh"
; The compiler also runs on Linux, where only "/" separates folders.
!ifdef NSIS_WIN32_MAKENSIS
  !define S "\"
!else
  !define S "/"
!endif
!include "FileFunc.nsh"
Name "Xenia Dashboard"
OutFile "${OUT}"
Icon "icon.ico"
UninstallIcon "icon.ico"
RequestExecutionLevel user
InstallDir "$LOCALAPPDATA\Programs\Xenia Dashboard 2"
SetCompressor /SOLID lzma
AutoCloseWindow true
ShowInstDetails nevershow
!define KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\XeniaDashboard2"
Page instfiles
UninstPage uninstConfirm
UninstPage instfiles

; The 1.x is taken out by its own uninstaller, which keeps the player's
; settings, games and Xenia builds (%APPDATA%\Xenia Dashboard).
Function RemoveOld
  StrCpy $0 0
  ${Do}
    EnumRegKey $1 HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall" $0
    ${If} $1 == ""
      ${Break}
    ${EndIf}
    IntOp $0 $0 + 1
    ${If} $1 != "XeniaDashboard2"
      ReadRegStr $2 HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\$1" "DisplayName"
      StrCpy $3 $2 16
      ${If} $3 == "Xenia Dashboard "
        ReadRegStr $4 HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\$1" "QuietUninstallString"
        ${If} $4 != ""
          DetailPrint "Removing $2"
          ExecWait '$4'
          ; It runs from a copy of itself and returns at once: wait for its
          ; entry to go, or it would take the new shortcuts with it.
          ${For} $5 1 120
            ReadRegStr $4 HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\$1" "DisplayName"
            ${If} $4 == ""
              ${Break}
            ${EndIf}
            Sleep 500
          ${Next}
          ${Break}
        ${EndIf}
      ${EndIf}
    ${EndIf}
  ${Loop}
FunctionEnd

; A running program cannot be removed: an update waits for the app to close.
Function WaitForApp
  ${Do}
    ${IfNot} ${FileExists} "$INSTDIR\xenia-dashboard.exe"
      ${Break}
    ${EndIf}
    ClearErrors
    Delete "$INSTDIR\xenia-dashboard.exe"
    ${IfNot} ${Errors}
      ${Break}
    ${EndIf}
    Sleep 2000
  ${Loop}
FunctionEnd

Section
  Call WaitForApp
  Call RemoveOld
  SetOutPath "$INSTDIR"
  File /r "${SOURCE}${S}*"
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  CreateShortcut "$DESKTOP\Xenia Dashboard.lnk" "$INSTDIR\xenia-dashboard.exe"
  CreateShortcut "$SMPROGRAMS\Xenia Dashboard.lnk" "$INSTDIR\xenia-dashboard.exe"
  WriteRegStr HKCU "${KEY}" "DisplayName" "Xenia Dashboard"
  WriteRegStr HKCU "${KEY}" "DisplayVersion" "${VERSION}"
  WriteRegStr HKCU "${KEY}" "DisplayIcon" "$INSTDIR\xenia-dashboard.exe"
  WriteRegStr HKCU "${KEY}" "Publisher" "mfrafael"
  WriteRegStr HKCU "${KEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegStr HKCU "${KEY}" "QuietUninstallString" '"$INSTDIR\Uninstall.exe" /S'
SectionEnd

; Silent is an update: the 1.x asks for --force-run when the player is waiting.
Function .onInstSuccess
  ${IfNot} ${Silent}
    Exec '"$INSTDIR\xenia-dashboard.exe"'
    Return
  ${EndIf}
  ${GetParameters} $0
  ClearErrors
  ${GetOptions} $0 "--force-run" $1
  ${IfNot} ${Errors}
    Exec '"$INSTDIR\xenia-dashboard.exe"'
  ${EndIf}
FunctionEnd

; Only what was installed: the player's data is elsewhere and stays.
Section "Uninstall"
  Delete "$DESKTOP\Xenia Dashboard.lnk"
  Delete "$SMPROGRAMS\Xenia Dashboard.lnk"
  RMDir /r "$INSTDIR\assets"
  RMDir /r "$INSTDIR\core"
  RMDir /r "$INSTDIR\node"
  Delete "$INSTDIR\*.exe"
  Delete "$INSTDIR\*.dll"
  Delete "$INSTDIR\cacert.pem"
  Delete "$INSTDIR\LICENSE"
  Delete "$INSTDIR\THIRD_PARTY_NOTICES.md"
  Delete "$INSTDIR\VERSION"
  RMDir "$INSTDIR"
  DeleteRegKey HKCU "${KEY}"
SectionEnd
