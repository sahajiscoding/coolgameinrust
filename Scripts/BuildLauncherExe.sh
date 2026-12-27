#!/usr/bin/env bash
# Build the single-file native Windows launcher exe (NeonVelocityLauncher.exe)
# by cross-compiling launcher-native/main.c with Zig. No Electron runtime
# needed at load time — the .exe is ~250 KB and fully self-contained.
#
# Requires: python3 + pip package `ziglang`  (pip install --user ziglang)
# Output:   launcher/dist/NeonVelocityLauncher.exe
set -euo pipefail

PROJECT_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$PROJECT_ROOT"
mkdir -p launcher/dist

if python3 -m ziglang version >/dev/null 2>&1; then
  ZIG="python3 -m ziglang"
elif command -v zig >/dev/null 2>&1; then
  ZIG="zig"
else
  echo "Zig not found. Install with:  pip install --user ziglang"
  exit 1
fi

# Optional embedded icon (best-effort; build works without it)
RES=""
if $ZIG rc launcher-native/launcher.rc /tmp/nv-launcher.res 2>/dev/null; then
  RES="/tmp/nv-launcher.res"
fi

# shellcheck disable=SC2086
$ZIG cc -target x86_64-windows-gnu -O2 \
  -o launcher/dist/NeonVelocityLauncher.exe \
  launcher-native/main.c $RES \
  -Wl,--subsystem,windows \
  -lwinhttp -lshell32 -lcomctl32 -lgdi32 -luser32 -lkernel32

echo "Built: launcher/dist/NeonVelocityLauncher.exe"
ls -lh launcher/dist/NeonVelocityLauncher.exe
