@echo off
chcp 65001 >nul
call "D:\Program Files\MSVS\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
if errorlevel 1 (echo [ERROR] vcvars64 failed & exit /b 1)
cd /d "%~dp0"
echo [resource...]
rc /nologo /fo app.res app.rc
if errorlevel 1 (echo [ERROR] rc failed & exit /b 1)
echo [compiling...]
cl /nologo /EHsc /O2 /std:c++17 /utf-8 /W3 /D_CRT_SECURE_NO_WARNINGS /DNOMINMAX ^
   src\main.cpp src\app.cpp src\draw.cpp src\widget.cpp src\pages.cpp ^
   src\image.cpp src\http.cpp src\netease.cpp src\config.cpp src\log.cpp ^
   app.res /Fe:MCWorkbenchMD3.exe ^
   /link /SUBSYSTEM:WINDOWS winhttp.lib windowscodecs.lib d2d1.lib dwrite.lib ^
   ole32.lib shell32.lib user32.lib gdi32.lib comctl32.lib dwmapi.lib comdlg32.lib
if errorlevel 1 (echo [ERROR] build failed & exit /b 1)
echo [OK] MCWorkbenchMD3.exe
dir MCWorkbenchMD3.exe | findstr MCWorkbench