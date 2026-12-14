#!/bin/sh
# Build and install the upkit native bridge library into ~/.local/lib/upkit.
set -eu

LIB_DIR="${UPKIT_LIB_DIR:-$HOME/.local/lib/upkit}"
REPO_URL="${UPKIT_REPO_URL:-https://github.com/KennethanCeyer/upkit.git}"
REPO_REF="${UPKIT_REF:-main}"

if ! command -v zig >/dev/null 2>&1; then
    printf 'err  zig compiler not found on PATH (required to build libupkit_native)\n' >&2
    exit 1
fi

mkdir -p "$LIB_DIR"

cleanup() {
    if [ -n "${TMP_DIR:-}" ]; then rm -rf "$TMP_DIR"; fi
}
trap cleanup EXIT

SRC_DIR=""
if [ -f "native/upkit_native.c" ] && [ -f "upkg.toml" ] && grep -q 'name = "upkit"' upkg.toml 2>/dev/null; then
    SRC_DIR="$(pwd)"
else
    if ! command -v git >/dev/null 2>&1; then
        printf 'err  git is required to fetch %s\n' "$REPO_URL" >&2
        exit 1
    fi
    TMP_DIR=$(mktemp -d "${TMPDIR:-/tmp}/upkit-install.XXXXXX")
    git clone -q --depth 1 --branch "$REPO_REF" "$REPO_URL" "$TMP_DIR/upkit"
    SRC_DIR="$TMP_DIR/upkit"
fi

OS="$(uname -s)"
case "$OS" in
    Darwin)
        zig cc -O2 -shared -fPIC "$SRC_DIR/native/upkit_native.c" -o "$LIB_DIR/libupkit_native.dylib" -ldl -lpthread -lm
        OUT_LIB="$LIB_DIR/libupkit_native.dylib"
        ;;
    MINGW*|MSYS*|CYGWIN*)
        zig cc -O2 -shared "$SRC_DIR/native/upkit_native.c" -o "$LIB_DIR/upkit_native.dll" -luser32 -lgdi32 -ldwmapi -lmsimg32 -lcomdlg32 -lshell32 -lkernel32
        OUT_LIB="$LIB_DIR/upkit_native.dll"
        ;;
    *)
        zig cc -O2 -shared -fPIC "$SRC_DIR/native/upkit_native.c" -o "$LIB_DIR/libupkit_native.so" -ldl -lutil -lpthread -lm
        OUT_LIB="$LIB_DIR/libupkit_native.so"
        ;;
esac

printf 'ok   installed upkit native bridge -> %s\n' "$OUT_LIB"
