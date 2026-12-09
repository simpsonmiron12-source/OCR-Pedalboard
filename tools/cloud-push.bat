@echo off
REM Commits and uploads the code to %REPO% on GitHub. Called by the other cloud steps.
REM Runs without delayed expansion on purpose: the "!gh auth git-credential" helper below needs its "!".
setlocal EnableExtensions DisableDelayedExpansion
cd /d "%~dp0.."
if not defined REPO call "%~dp0cloud-env.bat" || exit /b 1

git add -A
git diff --cached --quiet || git commit -q -m "OCR Pedalboard build %DATE% %TIME%"
git -c credential.helper= -c "credential.helper=!gh auth git-credential" push --force --progress origin HEAD:main
if errorlevel 1 (echo [X] Upload to GitHub failed - see the message above. Running "1. Connect GitHub" again usually fixes it. & exit /b 1)
echo [OK] Code uploaded to https://github.com/%REPO%
exit /b 0
