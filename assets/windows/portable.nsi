; Xenia Dashboard - The portable .exe: unpacks itself to a temporary folder,
; runs, and leaves nothing behind. A "Xenia Dashboard Data" folder beside it
; keeps the player's data there (host/desktop/windows_start.cpp).
; Copyright (C) 2026 mfrafael
; SPDX-License-Identifier: GPL-3.0-or-later
; makensis -DSOURCE=<the app's folder> -DOUT=<file> portable.nsi
Unicode true
; The compiler also runs on Linux, where only "/" separates folders.
!ifdef NSIS_WIN32_MAKENSIS
  !define S "\"
!else
  !define S "/"
!endif
Name "Xenia Dashboard"
OutFile "${OUT}"
Icon "icon.ico"
RequestExecutionLevel user
SilentInstall silent
SetCompressor /SOLID lzma

Section
  InitPluginsDir
  SetOutPath "$PLUGINSDIR\app"
  File /r "${SOURCE}${S}*"
  System::Call 'Kernel32::SetEnvironmentVariable(t "PORTABLE_EXECUTABLE_DIR", t "$EXEDIR")'
  ExecWait '"$PLUGINSDIR\app\xenia-dashboard.exe"'
  SetOutPath "$TEMP" ; so the folder can be removed
SectionEnd
