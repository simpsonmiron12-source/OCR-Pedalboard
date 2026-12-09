@echo off
REM Shared by the cloud steps (called with "call"). Uses the GitHub login from "1. Connect GitHub"
REM and sets LOGIN + REPO. Nothing here can stop and wait for input: a step works or fails with a message.

where git >nul 2>nul || (echo [X] Git is not installed. Get it from https://git-scm.com/download/win and reopen the builder. & exit /b 1)
where gh  >nul 2>nul || (echo [X] GitHub CLI is not installed. Get it from https://cli.github.com/ and reopen the builder. & exit /b 1)

set "GIT_TERMINAL_PROMPT=0"
set "GCM_INTERACTIVE=never"
set "GH_PROMPT_DISABLED=1"
set "GH_NO_UPDATE_NOTIFIER=1"

set "LOGIN="
for /f "delims=" %%u in ('gh api user --jq .login 2^>nul') do set "LOGIN=%%u"
if not defined LOGIN (echo [X] Not logged in to GitHub. Click "1. Connect GitHub" in the builder first. & exit /b 1)
if not defined OCRFX_REPO_NAME set "OCRFX_REPO_NAME=OCR-Pedalboard"
set "REPO=%LOGIN%/%OCRFX_REPO_NAME%"
exit /b 0
