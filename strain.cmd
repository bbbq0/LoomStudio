@echo off
cd /d "%~dp0"
call build.cmd strain || exit /b 1
build\strain.exe %*
