@echo off
setlocal
cd /d "%~dp0"
start "Kinetic Shard - Parry drill" /D "%~dp0bin" "%~dp0bin\KineticShard.exe" --drill --tag drill-play
exit /b %errorlevel%
