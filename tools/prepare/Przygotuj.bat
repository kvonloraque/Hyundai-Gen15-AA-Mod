@echo off
rem Prepares the USB stick (see INSTALACJA.md). Nothing is sent anywhere.
powershell.exe -NoProfile -STA -ExecutionPolicy Bypass -File "%~dp0Przygotuj.ps1"
if errorlevel 1 pause
