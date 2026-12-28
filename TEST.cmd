@echo off
setlocal
call "%~dp0tools\env.cmd" || exit /b 1
%CC% /WX tests\combat_tests.cpp src\combat.cpp /Febin\CombatTests.exe || exit /b 1
bin\CombatTests.exe
exit /b %errorlevel%
