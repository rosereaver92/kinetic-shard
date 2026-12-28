@echo off
setlocal
call "%~dp0tools\env.cmd" || exit /b 1
call tools\shaders.cmd || exit /b 1
%CC% /MP6 /WX /c src\*.cpp || exit /b 1
call tools\link.cmd || exit /b 1
echo KINETIC SHARD build complete.
exit /b 0
