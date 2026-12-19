@echo off
cd /d "%~dp0"
call build.cmd metrics || exit /b 1
build\metrics.exe %*
