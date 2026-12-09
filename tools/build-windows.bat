@echo off
REM ==========================================================================
REM  OCR Pedalboard - Windows build, ONE PLUG-IN AT A TIME (keeps the laptop usable)
REM  Usage:  tools\build-windows.bat dev|release|clean ["Folder;Folder"]
REM     dev      DEVELOPER build - unlocked forever, no licensing
REM     release  RELEASE build   - 30-day trial + OCR Audio license (what you give people)
REM  Without a plug-in list it builds the ones ticked in the builder (none ticked = all 61).
REM  CPU: build-logs\cpu-threads.txt = compiler processes to use (the builder's CPU setting, default 2).
REM  Each finished plug-in is copied to dist straight away, so stopping half-way keeps what's done.
REM ==========================================================================
REM Run the whole build at below-normal priority: the compiler then only uses CPU nothing else wants.
REM (No brackets around this on purpose: a project path like "OCR-Pedalboard (1)" would end the block early.)
if "%OCR_LOWPRIO%"=="1" goto :lowprio
set "OCR_LOWPRIO=1"
start "" /belownormal /b /wait "%ComSpec%" /c call "%~f0" %*
exit /b %errorlevel%
:lowprio
setlocal EnableExtensions EnableDelayedExpansion
cd /d "%~dp0.."

if /I "%~1"=="clean" (
    echo Removing build and dist folders...
    for %%d in (build-dev build-release) do if exist %%d rmdir /s /q %%d
    for %%d in (dist\Windows dist\Windows-DEV) do if exist %%d rmdir /s /q %%d
    echo Clean done.
    exit /b 0
)

set "FLAVOR=dev"
if /I "%~1"=="release" set "FLAVOR=release"
call "%~dp0selected.bat" "%~2"
set "THREADS=2"
if exist "build-logs\cpu-threads.txt" set /p THREADS=<"build-logs\cpu-threads.txt"
if /I "%FLAVOR%"=="dev" (
    set "BUILD=build-dev" & set "DEVFLAG=ON" & set "OUT=dist\Windows-DEV" & set "LABEL=DEVELOPER build - unlocked forever"
) else (
    set "BUILD=build-release" & set "DEVFLAG=OFF" & set "OUT=dist\Windows" & set "LABEL=RELEASE build - 30-day trial + OCR Audio license"
)
echo ============================================================
echo   OCR Pedalboard - Windows build, one plug-in at a time
echo   %LABEL%
if defined PLUGINS (echo   Plug-ins: %PLUGINS%) else (echo   Plug-ins: all 61)
if "%THREADS%"=="0" (echo   CPU: all cores) else (echo   CPU: %THREADS% compiler processes, low priority)
echo ============================================================

call "%~dp0check-tools.bat" quiet
if errorlevel 1 exit /b 1

if /I "%FLAVOR%"=="release" (
    findstr /c:"publicKeyModulusHex  = \"\"" Source\ocr_licensing\LicenseServerConfig.h >nul 2>&1
    if not errorlevel 1 (
        echo.
        echo [i] Licensing isn't set up yet ^(LICENSE SETUP ^> APPLY^), so this release build runs unlocked like DEV.
    )
)

echo.
echo Configuring (the first run downloads JUCE - a few minutes)...
cmake -S . -B %BUILD% -A x64 -DFX_DEVELOPER_BUILD=%DEVFLAG% "-DFX_PLUGINS=%PLUGINS%" -DFX_CPU_THREADS=%THREADS%
if errorlevel 1 goto :fail
if not exist %OUT% mkdir %OUT%

REM ---- the license activator for the installers (small) ----
echo.
echo Building the license activator...
cmake --build %BUILD% --config Release --target OCRActivate -- /m:1 /nologo /v:minimal
if errorlevel 1 goto :fail
copy /y "%BUILD%\OCRActivate_artefacts\Release\OCRActivate.exe" "%OUT%\OCRActivate.exe" >nul

REM ---- plug-ins, one after another ----
set "TOTAL=0"
for /f "usebackq delims=" %%p in ("%BUILD%\installer\selected.txt") do if not "%%p"=="" set /a TOTAL+=1
set "N=0"
set "FAILED="
set "OK=0"
for /f "usebackq delims=" %%p in ("%BUILD%\installer\selected.txt") do if not "%%p"=="" (
    set /a N+=1
    echo.
    echo ------------------------------------------------------------
    echo   [!N!/%TOTAL%] %%p    started !TIME:~0,8!
    echo ------------------------------------------------------------
    cmake --build %BUILD% --config Release --target %%p_VST3 -- /m:1 /nologo /v:minimal
    if errorlevel 1 (
        echo   [X] %%p FAILED - carrying on with the next one
        set "FAILED=!FAILED! %%p"
    ) else (
        for /d %%v in ("%BUILD%\%%p_artefacts\Release\VST3\*.vst3") do (
            if exist "%OUT%\%%~nxv" rmdir /s /q "%OUT%\%%~nxv"
            robocopy "%%v" "%OUT%\%%~nxv" /E /NFL /NDL /NJH /NJS >nul
            echo   [OK] %%~nxv  -^>  %OUT%    finished !TIME:~0,8!
        )
        REM the standalone app re-uses everything the VST3 just compiled, so this is only a quick link
        cmake --build %BUILD% --config Release --target %%p_Standalone -- /m:1 /nologo /v:minimal
        if errorlevel 1 (
            echo   [i] %%p standalone app failed - the VST3 is fine
        ) else (
            if not exist "%OUT%\Standalone" mkdir "%OUT%\Standalone"
            for %%e in ("%BUILD%\%%p_artefacts\Release\Standalone\*.exe") do (
                copy /y "%%e" "%OUT%\Standalone\" >nul
                echo   [OK] %%~nxe  -^>  %OUT%\Standalone
            )
        )
        set /a OK+=1
    )
)
echo %OUT%> dist\last-windows-build.txt
echo %BUILD%> dist\last-windows-buildtree.txt

echo.
echo ============================================================
echo   %OK% of %TOTAL% plug-in(s) built  (%LABEL%)
echo   VST3 bundles in %OUT%   -   standalone apps in %OUT%\Standalone
if defined FAILED (
    echo   FAILED:%FAILED%
    echo   Scroll up to the first "error" under that plug-in's name.
    echo ============================================================
    exit /b 1
)
echo   Next: "Install VST3s into Windows", or build the installers.
echo ============================================================
exit /b 0

:fail
echo.
echo ************************************************************
echo   BUILD FAILED - scroll up for the first error message.
echo ************************************************************
exit /b 1
