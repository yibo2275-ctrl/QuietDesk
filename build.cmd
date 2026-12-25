@echo off
setlocal
cd /d "%~dp0"
set "PATH=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer;%PATH%"
set "VS="
for /f "usebackq tokens=*" %%i in (`vswhere.exe -latest -version "[17.0,18.0)" -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
if not defined VS exit /b 1
call "%VS%\VC\Auxiliary\Build\vcvarsall.bat" x64_x86 || exit /b 1
if not exist build mkdir build
rc /nologo /fo build\app.res app.rc || exit /b 1
cl /nologo /std:c++17 /utf-8 /W4 /O1 /MT /Fo:build\ main.cpp build\app.res user32.lib gdi32.lib shell32.lib dwmapi.lib ole32.lib oleaut32.lib comdlg32.lib /link /SUBSYSTEM:WINDOWS,6.01 /OPT:REF /OPT:ICF /OUT:Qijing.exe
