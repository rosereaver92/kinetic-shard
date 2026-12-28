@echo off
setlocal
cd /d "%~dp0"
echo KINETIC SHARD     4K Quality, DXR, first-person benchmark
echo The game will render all three duels offscreen. Wait for the results.
start "" /wait "%~dp0bin\KineticShard.exe" --test bench --adaptive --frames 2880 --warmup 120 --tag benchmark
set "RESULT=%errorlevel%"
if exist "evidence\benchmark.log" type "evidence\benchmark.log"
if not "%RESULT%"=="0" exit /b %RESULT%
echo Raw timestamps saved in evidence\benchmark.csv
pause
exit /b 0
