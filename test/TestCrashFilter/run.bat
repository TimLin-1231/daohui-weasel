@echo off
rem ---------------------------------------------------------------------------
rem run.bat - build TestCrashFilter (x64) and run it on a built text service.
rem It loads the DLL in child processes of its own; nothing is installed,
rem registered or started.
rem From Git Bash: cmd //c "D:\src\daohui\test\TestCrashFilter\run.bat"
rem   run.bat [full path of a daohuix64.dll]   (default: output\daohuix64.dll)
rem Exit code 0: all checks passed.
rem ---------------------------------------------------------------------------
setlocal
set NoDefaultCurrentDirectoryInExePath=
set "ROOT=%~dp0..\.."
for %%i in ("%ROOT%") do set "ROOT=%%~fi"
set "DLL=%~1"
if "%DLL%"=="" set "DLL=%ROOT%\output\daohuix64.dll"
if not defined VSDEVCMD set "VSDEVCMD=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat"
if not exist "%VSDEVCMD%" (
  echo Error: VS 2022 Build Tools not found: "%VSDEVCMD%"
  exit /b 2
)
call "%VSDEVCMD%" -no_logo -arch=x64 -host_arch=x64
if errorlevel 1 exit /b 2
set "OUT=%ROOT%\msbuild\test\TestCrashFilter"
if not exist "%OUT%" mkdir "%OUT%"
cl /nologo /EHsc /std:c++17 /MT /O2 /W3 /DUNICODE /D_UNICODE ^
  /Fo"%OUT%\\" /Fe"%OUT%\TestCrashFilter.exe" "%~dp0TestCrashFilter.cpp"
if errorlevel 1 exit /b 2
echo dll: %DLL%
"%OUT%\TestCrashFilter.exe" "%DLL%"
exit /b %errorlevel%
