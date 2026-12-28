@echo off
setlocal
if not defined CC call "%~dp0env.cmd" || exit /b 1
link.exe /nologo /subsystem:windows /out:bin\KineticShard.exe /implib:build\KineticShard.lib /incremental:no /opt:ref /opt:icf /dynamicbase /nxcompat build\agility.obj build\main.obj build\game.obj build\combat.obj build\animation.obj build\atlas.obj build\capture.obj build\composition.obj build\city.obj build\device.obj build\fidelity.obj build\fighter.obj build\gpu.obj build\hud.obj build\mesh.obj build\render.obj build\sound.obj %LIBS% xaudio2.lib
exit /b %errorlevel%
