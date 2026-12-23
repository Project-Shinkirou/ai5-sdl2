@echo off
setlocal
if not defined AI5_VSROOT for /f "usebackq tokens=*" %%V in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "AI5_VSROOT=%%V"
if not defined AI5_VSROOT exit /b 1
call "%AI5_VSROOT%\VC\Auxiliary\Build\vcvars64.bat" || exit /b 1
cl /nologo /std:c17 /MT .shinki\ipc-check.c /Fo.local\ipc-host.obj /Fe.local\ipc-host.exe || exit /b 1
gcc -std=gnu11 .shinki\ipc-check.c -o .local\ipc-peer.exe || exit /b 1
.local\ipc-host.exe || exit /b 1
