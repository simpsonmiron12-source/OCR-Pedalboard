@echo off
REM Uploads your latest code to GitHub and starts a cloud build:
REM macOS universal (Apple Silicon + Intel) + Windows, with the bundle + per-plug-in installers.
REM Usage: cloud-build.bat release|dev ["Folder;Folder"]   (no list = the ticked plug-ins, none ticked = all)
setlocal EnableExtensions
cd /d "%~dp0.."
call "%~dp0cloud-env.bat" || exit /b 1

set "FLAVOR=release"
if /I "%~1"=="dev" set "FLAVOR=dev"
call "%~dp0selected.bat" "%~2"
REM all ticked -> PLUGINS is not set -> send an empty list (= every plug-in). Never expand an undefined
REM variable with :;=, here - cmd then passes the literal text ";=," and the cloud builds nothing.
set "LIST="
if defined PLUGINS set "LIST=%PLUGINS:;=,%"

git remote get-url origin 2>nul | findstr /i /c:"github.com/%REPO%" >nul
if errorlevel 1 (echo [X] This project isn't connected to %REPO% yet - click "1. Connect GitHub" first. & exit /b 1)

echo [1/2] Uploading your code ...
call "%~dp0cloud-push.bat" || exit /b 1

echo.
echo [2/2] Starting a %FLAVOR% cloud build on %REPO% ...
if defined PLUGINS (echo     Plug-ins: %LIST%) else (echo     Plug-ins: all)
gh workflow run build.yml --repo %REPO% --ref main -f flavor=%FLAVOR% -f "plugins=%LIST%"
if errorlevel 1 (echo [X] Could not start the build - run "1. Connect GitHub" again, it adds the workflow permission. & exit /b 1)
ping -n 9 127.0.0.1 >nul
gh run list --repo %REPO% --workflow build.yml --limit 3
echo.
echo macOS only: all 61 plug-ins take about 60-90 minutes on 6 Macs in parallel.
echo You get Universal, Apple Silicon and Intel installers.
echo Use "3. Check cloud status", then "4. Download builds + installers".
echo Watch it live: https://github.com/%REPO%/actions
exit /b 0
