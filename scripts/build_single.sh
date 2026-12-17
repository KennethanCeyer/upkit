#!/usr/bin/env bash
# Build a single self-contained native upkit executable purely in up (zero C runtime or shared library).
# Usage: ./scripts/build_single.sh <entry.up> <output_binary> [-O2|-O3]
set -euo pipefail

if [ "$#" -lt 2 ]; then
    echo "Usage: $0 <entry.up> <output_binary> [-O2|-O3]" >&2
    exit 1
fi

ENTRY="$1"
OUT_BIN="$2"
OPT="${3:--O3}"

up build "$OPT" -o "$OUT_BIN" "$ENTRY"
if command -v strip >/dev/null 2>&1; then
    strip --strip-all "$OUT_BIN" 2>/dev/null || strip "$OUT_BIN" 2>/dev/null || true
fi
echo "built pure-up single-binary executable -> $OUT_BIN"
