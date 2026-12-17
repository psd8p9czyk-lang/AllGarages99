@echo off
chcp 65001 >nul
title AllGarages99 Check
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%~dp0Check.ps1" %*
echo.
echo.
pause
