@echo off
rem Build the single-file native Windows launcher exe (NeonVelocityLauncher.exe)
rem by cross-compiling launcher-native\main.c with Zig.
rem Requires: python + pip package `ziglang`  (pip install ziglang)
rem Output:   launcher\dist\NeonVelocityLauncher.exe
setlocal
cd /d "%~dp0.."
if not exist launcher\dist mkdir launcher\dist

where zig >nul 2>nul
if %ERRORLEVEL%==0 (
  set "ZIG=zig"
) else (
  set "ZIG=python -m ziglang"
)

rem Optional embedded icon (best-effort)
set "RES="
%ZIG% rc launcher-native\launcher.rc %TEMP%\nv-launcher.res >nul 2>nul && set "RES=%TEMP%\nv-launcher.res"

%ZIG% cc -target x86_64-windows-gnu -O2 ^
  -o launcher\dist\NeonVelocityLauncher.exe ^
  launcher-native\main.c %RES% ^
  -Wl,--subsystem,windows ^
  -lwinhttp -lshell32 -lcomctl32 -lgdi32 -luser32 -lkernel32

if %ERRORLEVEL% neq 0 (
  echo Build failed. Install Zig with:  pip install ziglang
  exit /b 1
)
echo Built: launcher\dist\NeonVelocityLauncher.exe
