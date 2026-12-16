#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"

mkdir -p "$ROOT/dist/linux-x64" "$ROOT/dist/macos-arm64" "$ROOT/dist/windows-x64"

HOST_OS="$(uname -s)"
HOST_ARCH="$(uname -m)"

echo "[1/3] Building pure-up Linux x86_64 showcase executable..."
if [ "$HOST_OS" = "Linux" ] && [ "$HOST_ARCH" = "x86_64" ]; then
    up build -O2 -o "$ROOT/dist/linux-x64/upkit-showcase" "$ROOT/examples/showcase_app.up"
else
    up build --target x86_64-linux-gnu -O2 -o "$ROOT/dist/linux-x64/upkit-showcase" "$ROOT/examples/showcase_app.up"
fi

echo "[2/3] Building pure-up macOS arm64 showcase executable..."
if [ "$HOST_OS" = "Darwin" ] && [ "$HOST_ARCH" = "arm64" ]; then
    up build -O2 -o "$ROOT/dist/macos-arm64/upkit-showcase" "$ROOT/examples/showcase_app.up"
else
    up build --target aarch64-macos -O2 -o "$ROOT/dist/macos-arm64/upkit-showcase" "$ROOT/examples/showcase_app.up"
fi

echo "[3/3] Building pure-up Windows x86_64 showcase executable..."
up build --target x86_64-windows-gnu -O2 -o "$ROOT/dist/windows-x64/upkit-showcase.exe" "$ROOT/examples/showcase_app.up"

ls -lh "$ROOT/dist/linux-x64" "$ROOT/dist/macos-arm64" "$ROOT/dist/windows-x64"
