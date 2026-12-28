@echo off
setlocal
cd /d "%~dp0"
start "Kinetic Shard 1080p" /D "%~dp0bin" "%~dp0bin\KineticShard.exe" --1080 --tag session-1080
exit /b %errorlevel%
