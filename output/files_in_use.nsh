; files_in_use.nsh
; Replace DaoHui's programs although something may still be using them.
;
; An update used to ask the server once to quit, went on whether it had or not,
; and skipped every file it could not overwrite without a word (SetOverwrite
; try). On a busy computer the server was still there: 0.17.4.23 was registered
; and DaoHuiServer.exe and rime.dll were still those of 0.17.4.22 (2026-12-23).
;
; SERVER_EXE is the server's file name: test\TestInstaller has one of its own,
; so that it never touches the DaoHui in use.
!include LogicLib.nsh

; Names of the files that could not be replaced (empty: all of them were).
Var NotReplaced

; End the server whose folder is on the stack: ask it to quit until its file is
; free (a running program's file cannot be opened for writing, whoever runs
; it), and end it when it does not answer: its databases are written with every
; word, so nothing learned is lost.
!macro StopServerFunction un
Function ${un}StopServer
  Exch $0
  Push $1
  Push $2
  ${For} $1 0 15
    ${IfNot} ${FileExists} "$0\${SERVER_EXE}"
      ${ExitFor}
    ${EndIf}
    ClearErrors
    FileOpen $2 "$0\${SERVER_EXE}" a
    ${IfNot} ${Errors}
      FileClose $2
      ${ExitFor}
    ${EndIf}
    ${If} $1 < 12
      ExecWait '"$0\${SERVER_EXE}" /quit' $2
      ${If} $2 == 1  ; (from 0.17.4.24 on: it was asked for ten seconds)
        StrCpy $1 12
      ${EndIf}
    ${EndIf}
    ${If} $1 == 12
      nsExec::Exec '"$SYSDIR\taskkill.exe" /F /IM "${SERVER_EXE}"'
      Pop $2
    ${EndIf}
    Sleep 500
  ${Next}
  ClearErrors
  Pop $2
  Pop $1
  Pop $0
FunctionEnd
!macroend

; File, for a program that may be running: Windows does not let its file be
; overwritten, but lets it be renamed. (SetOverwrite try sets the error flag for
; a file it skips.)
!macro PutProgram NAME
  ClearErrors
  File "${NAME}"
  ${If} ${Errors}
    Push $0
    GetTempFileName $0 "$OUTDIR"
    Delete "$0"
    Rename "$OUTDIR\${NAME}" "$0"
    Delete /REBOOTOK "$0"
    SetRebootFlag false  ; (it only goes at the next restart; nobody needs one)
    ClearErrors
    File "${NAME}"
    ${If} ${Errors}
      StrCpy $NotReplaced "$NotReplaced ${NAME}"
    ${EndIf}
    Pop $0
  ${EndIf}
!macroend
!define PutProgram "!insertmacro PutProgram"

; After File commands that are not PutProgram's: note a skipped file.
!macro CheckPut WHAT
  ${If} ${Errors}
    StrCpy $NotReplaced "$NotReplaced ${WHAT}"
    ClearErrors
  ${EndIf}
!macroend
!define CheckPut "!insertmacro CheckPut"
