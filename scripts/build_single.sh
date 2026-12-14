#!/usr/bin/env bash
# Build a single self-contained native upkit executable with no external libupkit_native shared library required.
# Usage: ./scripts/build_single.sh <entry.up> <output_binary> [-O2|-O3]
set -euo pipefail

if [ "$#" -lt 2 ]; then
    echo "Usage: $0 <entry.up> <output_binary> [-O2|-O3]" >&2
    exit 1
fi

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
ENTRY="$1"
OUT_BIN="$2"
OPT="${3:--O3}"

TMP_LL="$(mktemp "${TMPDIR:-/tmp}/upkit_single.XXXXXX.ll")"
trap 'rm -f "$TMP_LL"' EXIT

up emit-llvm "$ENTRY" -o "$TMP_LL"

OS="$(uname -s)"
case "$OS" in
    Darwin)
        zig cc "$OPT" -Wno-override-module -Wl,-export_dynamic "$TMP_LL" "$ROOT_DIR/native/upkit_native.c" -o "$OUT_BIN" -ldl -lpthread -lm
        ;;
    MINGW*|MSYS*|CYGWIN*)
        zig cc "$OPT" -Wno-override-module -Wl,--export-all-symbols "$TMP_LL" "$ROOT_DIR/native/upkit_native.c" -o "$OUT_BIN" -luser32 -lgdi32 -ldwmapi -lmsimg32 -lcomdlg32 -lshell32 -lkernel32
        ;;
    *)
        zig cc "$OPT" -rdynamic -s -Wno-override-module "$TMP_LL" "$ROOT_DIR/native/upkit_native.c" -o "$OUT_BIN" -ldl -lutil -lpthread -lm
        ;;
esac

echo "built single-binary executable -> $OUT_BIN"
