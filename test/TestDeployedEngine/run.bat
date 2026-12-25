@echo off
rem ---------------------------------------------------------------------------
rem run.bat - build and run TestDeployedEngine (include\DeployedEngine.h) in
rem msbuild\test\TestDeployedEngine. No librime, nothing of DaoHui's is touched.
rem From Git Bash: cmd //c "D:\src\daohui\test\TestDeployedEngine\run.bat"
rem Exit code 0: all checks passed.
rem ---------------------------------------------------------------------------
setlocal
set NoDefaultCurrentDirectoryInExePath=
set "ROOT=%~dp0..\.."
for %%i in ("%ROOT%") do set "ROOT=%%~fi"
if not defined VSDEVCMD set "VSDEVCMD=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat"
if not exist "%VSDEVCMD%" (
  echo Error: VS 2022 Build Tools not found: "%VSDEVCMD%"
  exit /b 2
)
call "%VSDEVCMD%" -no_logo -arch=x64 -host_arch=x64
if errorlevel 1 exit /b 2
set "OUT=%ROOT%\msbuild\test\TestDeployedEngine"
if not exist "%OUT%" mkdir "%OUT%"
cl /nologo /EHsc /std:c++17 /utf-8 /MT /O2 /W3 /DUNICODE /D_UNICODE /I"%ROOT%\include" ^
  /Fo"%OUT%\\" /Fe"%OUT%\TestDeployedEngine.exe" "%~dp0TestDeployedEngine.cpp"
if errorlevel 1 exit /b 2
"%OUT%\TestDeployedEngine.exe" "%OUT%"
if errorlevel 1 exit /b 1
rem The checks must be able to fail.
for %%m in (never always) do (
  "%OUT%\TestDeployedEngine.exe" "%OUT%" %%m >"%OUT%\%%m.txt"
  if not errorlevel 1 (
    echo FAILED: the checks let "%%m" through
    exit /b 1
  )
  echo   ok    the checks notice "%%m"
)
exit /b 0
