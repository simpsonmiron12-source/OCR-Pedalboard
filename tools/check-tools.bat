@echo off
REM Checks that everything needed to build OCR Pedalboard on Windows is installed.
REM Pass "quiet" to only print problems.
setlocal EnableExtensions
set "MISSING=0"
set "QUIET=%~1"

where cmake >nul 2>nul
if errorlevel 1 (
    echo [X] CMake not found.  Install: https://cmake.org/download/  ^(tick "Add CMake to PATH"^)
    set "MISSING=1"
) else if /I not "%QUIET%"=="quiet" (
    for /f "tokens=3" %%v in ('cmake --version ^| findstr /b "cmake"') do echo [OK] CMake %%v
)

where git >nul 2>nul
if errorlevel 1 (
    echo [X] Git not found.  Install: https://git-scm.com/download/win
    set "MISSING=1"
) else if /I not "%QUIET%"=="quiet" (
    echo [OK] Git
)

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VSPATH="
if exist "%VSWHERE%" (
    for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSPATH=%%i"
)
if not defined VSPATH (
    echo [X] Visual Studio C++ tools not found.
    echo     Install "Build Tools for Visual Studio" ^(free^): https://visualstudio.microsoft.com/downloads/
    echo     and tick the "Desktop development with C++" workload.
    set "MISSING=1"
) else if /I not "%QUIET%"=="quiet" (
    echo [OK] Visual Studio C++: %VSPATH%
)

if /I not "%QUIET%"=="quiet" (
    where gh >nul 2>nul
    if errorlevel 1 (
        echo [ ] GitHub CLI not found - only needed for the Mac cloud build. Install: https://cli.github.com/
    ) else (
        echo [OK] GitHub CLI ^(for Mac cloud builds^)
    )
)

if /I not "%QUIET%"=="quiet" (
    set "INNO="
    if exist "%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe" set "INNO=1"
    if exist "%LocalAppData%\Programs\Inno Setup 6\ISCC.exe" set "INNO=1"
    if defined INNO (echo [OK] Inno Setup 6 ^(for the Windows installers^)) else (echo [ ] Inno Setup 6 not found - only needed for "Build installers". Install: https://jrsoftware.org/isdl.php)
)

if "%MISSING%"=="1" (
    echo.
    echo Install the missing tools above, then close and reopen the builder.
    exit /b 1
)
if /I not "%QUIET%"=="quiet" echo. & echo Everything needed for the Windows build is installed.
exit /b 0
