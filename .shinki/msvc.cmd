@echo off
setlocal
if not defined AI5_VSROOT for /f "usebackq tokens=*" %%V in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "AI5_VSROOT=%%V"
if not defined AI5_VSROOT exit /b 1
call "%AI5_VSROOT%\VC\Auxiliary\Build\vcvars64.bat" || exit /b 1
if not exist .local\msvc mkdir .local\msvc
python .shinki\profiles.py || exit /b 1
set "FLAGS=/utf-8 /std:c++17 /EHsc /MT /DNOMINMAX /I.local /I.local\Source\FamilyApi\shinki-emu-abi\include"
where cl || exit /b 1
cl %FLAGS% /LD .shinki\core.cpp /Fo.local\msvc-owner.obj /Fe.local\msvc\shinki_emu_ai5_sdl2.dll /link /IMPLIB:.local\msvc-owner.lib /MACHINE:X64 || exit /b 1
cl /nologo /std:c17 /MT /I.local\release\Source\FamilyApi\shinki-emu-abi\include .shinki\check.c /Fo.local\check-msvc.obj /Fe.local\check-msvc.exe || exit /b 1
.local\check-msvc.exe .local\msvc\shinki_emu_ai5_sdl2.dll || exit /b 1
cl /nologo %FLAGS% .shinki\lease-check.cpp /Fo.local\lease-msvc.obj /Fe.local\lease-msvc.exe || exit /b 1
.local\lease-msvc.exe || exit /b 1
dumpbin /headers /exports /dependents .local\msvc\shinki_emu_ai5_sdl2.dll > .local\owner-msvc.txt || exit /b 1
python .shinki\stage-msvc.py || exit /b 1
python .shinki\package.py .local/msvc x86_64-pc-windows-msvc shinki_emu_ai5_sdl2.dll || exit /b 1
python .shinki\verify.py .local/msvc.zip || exit /b 1
