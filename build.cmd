@echo off
rem Builds window-title.asi (x64) with the newest Visual Studio C++ tools on this PC.
setlocal
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
if not defined VS (echo No Visual Studio C++ tools found. & exit /b 1)
call "%VS%\VC\Auxiliary\Build\vcvarsall.bat" x64 >nul || exit /b 1
cd /d "%~dp0"
if not exist out mkdir out
rc /nologo /fo out\window-title.res src\window-title.rc || exit /b 1
cl /nologo /O1 /GS- /MT /W4 /LD src\window-title.c out\window-title.res /Fo:out\ /Fe:out\window-title.asi /link /NOLOGO /DLL kernel32.lib user32.lib shell32.lib ole32.lib uuid.lib || exit /b 1
del /q out\window-title.obj out\window-title.lib out\window-title.exp out\window-title.res 2>nul
echo built %~dp0out\window-title.asi
