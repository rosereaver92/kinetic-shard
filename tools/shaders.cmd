@echo off
setlocal
if not defined DXC call "%~dp0env.cmd" || exit /b 1
set "opts=-HV 2021 -O3 -WX -Qstrip_debug -Qstrip_reflect"
for %%S in (Skin:cs:geometry GVS:vs:geometry GPS:ps:geometry FxVS:vs:effects FxPS:ps:effects Shade:cs:lighting Bloom:cs:lighting FullVS:vs:lighting FinalPS:ps:lighting UIVS:vs:lighting UIPS:ps:lighting) do (
    for /f "tokens=1,2,3 delims=:" %%A in ("%%S") do (
        "%DXC%" %opts% -T %%B_6_6 -E %%A -Fo "bin\shaders\%%A.dxil" "shaders\%%C.hlsl" || exit /b 1
    )
)
"%DXC%" %opts% -T lib_6_6 -Fo bin\shaders\rays66.dxil shaders\rays.hlsl || exit /b 1
"%DXC%" %opts% -T lib_6_9 -D ENABLE_SER=1 -Fo bin\shaders\rays69.dxil shaders\rays.hlsl || exit /b 1
"%DXC%" %opts% -T ps_6_6 -E ComposePS -Fo bin\shaders\ComposePS.dxil shaders\lighting.hlsl || exit /b 1
echo 14 DXIL modules compiled.
exit /b 0
