@echo off
cd /d "%~dp0"
zig c++ -target x86_64-windows-gnu -std=c++14 -O2 -s openrevolution-2.9.0/src/converter.cpp -o ../brstm_converter.exe
if errorlevel 1 exit /b 1
powershell.exe -NoProfile -Command "Compress-Archive -Path '..\Test','..\source','..\LICENSE','..\README_RU.txt','..\vgmstream' -DestinationPath '..\sources.zip' -Force"
if errorlevel 1 exit /b 1
zig cc -target x86_64-windows-gnu -O2 -s -Wl,--subsystem,windows gui.c app.rc -o "../Revolution Audio Converter.exe" -luser32 -lgdi32 -lshell32 -lcomdlg32 -lole32 -lcomctl32 -ladvapi32 -luuid -lmsimg32 -lwinmm
