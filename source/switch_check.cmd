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

if not exist ..\checks\switchQA mkdir ..\checks\switchQA
cl %FLAGS% ..\source\switch_check.cpp /Fe:..\checks\switchQA\PokeTrail-1.1.exe
if errorlevel 1 exit /b 1
copy /Y ..\checks\switchQA\PokeTrail-1.1.exe ..\checks\switchQA\PokeTrail-1.2.exe >nul
if errorlevel 1 exit /b 1
copy /Y ..\checks\switchQA\PokeTrail-1.1.exe ..\checks\switchQA\PokeTrail-1.3.exe >nul
if errorlevel 1 exit /b 1
copy /Y ..\checks\switchQA\PokeTrail-1.1.exe ..\checks\switchQA\PokeTrail-1.4.exe >nul
if errorlevel 1 exit /b 1
copy /Y ..\checks\switchQA\PokeTrail-1.1.exe ..\checks\switchQA\PokeTrail-1.5.exe >nul
if errorlevel 1 exit /b 1
copy /Y ..\checks\switchQA\PokeTrail-1.1.exe ..\checks\switchQA\PokeTrail-1.6.exe >nul
if errorlevel 1 exit /b 1
copy /Y ..\checks\switchQA\PokeTrail-1.1.exe ..\checks\switchQA\PokeTrail-1.7.exe >nul
if errorlevel 1 exit /b 1
copy /Y ..\checks\switchQA\PokeTrail-1.1.exe ..\checks\switchQA\PokeTrail-1.9.exe >nul
if errorlevel 1 exit /b 1
copy /Y ..\checks\switchQA\PokeTrail-1.1.exe ..\checks\switchQA\PokeTrail-1.8.exe >nul
if errorlevel 1 exit /b 1
copy /Y ..\checks\switchQA\PokeTrail-1.1.exe ..\checks\switchQA\PokeTrail-2.2.1.exe >nul
if errorlevel 1 exit /b 1
copy /Y ..\checks\switchQA\PokeTrail-1.1.exe ..\checks\switchQA\PokeTrail-2.2.0.exe >nul
if errorlevel 1 exit /b 1
copy /Y ..\checks\switchQA\PokeTrail-1.1.exe ..\checks\switchQA\PokeTrail-2.1.1.exe >nul
if errorlevel 1 exit /b 1
copy /Y ..\checks\switchQA\PokeTrail-1.1.exe ..\checks\switchQA\PokeTrail-2.1.0.exe >nul
if errorlevel 1 exit /b 1
copy /Y ..\checks\switchQA\PokeTrail-1.1.exe ..\checks\switchQA\PokeTrail-2.0.1.exe >nul
if errorlevel 1 exit /b 1
copy /Y ..\checks\switchQA\PokeTrail-1.1.exe ..\checks\switchQA\PokeTrail-2.0.exe >nul
if errorlevel 1 exit /b 1
copy /Y ..\checks\switchQA\PokeTrail-1.1.exe ..\checks\switchQA\Other.exe >nul
if errorlevel 1 exit /b 1
copy /Y ..\checks\switchQA\PokeTrail-1.1.exe ..\checks\switchQA\PokeTrail.exe >nul
if errorlevel 1 exit /b 1
..\checks\switchQA\PokeTrail-1.1.exe
exit /b
