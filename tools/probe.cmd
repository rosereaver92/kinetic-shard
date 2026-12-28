@echo off
setlocal
call "%~dp0env.cmd" || exit /b 1
%CC% tests\probe.cpp src\agility.cpp /Febin\Probe.exe /link %LIBS% || exit /b 1
bin\Probe.exe %*
exit /b %errorlevel%
