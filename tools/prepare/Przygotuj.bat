@echo off
rem Prepares the USB stick (see INSTALACJA.md). Nothing is sent anywhere.
if not exist "%~dp0Przygotuj.ps1" goto unpack
if exist "%~dp0pliki\" goto run
echo.
echo Nie ma tu folderu "pliki": to kod zrodlowy albo niepelna paczka.
echo Pobierz AndroidAuto-i40-v...zip (nie "Source code" i nie "Download ZIP") ze strony:
echo   https://github.com/kvonloraque/Hyundai-Gen15-AA-Mod/releases/latest
echo Rozpakuj caly ZIP i uruchom Przygotuj.bat z rozpakowanego folderu.
echo.
echo The folder "pliki" is missing: this is the source code or an incomplete package.
echo Download AndroidAuto-i40-v...zip (not "Source code" and not "Download ZIP") from:
echo   https://github.com/kvonloraque/Hyundai-Gen15-AA-Mod/releases/latest
echo Unpack the whole ZIP and run Przygotuj.bat from the unpacked folder.
echo.
pause
exit /b 1
:unpack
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
