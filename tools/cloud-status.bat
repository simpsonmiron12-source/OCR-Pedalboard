@echo off
REM Shows the latest cloud builds and the details of the newest one.
setlocal EnableExtensions
cd /d "%~dp0.."
call "%~dp0cloud-env.bat" || exit /b 1

echo Cloud builds on %REPO%:
gh run list --repo %REPO% --workflow build.yml --limit 5
echo.
set "RUN="
for /f "delims=" %%i in ('gh run list --repo %REPO% --workflow build.yml --limit 1 --json databaseId --jq ".[0].databaseId"') do set "RUN=%%i"
if not defined RUN (echo No builds yet. & exit /b 0)
echo Latest build (#%RUN%):
gh run view %RUN% --repo %REPO%
echo.
echo In the browser: https://github.com/%REPO%/actions/runs/%RUN%
exit /b 0
