@echo off
setlocal
cd /d "%~dp0"
if not exist build\garmoniya.exe call build.bat
if not exist build\garmoniya.exe exit /b 1
build\garmoniya.exe
