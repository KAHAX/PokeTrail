@echo off
setlocal
cd /d "%~dp0..\engine"
if not defined VSCMD_VER (
  for /f "tokens=*" %%i in ('"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -property installationPath -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64') do set "VSROOT=%%i"
)
if not defined VSROOT set "VSROOT=%ProgramFiles%\Microsoft Visual Studio\2022\Community"
if not defined VSCMD_VER call "%VSROOT%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 -no_logo
if not exist ..\bin mkdir ..\bin
if not exist ..\checks mkdir ..\checks
set "FLAGS=/nologo /std:c++17 /W3 /utf-8 /O2 /Oi /EHsc /fp:fast /MT /DUNICODE /D_UNICODE /D_CRT_SECURE_NO_WARNINGS /DWIN32 /Fo..\bin\"
cl %FLAGS% ..\source\update_check.cpp /Fe:..\bin\update_check.exe
if errorlevel 1 exit /b 1
set "FEED=..\site\dist\download\update-v1.bin"
if exist "%FEED%" (
 ..\bin\update_check.exe "%FEED%"
) else (
 ..\bin\update_check.exe
)
exit /b %errorlevel%
