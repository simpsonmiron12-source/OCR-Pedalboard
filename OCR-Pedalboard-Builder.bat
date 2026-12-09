@echo off
REM Double-click this file to open the OCR Pedalboard Builder window.
start "" powershell.exe -NoProfile -STA -ExecutionPolicy Bypass -WindowStyle Hidden -File "%~dp0tools\OCRPedalboardBuilder.ps1"
