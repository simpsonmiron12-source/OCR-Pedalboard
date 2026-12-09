@echo off
REM Installs the most recent OCR Pedalboard build into Windows (needs admin):
REM   C:\Program Files\Common Files\VST3\OCR Audio\<Plug-in>.vst3
setlocal EnableExtensions
cd /d "%~dp0.."

net session >nul 2>&1
if errorlevel 1 (
    echo Asking Windows for administrator permission...
    powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs -Wait"
    exit /b %errorlevel%
)
set "SRC="
if exist "dist\last-windows-build.txt" set /p SRC=<"dist\last-windows-build.txt"
if not defined SRC (echo [X] No build found. Build DEV or RELEASE first. & exit /b 1)
if not exist "%SRC%" (echo [X] %SRC% is missing. Build again. & exit /b 1)

set "DEST=%CommonProgramFiles%\VST3\OCR Audio"
if not exist "%DEST%" mkdir "%DEST%"
for /d %%v in ("%SRC%\*.vst3") do (
    if exist "%DEST%\%%~nxv" rmdir /s /q "%DEST%\%%~nxv"
    robocopy "%%v" "%DEST%\%%~nxv" /E /NFL /NDL /NJH /NJS >nul
    if errorlevel 8 (echo [X] Copy failed for %%~nxv - close your DAW and try again. & exit /b 1)
    echo [OK] %%~nxv
)
echo.
echo Installed to %DEST%
echo Rescan plug-ins in your DAW (FL Studio: Options ^> Manage plugins ^> Find plugins).
exit /b 0
