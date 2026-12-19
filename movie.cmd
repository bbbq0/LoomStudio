@echo off
cd /d "%~dp0"
call build.cmd movie || exit /b 1
