@echo off
setlocal
cd /d "%~dp0"
call BUILD.cmd || exit /b 1
call TEST.cmd || exit /b 1
call tools\input-tests.cmd || exit /b 1
call tools\replay.cmd tests\data\rooftop-actions.csv || exit /b 1
call tools\probe.cmd || exit /b 1
call tools\audio-tests.cmd || exit /b 1
call tools\env.cmd || exit /b 1
%CC% /WX tests\layer_tests.cpp /Febin\LayerTests.exe /link %LIBS% || exit /b 1
%CC% /WX tests\signals.cpp /Febin\Signals.exe /link %LIBS% || exit /b 1
call tools\verify-gpu.cmd || exit /b 1
echo Verification passed.
exit /b 0
