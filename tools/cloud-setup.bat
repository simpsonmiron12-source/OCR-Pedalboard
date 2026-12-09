@echo off
REM ==========================================================================
REM  OCR Pedalboard - connect GitHub for the Mac cloud build (runs in its own window).
REM    * log in to GitHub in the browser (or paste a token) - switch accounts any time
REM    * creates the private repo <you>/OCR-Pedalboard on that account
REM    * uploads the code
REM  GitHub then builds the Mac version (Apple Silicon + Intel) on its own Macs.
REM ==========================================================================
setlocal EnableExtensions
cd /d "%~dp0.."
title OCR Pedalboard - Connect GitHub
set "GH_NO_UPDATE_NOTIFIER=1"
set "GH_TOKEN="
set "GITHUB_TOKEN="

where git >nul 2>nul || (echo [X] Git not found. Install: https://git-scm.com/download/win  then reopen the builder. & goto :end)
where gh  >nul 2>nul || (echo [X] GitHub CLI not found. Install: https://cli.github.com/  then reopen the builder. & goto :end)

echo ============================================================
echo   OCR Pedalboard - connect GitHub
echo ============================================================
echo.
echo [1/4] GitHub login
set "LOGIN="
for /f "delims=" %%u in ('gh api user --jq .login 2^>nul') do set "LOGIN=%%u"
if defined LOGIN (
    echo     Logged in as:  %LOGIN%
    echo.
    echo     K = keep using %LOGIN%
    echo     B = log in to a DIFFERENT account in the browser
    echo     T = log in to a different account with a token
    choice /c KBT /n /m "    Your choice [K/B/T]: "
    if errorlevel 3 goto :loginToken
    if errorlevel 2 goto :loginBrowser
    goto :haveLogin
)
echo     Not logged in yet.
echo.
echo     B = log in with the browser (easiest)
echo     T = log in with a token (ghp_...)
choice /c BT /n /m "    Your choice [B/T]: "
if errorlevel 2 goto :loginToken

:loginBrowser
echo.
echo     A browser opens. Sign in to the GitHub account you want, enter the code shown below, approve.
echo     (Make sure the browser shows the RIGHT account - sign out of the old one first if needed.)
echo.
gh auth login --hostname github.com --git-protocol https --web --scopes workflow
if errorlevel 1 (echo [X] Login didn't finish. Run "1. Connect GitHub" again. & goto :end)
goto :afterLogin

:loginToken
echo.
echo     Make a token here (opening it now): tick  repo,  workflow  and  read:org, click Generate token, copy it.
start "" "https://github.com/settings/tokens/new?scopes=repo,workflow,read:org&description=OCR%%20FX%%20Builder"
echo.
powershell -NoProfile -Command "$s = Read-Host '    Paste the token here (it stays hidden) and press Enter' -AsSecureString; [Runtime.InteropServices.Marshal]::PtrToStringBSTR([Runtime.InteropServices.Marshal]::SecureStringToBSTR($s))" | gh auth login --hostname github.com --git-protocol https --with-token
if errorlevel 1 (echo [X] GitHub didn't accept that token. Check you copied all of it. & goto :end)

:afterLogin
set "LOGIN="
for /f "delims=" %%u in ('gh api user --jq .login 2^>nul') do set "LOGIN=%%u"
if not defined LOGIN (echo [X] Login didn't work. Run "1. Connect GitHub" again. & goto :end)

:haveLogin
echo [OK] GitHub account: %LOGIN%
REM pushing the build workflow needs the "workflow" permission
gh auth status --active 2>&1 | findstr /i "workflow" >nul
if errorlevel 1 (
    echo     This login is missing the "workflow" permission - a browser opens to add it.
    gh auth refresh --hostname github.com --scopes workflow
)
gh auth setup-git >nul 2>nul
if not defined OCRFX_REPO_NAME set "OCRFX_REPO_NAME=OCR-Pedalboard"
set "REPO=%LOGIN%/%OCRFX_REPO_NAME%"

echo.
echo [2/4] Private repository %REPO%
gh repo view %REPO% --json name >nul 2>nul
if errorlevel 1 (
    gh repo create %REPO% --private --description "OCR Pedalboard plug-ins - cloud builds" >nul
    if errorlevel 1 (echo [X] Could not create %REPO%. & goto :end)
    echo [OK] Created https://github.com/%REPO%
) else (
    echo [OK] Using https://github.com/%REPO%
)

echo.
echo [3/4] Preparing the local copy
REM a window closed in the middle of "git add" leaves a lock behind - clear it
if exist ".git\index.lock" del /f /q ".git\index.lock" >nul 2>nul
if not exist ".git" git init -q -b main
git config core.autocrlf false
git config core.safecrlf false
git config user.name  >nul 2>nul || git config user.name "%LOGIN%"
git config user.email >nul 2>nul || git config user.email "%LOGIN%@users.noreply.github.com"
git remote get-url origin >nul 2>nul && git remote set-url origin https://github.com/%REPO%.git || git remote add origin https://github.com/%REPO%.git
echo [OK] Ready

echo.
echo [4/4] Uploading the code
call "%~dp0cloud-push.bat" || goto :end


echo.
echo ============================================================
echo   CONNECTED:  https://github.com/%REPO%
echo   Account:    %LOGIN%
echo.
echo   Close this window, then in the builder click
echo   "2. Send to cloud and build".
echo ============================================================
goto :end

:end
echo.
pause
