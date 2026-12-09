@echo off
REM Sets PLUGINS = plug-ins to work on (semicolon list, empty = all 31). Called with "call".
REM   no argument   -> the ones ticked in the builder
REM   "ALL"         -> all 31, whatever is ticked
REM   "A;B"         -> exactly these
set "PLUGINS="
if /I "%~1"=="ALL" exit /b 0
if exist "build-logs\selected-plugins.txt" set /p PLUGINS=<"build-logs\selected-plugins.txt"
if not "%~1"=="" set "PLUGINS=%~1"
exit /b 0
