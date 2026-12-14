#!/usr/bin/env bash
set -euo pipefail
DIR="$(cd "$(dirname "$0")" && pwd)"
OS="$(uname -s)"

if [[ "$OS" == "Darwin" ]]; then
  zig cc -O2 -shared -fPIC "$DIR/upkit_native.c" -o "$DIR/libupkit_native.dylib" -ldl -lpthread
  echo "built $DIR/libupkit_native.dylib"
elif [[ "$OS" == MINGW* || "$OS" == MSYS* || "$OS" == CYGWIN* ]]; then
  zig cc -O2 -shared "$DIR/upkit_native.c" -o "$DIR/upkit_native.dll" -lws2_32 -lshell32
  echo "built $DIR/upkit_native.dll"
else
  zig cc -O2 -shared -fPIC "$DIR/upkit_native.c" -o "$DIR/libupkit_native.so" -ldl -lutil -lpthread
  echo "built $DIR/libupkit_native.so"
fi
