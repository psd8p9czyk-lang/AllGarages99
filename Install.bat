@echo off
chcp 65001 >nul
title AllGarages99 Installer
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%~dp0Install.ps1" %*
echo.
echo.
pause
