@echo off
rem ---------------------------------------------------------------------------
rem run.bat - build and run TestIpcConcurrency (x64). It starts nothing but
rem the server's dispatch, on a pipe of its own: DaoHuiServer is never touched.
rem From Git Bash: cmd //c "D:\src\daohui\test\TestIpcConcurrency\run.bat"
rem   run.bat [client-folder] [test arguments]
rem client-folder: where WeaselClientImpl.cpp/.h (and WeaselIPC's stdafx.h)
rem are, to build an older front end's client against this server; "-" or
rem nothing: WeaselIPC. Test argument --read-late: see the test.
rem Exit code 0: all checks passed.
rem ---------------------------------------------------------------------------
setlocal
set NoDefaultCurrentDirectoryInExePath=
set "ROOT=%~dp0..\.."
set "CLIENT=%~1"
if "%CLIENT%"=="" set "CLIENT=-"
if "%CLIENT%"=="-" set "CLIENT=%ROOT%\WeaselIPC"
set "ARGS=%2 %3"
if not defined VSDEVCMD set "VSDEVCMD=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat"
if not exist "%VSDEVCMD%" (
  echo Error: VS 2022 Build Tools not found: "%VSDEVCMD%"
  exit /b 2
)
call "%VSDEVCMD%" -no_logo -arch=x64 -host_arch=x64
if errorlevel 1 exit /b 2
if not defined BOOST_ROOT set "BOOST_ROOT=D:\src\deps\boost_1_84_0"
echo client: %CLIENT%

set "OUT=%ROOT%\msbuild\test\TestIpcConcurrency"
if not exist "%OUT%" mkdir "%OUT%"
set "IPC=%ROOT%\WeaselIPC"
cl /nologo /MP3 /EHsc /std:c++17 /MT /O2 /W3 /DWIN32 /DNDEBUG /DUNICODE /D_UNICODE ^
  /I"%CLIENT%" /I"%ROOT%\include" /I"%BOOST_ROOT%" ^
  /Fo"%OUT%\\" /Fe"%OUT%\TestIpcConcurrency.exe" ^
  "%~dp0TestIpcConcurrency.cpp" "%~dp0ServerPart.cpp" ^
  "%IPC%\ResponseParser.cpp" "%IPC%\Deserializer.cpp" "%IPC%\ActionLoader.cpp" ^
  "%IPC%\Committer.cpp" "%IPC%\ContextUpdater.cpp" "%IPC%\Configurator.cpp" ^
  "%IPC%\Styler.cpp" ^
  /link /LIBPATH:"%BOOST_ROOT%\stage\lib" advapi32.lib user32.lib
if errorlevel 1 exit /b 2

"%OUT%\TestIpcConcurrency.exe" %ARGS%
exit /b %errorlevel%
