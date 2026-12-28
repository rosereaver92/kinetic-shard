@echo off
setlocal
cd /d "%~dp0"
start "Kinetic Shard" /D "%~dp0bin" "%~dp0bin\KineticShard.exe" --fg --tag session-fg
exit /b %errorlevel%
