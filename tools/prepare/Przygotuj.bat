@echo off
rem Prepares the USB stick (see INSTALACJA.md). Nothing is sent anywhere.
if exist "%~dp0Przygotuj.ps1" if exist "%~dp0pliki\" goto run
echo.
echo Najpierw rozpakuj caly ZIP: prawy przycisk na pliku ZIP, "Wyodrebnij wszystkie",
echo potem uruchom Przygotuj.bat z rozpakowanego folderu.
echo.
echo Unpack the whole ZIP first: right-click the ZIP file, "Extract All",
echo then run Przygotuj.bat from the unpacked folder.
echo.
pause
exit /b 1
:run
powershell.exe -NoProfile -STA -ExecutionPolicy Bypass -File "%~dp0Przygotuj.ps1"
if errorlevel 1 pause
