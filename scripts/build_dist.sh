#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"

mkdir -p "$ROOT/dist/linux-x64" "$ROOT/dist/windows-x64"

echo "[1/2] Building Linux upkit native library + showcase..."
zig cc -O2 -shared -fPIC "$ROOT/native/upkit_native.c" -o "$ROOT/dist/linux-x64/libupkit_native.so" -ldl -lutil -lpthread -lm
up build -O2 -o "$ROOT/dist/linux-x64/upkit-showcase" "$ROOT/examples/showcase_app.up"

echo "[2/2] Building Windows upkit native library + showcase.exe..."
zig cc -O2 -shared -target x86_64-windows-gnu "$ROOT/native/upkit_native.c" -o "$ROOT/dist/windows-x64/upkit_native.dll" -luser32 -lgdi32 -ldwmapi -lmsimg32 -lcomdlg32 -lshell32 -lkernel32
up build --target x86_64-windows-gnu -O2 -o "$ROOT/dist/windows-x64/upkit-showcase.exe" "$ROOT/examples/showcase_app.up"

ls -lh "$ROOT/dist/linux-x64" "$ROOT/dist/windows-x64"
