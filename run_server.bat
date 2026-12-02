@echo off
cd /d "%~dp0"
echo Starting server from project root...
build\server.exe
pause
