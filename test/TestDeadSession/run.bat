@echo off
rem ---------------------------------------------------------------------------
rem run.bat - link TestDeadSession (x64) with the libraries of the last
rem build_daohui.bat and run it on a real rime.dll. No pipe, no window, no
rem user data: DaoHuiServer and the user's own folder are never touched.
rem From Git Bash: cmd //c "D:\src\daohui\test\TestDeadSession\run.bat"
rem   run.bat [shared data folder] [deployed user folder]
rem Default: what the last "package_daohui_data.py --smoke" of rime-asus-zhuyin
rem deployed. Both are copied first; the copies are what librime opens.
rem (Run it again after a new rime.dll: librime does not read what an older
rem one compiled. The test then finds the typed keys in place of Chinese.)
rem Exit code 0: all checks passed.
rem ---------------------------------------------------------------------------
setlocal
set NoDefaultCurrentDirectoryInExePath=
set "ROOT=%~dp0..\.."
for %%i in ("%ROOT%") do set "ROOT=%%~fi"
set "PKG=D:\.rime-harness\pkg"
set "SHARED=%~1"
if "%SHARED%"=="" set "SHARED=%PKG%\smoke-root\data"
set "USERDIR=%~2"
if "%USERDIR%"=="" set "USERDIR=%PKG%\smoke-gram\user"
if not exist "%USERDIR%\build" (
  echo Error: no deployed user folder: "%USERDIR%"
  exit /b 2
)
if not defined VSDEVCMD set "VSDEVCMD=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat"
if not exist "%VSDEVCMD%" (
  echo Error: VS 2022 Build Tools not found: "%VSDEVCMD%"
  exit /b 2
)
call "%VSDEVCMD%" -no_logo -arch=x64 -host_arch=x64
if errorlevel 1 exit /b 2
if not defined BOOST_ROOT set "BOOST_ROOT=D:\src\deps\boost_1_84_0"
set "OUT=%ROOT%\msbuild\test\TestDeadSession"
set "LIBS=%ROOT%\msbuild\Release\x64"
if not exist "%OUT%\temp" mkdir "%OUT%\temp"
cl /nologo /EHsc /std:c++17 /utf-8 /MT /O2 /W3 /DWIN32 /DNDEBUG /DUNICODE /D_UNICODE ^
  /I"%ROOT%\include" /I"%ROOT%\include\wtl" /I"%BOOST_ROOT%" ^
  /Fo"%OUT%\\" /Fe"%OUT%\TestDeadSession.exe" "%~dp0TestDeadSession.cpp" ^
  /link /LTCG /LIBPATH:"%BOOST_ROOT%\stage\lib" /LIBPATH:"%ROOT%\lib64" ^
  "%LIBS%\RimeWithWeasel.lib" "%LIBS%\WeaselUI.lib" rime.lib ^
  advapi32.lib user32.lib gdi32.lib shell32.lib ole32.lib imm32.lib usp10.lib
if errorlevel 1 exit /b 2
copy /y "%ROOT%\output\rime.dll" "%OUT%\" >nul
robocopy "%SHARED%" "%OUT%\data" /mir /njh /njs /ndl /nfl >nul
robocopy "%USERDIR%" "%OUT%\user" /mir /xf *.gram /njh /njs /ndl /nfl >nul
set "TEMP=%OUT%\temp"
set "TMP=%OUT%\temp"
rem (librime's log lines go to stderr: the missing language model's, mostly)
"%OUT%\TestDeadSession.exe" "%OUT%\data" "%OUT%\user" 2>"%OUT%\stderr.txt"
if errorlevel 1 exit /b 1
rem The checks must be able to fail: two broken versions.
for %%m in (none all) do (
  "%OUT%\TestDeadSession.exe" "%OUT%\data" "%OUT%\user" %%m >"%OUT%\%%m.txt" 2>nul
  if not errorlevel 1 (
    echo FAILED: the checks let "%%m" through
    exit /b 1
  )
  findstr /c:"FAIL  " "%OUT%\%%m.txt" >nul || (
    echo FAILED: "%%m" stopped before the checks
    exit /b 1
  )
  echo   ok    the checks notice "%%m"
)
exit /b 0
