@echo off
chcp 65001 >nul
title AllGarages99 Uninstaller
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%~dp0Uninstall.ps1" %*
echo.
echo.
pause
