@echo off
REM One-click releases (everything compiles one plug-in at a time, low priority):
REM   build-all.bat singles   RELEASE build of the TICKED plug-ins + one installer each
REM   build-all.bat bundle    RELEASE build of ALL 61 + the master bundle installer + every single installer
REM   build-all.bat ticked-bundle  RELEASE build of the TICKED plug-ins + the master bundle installer
REM   build-all.bat ticked    BUILD EVERYTHING: ticked plug-ins + their installers + master bundle + Mac cloud build
REM Results are collected in dist\Release\OCR-Pedalboard-<version>\
setlocal EnableExtensions
cd /d "%~dp0.."
set "MODE=%~1"
if "%MODE%"=="" set "MODE=ticked"
set "WHICH="
if /I "%MODE%"=="bundle" set "WHICH=ALL"
call "%~dp0selected.bat" "%WHICH%"
set "LIST=%PLUGINS%"
if /I "%MODE%"=="bundle" set "LIST=ALL"

call "%~dp0build-windows.bat" release "%LIST%"
if errorlevel 1 (
    echo.
    echo [!] Some plug-ins failed to build - the installers below contain the ones that worked.
)
set "IMODE=both"
if /I "%MODE%"=="singles" set "IMODE=singles"
if /I "%MODE%"=="ticked-bundle" set "IMODE=bundle"
call "%~dp0build-installers-windows.bat" %IMODE% "%LIST%"
if errorlevel 1 exit /b 1

for /f "delims=" %%v in ('powershell -NoProfile -Command "(Get-Content -Raw plugins.json | ConvertFrom-Json).version"') do set "VERSION=%%v"
set "REL=dist\Release\OCR-Pedalboard-%VERSION%"
if not exist "%REL%\Windows" mkdir "%REL%\Windows"
copy /y dist\Installers\*.exe "%REL%\Windows\" >nul
echo [OK] Windows installers -> %REL%\Windows

if /I not "%MODE%"=="ticked" exit /b 0
echo.
echo Mac (cloud): starting the Mac build on GitHub ^(Universal + Apple Silicon + Intel^)...
call "%~dp0cloud-env.bat" >nul 2>&1
if errorlevel 1 (
    echo [!] GitHub isn't connected, so the Mac build was skipped. Click "1. Connect GitHub" and then "2. Send to cloud".
    exit /b 0
)
call "%~dp0cloud-build.bat" release "%PLUGINS%"
echo When it finishes, "4. Download builds + installers" puts the Mac .pkg files in dist\Cloud.
exit /b 0
