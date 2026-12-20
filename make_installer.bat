@echo off
setlocal
where pwsh.exe >nul 2>nul
if errorlevel 1 (set "PS=powershell.exe") else (set "PS=pwsh.exe")
"%PS%" -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\kigad\windows\package.ps1" %*
exit /b %errorlevel%
