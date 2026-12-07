@echo off
cd /d "%~dp0"
call C:\vsdev\VC\Auxiliary\Build\vcvars64.bat >nul 2>&1
set "PATH=C:\vsdev\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;C:\vsdev\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;%PATH%"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
if errorlevel 1 exit /b 1
cmake --build build
echo.
echo Build OK: build\backrooms.exe
