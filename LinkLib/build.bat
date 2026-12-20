@echo off
chcp 65001 >nul
cd /d "%~dp0"

where g++ >nul 2>nul
if not errorlevel 1 goto build
set "GCC=C:\Program Files (x86)\Dev-Cpp\TDM-GCC-64\bin"
if exist "%GCC%\g++.exe" set "PATH=%GCC%;%PATH%"
where g++ >nul 2>nul
if errorlevel 1 (
    echo No g++ found. Install MinGW-w64 and retry.
    exit /b 1
)

:build
g++ -std=c++11 -O2 -Wall -Wextra -I src src\app.cpp src\store.cpp src\main.cpp -o LinkLib.exe -mwindows -lcomctl32 -lcomdlg32 -lgdi32 -luser32
if errorlevel 1 (
    echo Build failed.
    exit /b 1
)
echo Done. Double-click LinkLib.exe to run.
