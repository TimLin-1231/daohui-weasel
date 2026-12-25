; TestInstaller.nsi - only the replacing of files, as output\install.nsi does it
; (output\files_in_use.nsh). No registry, no elevation, no DaoHui.
; /DOLD_WAY: as it was up to 0.17.4.23, to show that the test notices.
Unicode true
Name "TestInstaller"
OutFile "${OUT}\${INSTALLER}"
RequestExecutionLevel user
SilentInstall silent
InstallDir "$EXEDIR\box"
!define SERVER_EXE "FakeDaoHuiServer.exe"
!include "${ROOT}\output\files_in_use.nsh"
!insertmacro StopServerFunction ""

Section
!ifdef OLD_WAY
  ExecWait '"$INSTDIR\${SERVER_EXE}" /quit'
  SetOverwrite try
  SetOutPath $INSTDIR
  File "${SERVER_EXE}"
  File "rime.dll"
!else
  Push "$INSTDIR"
  Call StopServer
  SetOverwrite try
  SetOutPath $INSTDIR
  ${PutProgram} "${SERVER_EXE}"
  ${PutProgram} "rime.dll"
  ${If} $NotReplaced != ""
    FileOpen $0 "$INSTDIR\not-replaced.txt" w
    FileWrite $0 "$NotReplaced"
    FileClose $0
    SetErrorLevel 3
  ${EndIf}
!endif
SectionEnd
