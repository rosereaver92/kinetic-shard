@echo off
setlocal
call "%~dp0env.cmd" || exit /b 1
%CC% /WX tests\audio_tests.cpp src\sound.cpp /Febin\AudioTests.exe /link %LIBS% xaudio2.lib || exit /b 1
bin\AudioTests.exe
exit /b %errorlevel%
