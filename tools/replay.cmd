@echo off
setlocal
call "%~dp0env.cmd" || exit /b 1
%CC% /MP4 /WX tests\replay.cpp src\game.cpp src\combat.cpp src\sound.cpp /Febin\Replay.exe /link %LIBS% xaudio2.lib || exit /b 1
bin\Replay.exe %*
exit /b %errorlevel%
