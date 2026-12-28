@echo off
setlocal
cd /d "%~dp0.."
if not exist evidence mkdir evidence
call :render ronin rt --frames 48 --capture || exit /b 1
call :render ronin probes --frames 48 --capture --no-rt || exit /b 1
bin\LayerTests.exe --compare evidence\verify-rt.png evidence\verify-probes.png > evidence\verify-ab.txt 2>&1
if errorlevel 1 (type evidence\verify-ab.txt & exit /b 1)
type evidence\verify-ab.txt
call :render draw draw --frames 60 --inspect || exit /b 1
call :signals draw draw || exit /b 1
call :render parry clash --frames 36 --inspect || exit /b 1
call :signals clash clash || exit /b 1
call :render flick turn --frames 28 --fg --inspect || exit /b 1
bin\LayerTests.exe evidence\verify-turn 14 > evidence\verify-turn-layers.txt 2>&1
if errorlevel 1 (type evidence\verify-turn-layers.txt & exit /b 1)
type evidence\verify-turn-layers.txt
call :signals turn turn || exit /b 1
echo Render, temporal signals and FG layer checks passed.
exit /b 0

:render
echo Rendering %1 for verify-%2...
start "" /b /wait "%CD%\bin\KineticShard.exe" --test %1 --tag verify-%2 %3 %4 %5 %6
if errorlevel 1 (
    if exist evidence\verify-%2.log type evidence\verify-%2.log
    exit /b 1
)
if not exist evidence\verify-%2.png exit /b 1
findstr.exe /B /C:"Hardware DXR " /C:"Upscaling active:" /C:"Frame Generation active:" /C:"Complete callback timestamp sets:" /C:"Rendered " evidence\verify-%2.log
if errorlevel 1 exit /b 1
exit /b 0

:signals
bin\Signals.exe evidence\verify-%1 %2 > evidence\verify-%1-signals.txt 2>&1
if errorlevel 1 (type evidence\verify-%1-signals.txt & exit /b 1)
type evidence\verify-%1-signals.txt
exit /b 0
