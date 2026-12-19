#!/usr/bin/env bash
set -euo pipefail

# Capture real live macOS AppKit NSWindow screenshots for upkit Docs v2.
# Runs on mac-runner (Apple Silicon macOS Aqua GUI session).

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT_DIR"

if [ "$(uname -s)" != "Darwin" ]; then
  echo "error: scripts/capture_docs_mac.sh must run on macOS"
  exit 1
fi

export PATH="$HOME/.local/bin:$PATH:/opt/homebrew/bin:/usr/local/bin"
mkdir -p /tmp/upkit_docs_mac website/public/images/captures dist

echo "[docs-mac] compiling examples/docs_capture_mac.up..."
up build -O2 --no-cache -o dist/docs_capture_mac examples/docs_capture_mac.up

cat > /tmp/upkit_docs_wid.swift <<'SWIFT'
import CoreGraphics
let pid = Int32(CommandLine.arguments[1]) ?? -1
if let list = CGWindowListCopyWindowInfo([.optionOnScreenOnly, .excludeDesktopElements], kCGNullWindowID) as? [[String: Any]] {
  for w in list {
    if let p = w[kCGWindowOwnerPID as String] as? Int32, p == pid,
       let b = w[kCGWindowBounds as String] as? [String: Any],
       let width = b["Width"] as? Double, width > 400,
       let num = w[kCGWindowNumber as String] as? Int {
      print(num)
      break
    }
  }
}
SWIFT
swiftc -O /tmp/upkit_docs_wid.swift -o /tmp/upkit_docs_wid

capture_scene() {
  local scene="$1"
  local mode="$2"
  local out_png="/tmp/upkit_docs_mac/mac_${scene}_${mode}.png"
  ./dist/docs_capture_mac "$scene" "$mode" 4500 >/dev/null 2>&1 &
  local pid=$!
  local wid=""
  for _ in $(seq 1 60); do
    wid="$(/tmp/upkit_docs_wid "$pid" 2>/dev/null || true)"
    [ -n "$wid" ] && break
    sleep 0.1
  done
  if [ -z "$wid" ]; then
    echo "ERROR: no NSWindow found for scene=$scene mode=$mode (pid=$pid)" >&2
    wait "$pid" 2>/dev/null || true
    return 1
  fi
  sleep 0.55
  screencapture -x -l "$wid" "$out_png"
  wait "$pid" 2>/dev/null || true
  if [ ! -s "$out_png" ]; then
    echo "ERROR: empty capture $out_png" >&2
    return 1
  fi
  echo "  captured mac_${scene}_${mode} (wid=$wid)"
}

SCENES=(flexbox grid splits virtual widgets forms palette a11y)
for mode in dark light; do
  for scene in "${SCENES[@]}"; do
    capture_scene "$scene" "$mode"
  done
done

python3 - <<'PY'
import os
from PIL import Image

src_dir = "/tmp/upkit_docs_mac"
dst_dir = "website/public/images/captures"
os.makedirs(dst_dir, exist_ok=True)

for fn in sorted(os.listdir(src_dir)):
    if not fn.endswith(".png"):
        continue
    im = Image.open(os.path.join(src_dir, fn)).convert("RGBA")
    if im.width > 1440:
        nh = int(round(im.height * (1440.0 / im.width)))
        im = im.resize((1440, nh), Image.Resampling.LANCZOS)
    out = os.path.join(dst_dir, fn[:-4] + ".webp")
    im.save(out, "WEBP", quality=90, method=6)
    print(f"  wrote {out} ({im.width}x{im.height}, {os.path.getsize(out)} B)")
PY

rm -f dist/docs_capture_mac /tmp/upkit_docs_wid /tmp/upkit_docs_wid.swift
echo "[docs-mac] DONE!"
