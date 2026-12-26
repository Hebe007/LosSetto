@echo off
rem Los Setto - double-click to uninstall (also in Windows Settings > Apps). Options: -KeepData, -RemoveData, -Yes
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0uninstall.ps1" %*
