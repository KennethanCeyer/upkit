#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"

mkdir -p "$ROOT/dist/linux-x64" "$ROOT/dist/windows-x64"

echo "[1/2] Building pure-up Linux showcase executable..."
up build -O2 -o "$ROOT/dist/linux-x64/upkit-showcase" "$ROOT/examples/showcase_app.up"

echo "[2/2] Building pure-up Windows showcase executable..."
up build --target x86_64-windows-gnu -O2 -o "$ROOT/dist/windows-x64/upkit-showcase.exe" "$ROOT/examples/showcase_app.up"

ls -lh "$ROOT/dist/linux-x64" "$ROOT/dist/windows-x64"
