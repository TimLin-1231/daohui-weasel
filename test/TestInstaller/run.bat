@echo off
rem ---------------------------------------------------------------------------
rem run.bat - an update replaces the programs, whatever the old server is doing
rem (output\files_in_use.nsh). Builds a fake server and two small installers and
rem runs them in msbuild\test\TestInstaller: nothing is installed, nothing is
rem elevated, and DaoHuiServer is never touched (the fake has another name).
rem From Git Bash: cmd //c "D:\src\daohui\test\TestInstaller\run.bat"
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
set "MAKENSIS=%ProgramFiles(x86)%\NSIS\makensis.exe"
if not exist "%MAKENSIS%" (
  echo Error: makensis not found: "%MAKENSIS%"
  exit /b 2
)
call "%VSDEVCMD%" -no_logo -arch=x64 -host_arch=x64
if errorlevel 1 exit /b 2
set "OUT=%ROOT%\msbuild\test\TestInstaller"
for %%v in (old new) do (
  if not exist "%OUT%\%%v" mkdir "%OUT%\%%v"
  cl /nologo /EHsc /std:c++17 /MT /O2 /W3 /DUNICODE /D_UNICODE /DVERSION=%%v ^
    /Fo"%OUT%\%%v\\" /Fe"%OUT%\%%v\FakeDaoHuiServer.exe" "%~dp0TestInstaller.cpp"
  if errorlevel 1 exit /b 2
  >"%OUT%\%%v\rime.cpp" echo extern "C" __declspec(dllexport^) const char kVersion[] = "engine %%v";
  cl /nologo /LD /MT /Fo"%OUT%\%%v\\" /Fe"%OUT%\%%v\rime.dll" "%OUT%\%%v\rime.cpp" >nul
  if errorlevel 1 exit /b 2
)
cl /nologo /EHsc /std:c++17 /MT /O2 /W3 /DUNICODE /D_UNICODE ^
  /Fo"%OUT%\\" /Fe"%OUT%\TestInstaller.exe" "%~dp0TestInstaller.cpp"
if errorlevel 1 exit /b 2
cd /d "%OUT%\new"
"%MAKENSIS%" /V2 /NOCD "/DROOT=%ROOT%" "/DOUT=%OUT%" /DINSTALLER=new.exe "%~dp0TestInstaller.nsi"
if errorlevel 1 exit /b 2
"%MAKENSIS%" /V2 /NOCD "/DROOT=%ROOT%" "/DOUT=%OUT%" /DINSTALLER=old-way.exe /DOLD_WAY "%~dp0TestInstaller.nsi"
if errorlevel 1 exit /b 2
"%OUT%\TestInstaller.exe" "%OUT%" "%OUT%\new.exe"
if errorlevel 1 exit /b 1
rem The checks must be able to fail: the way it was.
"%OUT%\TestInstaller.exe" "%OUT%" "%OUT%\old-way.exe" >"%OUT%\old-way.txt"
if not errorlevel 1 (
  echo FAILED: the checks let the old way through
  exit /b 1
)
findstr /c:"FAIL  the new server is in place" "%OUT%\old-way.txt" >nul || (
  echo FAILED: the old way stopped before the checks
  exit /b 1
)
echo   ok    the checks notice the old way
exit /b 0
