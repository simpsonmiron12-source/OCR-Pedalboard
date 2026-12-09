@echo off
REM Builds Windows installers from the last RELEASE build (or DEV if that's all there is). Nothing is compiled here.
REM   tools\build-installers-windows.bat singles   one installer per TICKED plug-in:  OCR-<Plug-in>-<v>-Windows-Setup.exe
REM   tools\build-installers-windows.bat bundle    the MASTER BUNDLE with every built plug-in: OCR-Pedalboard-Bundle-<v>-Windows-Setup.exe
REM   tools\build-installers-windows.bat both
REM   (optional 2nd argument: "ALL" or "A;B" instead of the ticked plug-ins)
REM Every installer has the license page: type the OCRA key (activated right away), or leave it empty to skip.
setlocal EnableExtensions EnableDelayedExpansion
cd /d "%~dp0.."
set "MODE=%~1"
if "%MODE%"=="" set "MODE=both"

set "ISCC=%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe"
if not exist "%ISCC%" set "ISCC=%LocalAppData%\Programs\Inno Setup 6\ISCC.exe"
if not exist "%ISCC%" (echo [X] Inno Setup 6 not found. Install it from https://jrsoftware.org/isdl.php & exit /b 1)

set "SRC=dist\Windows"
set "TREE=build-release"
if not exist "%SRC%\OCRActivate.exe" (
    set "SRC=dist\Windows-DEV" & set "TREE=build-dev"
    echo [i] No RELEASE build found - using the DEV build ^(unlocked: the license page is skipped^).
)
if not exist "%SRC%\OCRActivate.exe" (echo [X] Build first ^(Build RELEASE^). & exit /b 1)
"%SRC%\OCRActivate.exe" --check >nul 2>&1
if errorlevel 2 (
    echo.
    echo [i] LICENSE PAGE OFF: these plug-ins were built with licensing switched off, so the installers
    echo     will NOT ask for a key. To get the key page: LICENSE SETUP ^> Import from CompMan ^> APPLY,
    echo     then Build RELEASE, then build the installers again.
    echo.
) else (
    echo [OK] License page ON: the installer asks for the OCRA key ^(or Skip^) and activates every OCR plug-in.
)

REM refresh the scripts for the current tick list + versions (fast: no compiling)
call "%~dp0selected.bat" "%~2"
cmake -S . -B %TREE% "-DFX_PLUGINS=%PLUGINS%" >nul
if errorlevel 1 (echo [X] Could not refresh the installer scripts. & exit /b 1)

set "BUILT=0"
for /d %%v in ("%SRC%\*.vst3") do set /a BUILT+=1
if not exist dist\Installers mkdir dist\Installers
set "N=0"

if /I not "%MODE%"=="singles" (
    echo.
    echo === MASTER BUNDLE: %BUILT% of 61 plug-ins found in %SRC% ===
    if %BUILT% LSS 31 echo     ^(plug-ins that aren't built yet are simply not in the bundle - build them first for the full set^)
    for /f "usebackq delims=" %%s in ("%TREE%\installer\windows\bundle.txt") do if not "%%s"=="" (
        "%ISCC%" /Q "/DSourceDir=%CD%\%SRC%" "/DOutputDir=%CD%\dist\Installers" "%%s"
        if errorlevel 1 (echo [X] Bundle installer failed. & exit /b 1)
        set /a N+=1
        echo [OK] OCR Pedalboard Bundle installer
    )
)
if /I not "%MODE%"=="bundle" (
    echo.
    echo === SINGLE INSTALLERS for the ticked plug-ins ===
    for /f "usebackq delims=" %%s in ("%TREE%\installer\windows\installers.txt") do if not "%%s"=="" (
        "%ISCC%" /Q "/DSourceDir=%CD%\%SRC%" "/DOutputDir=%CD%\dist\Installers" "%%s"
        if errorlevel 1 (
            echo [X] %%~ns installer failed - see the Inno Setup error just above ^(if it says a file is missing, build that plug-in first^)
        ) else (
            set /a N+=1
            echo [OK] %%~ns
        )
    )
)
echo.
echo ============================================================
echo   !N! installer(s) in dist\Installers
if exist dist\Installers\*.exe dir /b dist\Installers\*.exe
echo ============================================================
start "" explorer "dist\Installers"
exit /b 0
