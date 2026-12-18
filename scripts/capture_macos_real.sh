#!/usr/bin/env bash
set -euo pipefail

# Capture real live macOS AppKit NSWindow screenshots via screencapture -x -l <CGWindowID>.
# Must be run on a macOS Aqua GUI session (e.g. mac-runner federation host).

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT_DIR"

if [ "$(uname -s)" != "Darwin" ]; then
  echo "error: scripts/capture_macos_real.sh must run on macOS (Darwin)"
  exit 1
fi

export PATH="$HOME/.local/bin:/opt/homebrew/bin:/usr/local/bin:$PATH"
mkdir -p /tmp/upkit_mac_shots dist

echo "[upkit-mac] 1/5 compiling real macOS AppKit binaries..."
up build -O2 --no-cache -o dist/notes_app_mac examples/notes_app.up
up build -O2 --no-cache -o dist/mac_showcase_mac examples/mac_showcase_capture.up

echo "[upkit-mac] 2/5 building CGWindowID helper..."
cat > /tmp/upkit_wid.swift <<'SWIFT'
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
swiftc -O /tmp/upkit_wid.swift -o /tmp/upkit_wid

capture_pid_window() {
  local out_png="$1"
  local app_pid="$2"
  local wid=""
  for _ in $(seq 1 60); do
    wid="$(/tmp/upkit_wid "$app_pid" 2>/dev/null || true)"
    [ -n "$wid" ] && break
    sleep 0.1
  done
  if [ -z "$wid" ]; then
    echo "ERROR: failed to find on-screen NSWindow for pid=$app_pid ($out_png)" >&2
    return 1
  fi
  sleep 0.55
  screencapture -x -l "$wid" "$out_png"
  if [ ! -s "$out_png" ]; then
    echo "ERROR: screencapture produced empty file $out_png" >&2
    return 1
  fi
  echo "  captured $out_png (wid=$wid)"
}

echo "[upkit-mac] 3/5 capturing live macOS Notes app (sample_app + selected)..."
for MODE in dark light; do
  UPKIT_THEME_MODE="$MODE" UPKIT_ACTIVE_IDX=0 UPKIT_AUTO_CLOSE_MS=4000 ./dist/notes_app_mac >/dev/null 2>&1 &
  PID=$!
  capture_pid_window "/tmp/upkit_mac_shots/sample_app_${MODE}.png" "$PID"
  wait "$PID" 2>/dev/null || true

  UPKIT_THEME_MODE="$MODE" UPKIT_ACTIVE_IDX=3 UPKIT_AUTO_CLOSE_MS=4000 ./dist/notes_app_mac >/dev/null 2>&1 &
  PID=$!
  capture_pid_window "/tmp/upkit_mac_shots/guide_sample_selected_${MODE}.png" "$PID"
  wait "$PID" 2>/dev/null || true
done

echo "[upkit-mac] 4/5 capturing live macOS Showcase windows (widgets, themes, media)..."
for MODE in dark light; do
  for SCENE in widgets themes media; do
    ./dist/mac_showcase_mac "$SCENE" "$MODE" 4000 >/dev/null 2>&1 &
    PID=$!
    capture_pid_window "/tmp/upkit_mac_shots/guide_${SCENE}_${MODE}.png" "$PID"
    wait "$PID" 2>/dev/null || true
  done
done

echo "[upkit-mac] 5/5 cropping real header close-ups, syncing real upterm macOS capture, and resizing cleanly..."
python3 - <<'PY'
import os, shutil, subprocess
from PIL import Image

shots = "/tmp/upkit_mac_shots"

def save_clean(src, dst_docs, dst_web, max_w=1600):
    im = Image.open(src).convert("RGBA")
    if im.width > max_w:
        nh = int(round(im.height * (max_w / im.width)))
        im = im.resize((max_w, nh), Image.Resampling.LANCZOS)
    im.save(dst_docs, "PNG", optimize=True)
    shutil.copy2(dst_docs, dst_web)
    print(f"  wrote {dst_docs} ({im.width}x{im.height}, {os.path.getsize(dst_docs)} B)")

for mode in ("dark", "light"):
    for name in ("sample_app", "guide_sample_selected", "guide_widgets", "guide_themes", "guide_media"):
        src = os.path.join(shots, f"{name}_{mode}.png")
        save_clean(src, f"docs/assets/{name}_{mode}.png", f"website/public/images/{name}_{mode}.png", max_w=1600)

    # Crop real titlebar close-up directly from the captured live macOS Notes window
    full = Image.open(os.path.join(shots, f"sample_app_{mode}.png")).convert("RGBA")
    # Include the macOS window top frame + 44pt unified titlebar (approx top 16% of window capture including Aqua shadow padding)
    crop_h = max(140, int(full.height * 0.21))
    hdr = full.crop((0, 0, full.width, crop_h))
    if hdr.width > 1600:
        nh = int(round(hdr.height * (1600 / hdr.width)))
        hdr = hdr.resize((1600, nh), Image.Resampling.LANCZOS)
    dst_d = f"docs/assets/guide_icon_header_{mode}.png"
    dst_w = f"website/public/images/guide_icon_header_{mode}.png"
    hdr.save(dst_d, "PNG", optimize=True)
    shutil.copy2(dst_d, dst_w)
    print(f"  wrote {dst_d} ({hdr.width}x{hdr.height}, {os.path.getsize(dst_d)} B)")

    # Sync real macOS Aqua capture of upterm (captured from /Applications/upterm.app on mac-runner)
    upterm_candidates = [
        os.path.expanduser(f"~/workspace/upterm/docs/assets/feat_split_{mode}.webp"),
        os.path.expanduser(f"~/repos/upterm/docs/assets/feat_split_{mode}.webp"),
        os.path.abspath(f"../upterm/docs/assets/feat_split_{mode}.webp"),
    ]
    for cand in upterm_candidates:
        if os.path.exists(cand):
            im = Image.open(cand).convert("RGBA")
            if im.width > 1600:
                nh = int(round(im.height * (1600 / im.width)))
                im = im.resize((1600, nh), Image.Resampling.LANCZOS)
            dst_d = f"docs/assets/usecase_upterm_{mode}.png"
            dst_w = f"website/public/images/usecase_upterm_{mode}.png"
            im.save(dst_d, "PNG", optimize=True)
            shutil.copy2(dst_d, dst_w)
            print(f"  synced real macOS upterm {cand} -> {dst_d} ({im.width}x{im.height}, {os.path.getsize(dst_d)} B)")
            break
PY

rm -f dist/notes_app_mac dist/mac_showcase_mac /tmp/upkit_wid /tmp/upkit_wid.swift
echo "[upkit-mac] DONE!"
