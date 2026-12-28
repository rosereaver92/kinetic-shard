@echo off
cd /d "%~dp0.."
if not defined VCToolsInstallDir (
  for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "KS_VS=%%i"
)
if not defined VCToolsInstallDir (
  if not defined KS_VS (
    echo Visual Studio 2022 C++ Build Tools were not found.
    exit /b 1
  )
  call "%KS_VS%\VC\Auxiliary\Build\vcvars64.bat" >nul
  if errorlevel 1 exit /b 1
)
if not exist build mkdir build
if not exist evidence mkdir evidence
if not exist bin\shaders mkdir bin\shaders
set "CC=cl.exe /nologo /std:c++20 /utf-8 /EHsc /permissive- /Zc:__cplusplus /MT /O2 /fp:precise /W4 /wd4324 /DNOMINMAX /DWIN32_LEAN_AND_MEAN /DUNICODE /D_UNICODE /D_CRT_SECURE_NO_WARNINGS /I src /external:I third_party /external:W0 /Fobuild\"
if /i "%KS_AGILITY_620%"=="1" (
  if not exist bin\D3D12\D3D12Core.dll (
    echo Requested optional Agility SDK 1.620.2 is missing from bin\D3D12.
    exit /b 1
  )
  set "CC=%CC% /DKS_AGILITY_620"
)
set "LIBS=third_party\amd\amd_fidelityfx_loader_dx12.lib d3d12.lib dxgi.lib dxguid.lib user32.lib gdi32.lib windowscodecs.lib ole32.lib winmm.lib shell32.lib"
set "DXC=%WindowsSdkVerBinPath%x64\dxc.exe"
if not exist "%DXC%" set "DXC=dxc.exe"
exit /b 0
