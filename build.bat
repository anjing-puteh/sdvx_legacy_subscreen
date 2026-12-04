@echo off
rem Builds dist\sdvx_legacy_subscreen.dll with MSVC.
rem Needs Visual Studio or "Build Tools for Visual Studio" with the
rem "Desktop development with C++" workload. Works from a normal Command Prompt.
setlocal
cd /d "%~dp0"

where cl >nul 2>nul
if not errorlevel 1 goto build

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto novs
set "VSDIR="
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
if not defined VSDIR goto novs
call "%VSDIR%\VC\Auxiliary\Build\vcvars64.bat" >nul
where cl >nul 2>nul
if errorlevel 1 goto novs

:build
if not exist dist mkdir dist
cl /nologo /std:c++17 /O2 /EHsc /LD /MT /utf-8 /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN ^
  src\main.cpp src\game.cpp src\search.cpp src\spiceapi.cpp src\ui.cpp src\log.cpp src\jackets.cpp ^
  user32.lib gdi32.lib ws2_32.lib normaliz.lib gdiplus.lib ole32.lib ^
  /Fe:dist\sdvx_legacy_subscreen.dll /link /DLL
if errorlevel 1 (
  echo.
  echo Build FAILED.
  del /q *.obj 2>nul
  pause
  exit /b 1
)
copy /y sdvx_legacy_subscreen.ini dist\ >nul
del /q *.obj dist\*.exp dist\*.lib 2>nul
echo.
echo Built dist\sdvx_legacy_subscreen.dll
pause
exit /b 0

:novs
echo.
echo The MSVC compiler (cl.exe) was not found.
echo.
echo You don't need to build: dist\sdvx_legacy_subscreen.dll is ready to use.
echo.
echo To build anyway, install "Build Tools for Visual Studio" from
echo https://visualstudio.microsoft.com/downloads/ with the
echo "Desktop development with C++" workload, then run build.bat again.
pause
exit /b 1
