@echo off
rem Los Setto - double-click to install or update. Options: -RebuildTrack, -NoTrack, -Yes (no questions)
if not exist "%~dp0setup.ps1" goto zipped
if not exist "%~dp0common.ps1" goto zipped
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0setup.ps1" %*
exit /b %errorlevel%
:zipped
echo.
echo   Unzip the whole folder first: right-click GtaAcLink.zip, "Extract All...", then double-click setup.bat in there.
echo.
pause
exit /b 1
