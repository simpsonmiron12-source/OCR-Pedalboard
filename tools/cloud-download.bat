@echo off
REM Downloads the installers from the latest finished cloud build (release "build-release" or "build-dev") into dist\Cloud.
setlocal EnableExtensions
cd /d "%~dp0.."
call "%~dp0cloud-env.bat" || exit /b 1

set "TITLE="
for /f "delims=" %%t in ('gh run list --repo %REPO% --workflow build.yml --status success --limit 1 --json displayTitle --jq ".[0].displayTitle" 2^>nul') do set "TITLE=%%t"
if not defined TITLE (echo [X] No finished successful cloud build yet. Check status and try again in a few minutes. & exit /b 1)
set "TAG=build-release"
echo %TITLE% | findstr /i " dev " >nul && set "TAG=build-dev"

echo Downloading the installers from "%TAG%" on %REPO% ...
if exist dist\Cloud rmdir /s /q dist\Cloud
mkdir dist\Cloud
REM one folder per kind of Mac
gh release download %TAG% --repo %REPO% --dir dist\Cloud\Universal --pattern "*-macOS-Universal.pkg" --clobber
if errorlevel 1 (echo [X] Download failed. & exit /b 1)
gh release download %TAG% --repo %REPO% --dir "dist\Cloud\Apple Silicon" --pattern "*-macOS-AppleSilicon.pkg" --clobber
gh release download %TAG% --repo %REPO% --dir dist\Cloud\Intel --pattern "*-macOS-Intel.pkg" --clobber
echo.
echo ============================================================
echo   Downloaded to dist\Cloud:
echo     Universal\       any Mac (Apple Silicon and Intel)
echo     Apple Silicon\   M1 / M2 / M3 / M4 Macs only (smaller download)
echo     Intel\           Intel Macs only (smaller download)
echo.
echo   In each: OCR-Pedalboard-Bundle-x.x.x-....pkg = master bundle (customer ticks plug-ins + license key)
echo            OCR-^<Plug-in^>-x.x.x-....pkg  = single plug-ins
echo ============================================================
start "" explorer "dist\Cloud"
exit /b 0
