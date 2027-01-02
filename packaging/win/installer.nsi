; SPDX-FileCopyrightText: 2026 Dāvis (graavis)
; SPDX-License-Identifier: AGPL-3.0-only
; Silver Lining for Windows: the installer. Built by build.sh with NSIS.
Unicode true
!include MUI2.nsh
!include LogicLib.nsh
!include x64.nsh
!include WinVer.nsh
Name "Silver Lining"
OutFile "${OUT}"
RequestExecutionLevel admin
SetCompressor /SOLID lzma
BrandingText "Silver Lining ${VER}"
VIProductVersion "${VER}.0"
VIAddVersionKey "ProductName" "Silver Lining"
VIAddVersionKey "FileDescription" "Silver Lining installer"
VIAddVersionKey "FileVersion" "${VER}"
VIAddVersionKey "ProductVersion" "${VER}"
VIAddVersionKey "LegalCopyright" "2026 Dāvis (graavis), AGPL-3.0-only"
!ifdef NSIS_WIN32_MAKENSIS
  !define SEP "\"
!else
  !define SEP "/"     ; built on Linux or a Mac
!endif
!define KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\Silver Lining"
Var Target
Var Failed

!define MUI_ICON "silver-lining.ico"
!define MUI_UNICON "silver-lining.ico"
!define MUI_WELCOMEFINISHPAGE_BITMAP "side.bmp"
!define MUI_WELCOMEFINISHPAGE_BITMAP_STRETCH AspectFitHeight
!define MUI_WELCOMEPAGE_TITLE "Silver Lining ${VER}"
!define MUI_WELCOMEPAGE_TEXT "Three knobs that make music sound better, as a 64-bit VST3 effect.$\r$\n$\r$\nClose your music app before you continue. This removes every earlier version. Your songs, settings and presets stay.$\r$\n$\r$\nIt goes into the folder where music apps look for VST3 plug-ins:$\r$\nC:\Program Files\Common Files\VST3"
!define MUI_FINISHPAGE_TITLE "Silver Lining is installed"
!define MUI_FINISHPAGE_TEXT "Open your music app and look for Silver Lining among the VST3 effects. If it is not there, rescan plug-ins in the app's settings."
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

!macro FindTarget
  SetShellVarContext all
  SetRegView 64
  StrCpy $Target "$COMMONFILES64\VST3\Silver Lining.vst3"
!macroend

Function .onInit
  ${IfNot} ${RunningX64}
    MessageBox MB_ICONSTOP "Silver Lining needs 64-bit Windows." /SD IDOK
    Abort
  ${EndIf}
  ${IfNot} ${AtLeastWin10}
    MessageBox MB_ICONSTOP "Silver Lining needs Windows 10 or 11." /SD IDOK
    Abort
  ${EndIf}
  !insertmacro FindTarget
FunctionEnd
Function un.onInit
  !insertmacro FindTarget
FunctionEnd

; A plug-in that is loaded cannot be renamed, so this finds out before anything is changed.
!macro MoveAside un
Function ${un}MoveAside
  StrCpy $Failed 0
  again:
  ${If} ${FileExists} "$Target\Contents\x86_64-win\Silver Lining.vst3"
    ClearErrors
    Delete "$Target\Contents\x86_64-win\Silver Lining.vst3"
    ${If} ${Errors}
      MessageBox MB_RETRYCANCEL|MB_ICONEXCLAMATION "Silver Lining is in use. Close your music app, then try again." /SD IDCANCEL IDRETRY again
      StrCpy $Failed 1
      Return
    ${EndIf}
  ${EndIf}
  RMDir /r "$Target\Contents"
  RMDir "$Target"
FunctionEnd
!macroend
!insertmacro MoveAside ""
!insertmacro MoveAside "un."

; Removes every other Silver Lining from a VST3 folder and the folders in it, whatever its file is called. The plug-in's own ID decides,
; not the name: all versions carry the same one. Presets, settings and other plug-ins are never touched.
!define ID_HEX "4476697353764C6E"   ; in moduleinfo.json
!define ID_TEXT "DvisSvLn"          ; the same bytes, in the plug-in itself
Var Left        ; an older copy that could not be removed
Var Found
!macro HasText file text            ; $Found = 1 if the file contains the text
  StrCpy $Found 0
  ; findstr can't open a path with letters outside the computer's own character set, such as the "ā" in "Dāvis".
  ; So it gets a copy with a plain name, in the current folder.
  Push $0
  System::Call 'kernel32::CopyFileW(w "${file}", w "$PLUGINSDIR\check", i 0) i .r0'
  ${If} $0 <> 0
    nsExec::Exec '"$SYSDIR\findstr.exe" /m /i /l /c:"${text}" check'
    Pop $0
    ${If} $0 == 0
      StrCpy $Found 1
    ${EndIf}
    SetFileAttributes "$PLUGINSDIR\check" NORMAL
    Delete "$PLUGINSDIR\check"
  ${EndIf}
  Pop $0
!macroend

Function CleanFolder                ; the folder is on the stack
  Exch $R0
  Push $R1
  Push $R2
  Push $R3
  FindFirst $R1 $R2 "$R0\*"
  ${DoWhile} $R2 != ""
    StrCpy $R3 "$R0\$R2"
    System::Call 'kernel32::GetFileAttributesW(w R3) i .r0'
    IntOp $1 $0 & 0x400             ; a link to somewhere else: leave it alone
    IntOp $0 $0 & 0x10              ; a folder
    ${If} $R2 == "."
    ${OrIf} $R2 == ".."
    ${OrIf} $1 <> 0
    ${OrIf} $R3 == $Target          ; replaced separately
    ${ElseIf} $0 = 0
      StrCpy $1 $R2 "" -5
      ${If} $1 == ".vst3"           ; the plug-in file on its own, copied by hand
        !insertmacro HasText $R3 ${ID_TEXT}
        ${If} $Found == 1
          Push $R3
          Call RemoveFile
        ${EndIf}
      ${EndIf}
    ${ElseIf} ${FileExists} "$R3\Contents\*.*"
      !insertmacro HasText "$R3\Contents\Resources\moduleinfo.json" ${ID_HEX}
      ${If} $Found == 1
        Push $R3
        Call RemoveBundle
      ${EndIf}
    ${Else}
      Push $R3
      Call CleanFolder
    ${EndIf}
    FindNext $R1 $R2
  ${Loop}
  FindClose $R1
  Pop $R3
  Pop $R2
  Pop $R1
  Pop $R0
FunctionEnd

Function RemoveFile                 ; the file is on the stack
  Exch $0
  again:
  ClearErrors
  Delete "$0"
  ${If} ${Errors}
    MessageBox MB_RETRYCANCEL|MB_ICONEXCLAMATION "An older Silver Lining is in use. Close your music app, then try again.$\r$\n$\r$\n$0" /SD IDCANCEL IDRETRY again
    StrCpy $Left $0
  ${Else}
    DetailPrint "Removed an older Silver Lining: $0"
  ${EndIf}
  Pop $0
FunctionEnd

Function RemoveBundle               ; the folder is on the stack
  Exch $0
  Push $1
  Push $2
  FindFirst $1 $2 "$0\Contents\x86_64-win\*.vst3"      ; the plug-in first: if a music app has it open, nothing else is removed
  ${DoWhile} $2 != ""
    Push "$0\Contents\x86_64-win\$2"
    Call RemoveFile
    FindNext $1 $2
  ${Loop}
  FindClose $1
  ${If} $Left == ""
    RMDir /r "$0\Contents"
    RMDir "$0"
  ${EndIf}
  Pop $2
  Pop $1
  Pop $0
FunctionEnd

; Music apps keep presets in a folder named after the plug-in's maker, which was "Dāvis" up to 0.4.2 (some apps garbled the ā).
; Copies them to the new maker's folder the first time. The old ones stay where they are.
Function KeepPresets                ; the "VST3 Presets" folder is on the stack
  Exch $0
  Push $1
  Push $2
  ${IfNot} ${FileExists} "$0\internetadraugi\Silver Lining\*.*"
    FindFirst $1 $2 "$0\D*vis"
    ${DoWhile} $2 != ""
      ${If} ${FileExists} "$0\$2\Silver Lining\*.*"
        CreateDirectory "$0\internetadraugi\Silver Lining"
        CopyFiles /SILENT "$0\$2\Silver Lining\*.*" "$0\internetadraugi\Silver Lining"
      ${EndIf}
      FindNext $1 $2
    ${Loop}
    FindClose $1
  ${EndIf}
  Pop $2
  Pop $1
  Pop $0
FunctionEnd

Section
  StrCpy $Left ""
  InitPluginsDir
  SetOutPath "$PLUGINSDIR"
  Push "$COMMONFILES64\VST3"
  Call CleanFolder
  Push "$COMMONFILES32\VST3"
  Call CleanFolder
  ; each person's own VST3 folder; the administrator who types the password may be someone else
  SetShellVarContext current
  StrCpy $R8 "$PROFILE\.."
  Push "$LOCALAPPDATA\Programs\Common\VST3"
  Call CleanFolder
  FindFirst $R6 $R7 "$R8\*"
  ${DoWhile} $R7 != ""
    ${If} $R7 != "."
    ${AndIf} $R7 != ".."
      Push "$R8\$R7\AppData\Local\Programs\Common\VST3"
      Call CleanFolder
    ${EndIf}
    FindNext $R6 $R7
  ${Loop}
  FindClose $R6
  SetShellVarContext all
  SetOutPath "$TEMP"
  ${If} $Left != ""
    SetErrorLevel 2
    Abort "The new version was not installed, because an older one is in the way: $Left"
  ${EndIf}
  Call MoveAside
  ${If} $Failed == 1
    SetErrorLevel 2
    Abort "Nothing was changed."
  ${EndIf}
  ClearErrors
  SetOutPath "$Target"
  File /r "${BUNDLE}${SEP}Contents"
  SetOutPath "$PROGRAMFILES64\Silver Lining"
  File "silver-lining.ico"
  WriteUninstaller "$PROGRAMFILES64\Silver Lining\Uninstall.exe"
  ${If} ${Errors}
    SetErrorLevel 2
    MessageBox MB_ICONSTOP "Some files could not be written. Silver Lining may not be complete, so please run this installer again." /SD IDOK
    Abort "Some files could not be written."
  ${EndIf}
  SetShellVarContext current
  Push "$DOCUMENTS\VST3 Presets"
  Call KeepPresets
  FindFirst $R6 $R7 "$R8\*"
  ${DoWhile} $R7 != ""
    ${If} $R7 != "."
    ${AndIf} $R7 != ".."
      Push "$R8\$R7\Documents\VST3 Presets"
      Call KeepPresets
    ${EndIf}
    FindNext $R6 $R7
  ${Loop}
  FindClose $R6
  SetShellVarContext all
  ClearErrors
  WriteRegStr HKLM "${KEY}" "DisplayName" "Silver Lining"
  WriteRegStr HKLM "${KEY}" "DisplayVersion" "${VER}"
  WriteRegStr HKLM "${KEY}" "DisplayIcon" "$PROGRAMFILES64\Silver Lining\silver-lining.ico"
  WriteRegStr HKLM "${KEY}" "UninstallString" '"$PROGRAMFILES64\Silver Lining\Uninstall.exe"'
  WriteRegDWORD HKLM "${KEY}" "EstimatedSize" ${SIZE}
  WriteRegDWORD HKLM "${KEY}" "NoModify" 1
  WriteRegDWORD HKLM "${KEY}" "NoRepair" 1
SectionEnd

Section "Uninstall"
  Call un.MoveAside
  ${If} $Failed == 1
    SetErrorLevel 2
    Abort "Nothing was removed."
  ${EndIf}
  SetOutPath "$TEMP"
  Delete "$PROGRAMFILES64\Silver Lining\silver-lining.ico"
  Delete "$PROGRAMFILES64\Silver Lining\Uninstall.exe"
  RMDir "$PROGRAMFILES64\Silver Lining"
  DeleteRegKey HKLM "${KEY}"
SectionEnd
