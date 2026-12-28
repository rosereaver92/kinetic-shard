@echo off
setlocal
call "%~dp0env.cmd" || exit /b 1
%CC% /MP4 /WX tests\game_tests.cpp src\game.cpp src\sound.cpp src\combat.cpp src\mesh.cpp src\city.cpp src\fighter.cpp src\animation.cpp /Febin\InputTests.exe /link %LIBS% xaudio2.lib || exit /b 1
bin\InputTests.exe
exit /b %errorlevel%
