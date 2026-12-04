@echo off
rem Builds both DLLs with MSVC:
rem   dist\vivid_wave\sdvx_legacy_subscreen.dll       64-bit, SOUND VOLTEX VIVID WAVE (spice64.exe)
rem   dist\heavenly_haven\sdvx_legacy_subscreen.dll   32-bit, SOUND VOLTEX HEAVENLY HAVEN (spice.exe)
rem Needs Visual Studio or "Build Tools for Visual Studio" with the
rem "Desktop development with C++" workload. Works from a normal Command Prompt.
setlocal
cd /d "%~dp0"

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto novs
set "VSDIR="
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
if not defined VSDIR goto novs
set "VCVARS=%VSDIR%\VC\Auxiliary\Build\vcvarsall.bat"
if not exist "%VCVARS%" goto novs

set "SRC=src\main.cpp src\game.cpp src\search.cpp src\spiceapi.cpp src\ui.cpp src\log.cpp src\jackets.cpp src\ifs.cpp"
set "LIBS=user32.lib gdi32.lib ws2_32.lib normaliz.lib gdiplus.lib ole32.lib"
set "FLAGS=/nologo /std:c++17 /O2 /EHsc /LD /MT /utf-8 /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN"

if not exist dist\vivid_wave mkdir dist\vivid_wave
if not exist dist\heavenly_haven mkdir dist\heavenly_haven

setlocal
call "%VCVARS%" x64 >nul
cl %FLAGS% %SRC% %LIBS% /Fe:dist\vivid_wave\sdvx_legacy_subscreen.dll /link /DLL
if errorlevel 1 goto failed
endlocal
del /q *.obj 2>nul

setlocal
call "%VCVARS%" x86 >nul
cl %FLAGS% %SRC% %LIBS% /Fe:dist\heavenly_haven\sdvx_legacy_subscreen.dll /link /DLL
if errorlevel 1 goto failed
endlocal
del /q *.obj 2>nul

copy /y sdvx_legacy_subscreen.ini dist\vivid_wave\ >nul
copy /y sdvx_legacy_subscreen.ini dist\heavenly_haven\ >nul
del /q dist\vivid_wave\*.exp dist\vivid_wave\*.lib dist\heavenly_haven\*.exp dist\heavenly_haven\*.lib 2>nul
echo.
echo Built dist\vivid_wave\sdvx_legacy_subscreen.dll (64-bit, VIVID WAVE)
echo   and dist\heavenly_haven\sdvx_legacy_subscreen.dll (32-bit, HEAVENLY HAVEN)
pause
exit /b 0

:failed
echo.
echo Build FAILED.
del /q *.obj 2>nul
pause
exit /b 1

:novs
echo.
echo The MSVC compiler (cl.exe) was not found.
echo.
echo You don't need to build: the DLLs in dist\vivid_wave and dist\heavenly_haven are ready to use.
echo.
echo To build anyway, install "Build Tools for Visual Studio" from
echo https://visualstudio.microsoft.com/downloads/ with the
echo "Desktop development with C++" workload, then run build.bat again.
pause
exit /b 1
