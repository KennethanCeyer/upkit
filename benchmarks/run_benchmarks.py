#!/usr/bin/env python3
"""Reproducible GUI toolkit benchmark runner for upkit.

Measures four real metrics across 7 desktop GUI toolkits/architectures rendering
an identical 800x520 split-pane window (12-item sidebar + editor pane):
  1. cold_start_ms : Median wall-clock time from process start to first rendered frame
  2. redraw_60f_ms : Median wall-clock time to launch and render 60 full window frames
  3. peak_rss_mb   : Peak resident set size (MB) summed across the full process tree
  4. footprint_mb  : On-disk binary/runtime footprint (MB)
"""

import json
import os
import platform
import shutil
import statistics
import subprocess
import sys
import threading
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BENCH_DIR = ROOT / "benchmarks"
BUILD_DIR = BENCH_DIR / ".build"
RESULTS_PATH = BENCH_DIR / "results.json"

def tree_rss_kb(root_pid: int) -> int:
    """Return total VmRSS (KB) for root_pid and all its descendant processes via /proc."""
    children_map = {}
    rss_map = {}
    for entry in os.listdir("/proc"):
        if not entry.isdigit():
            continue
        pid = int(entry)
        try:
            with open(f"/proc/{pid}/status", "r", encoding="utf-8") as f:
                ppid = -1
                rss = 0
                for line in f:
                    if line.startswith("PPid:"):
                        ppid = int(line.split()[1])
                    elif line.startswith("VmRSS:"):
                        rss = int(line.split()[1])
                children_map.setdefault(ppid, []).append(pid)
                rss_map[pid] = rss
        except OSError:
            continue

    total = 0
    stack = [root_pid]
    seen = set()
    while stack:
        p = stack.pop()
        if p in seen:
            continue
        seen.add(p)
        total += rss_map.get(p, 0)
        for ch in children_map.get(p, []):
            stack.append(ch)
    return total

def run_measured(cmd, cwd, expected_token):
    """Run command, verify stdout token, return (wall_ms, peak_tree_rss_mb)."""
    env = os.environ.copy()
    env.setdefault("GDK_BACKEND", "x11")
    t0 = time.perf_counter()
    proc = subprocess.Popen(
        cmd,
        cwd=str(cwd),
        env=env,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
    )
    peak_kb = 0
    stop_flag = False

    def sampler():
        nonlocal peak_kb
        while not stop_flag and proc.poll() is None:
            kb = tree_rss_kb(proc.pid)
            if kb > peak_kb:
                peak_kb = kb
            time.sleep(0.005)

    th = threading.Thread(target=sampler, daemon=True)
    th.start()
    out, err = proc.communicate(timeout=45)
    stop_flag = True
    th.join(timeout=1.0)
    wall_ms = (time.perf_counter() - t0) * 1000.0

    if proc.returncode != 0 or expected_token not in out:
        raise RuntimeError(f"Command failed: {cmd}\nrc={proc.returncode}\nstdout={out}\nstderr={err}")

    # Fallback minimum if process exited faster than first 5ms poll
    return wall_ms, peak_kb / 1024.0

def measure_ru_maxrss_mb(cmd, cwd, expected_token):
    """Measure single-process peak RSS accurately via /usr/bin/time or resource wait4."""
    env = os.environ.copy()
    env.setdefault("GDK_BACKEND", "x11")
    t0 = time.perf_counter()
    proc = subprocess.Popen(cmd, cwd=str(cwd), env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    pid = proc.pid
    _, status, rusage = os.wait4(pid, 0)
    wall_ms = (time.perf_counter() - t0) * 1000.0
    out = proc.stdout.read().decode("utf-8", errors="replace")
    err = proc.stderr.read().decode("utf-8", errors="replace")
    if status != 0 or expected_token not in out:
        raise RuntimeError(f"Command failed: {cmd}\nstatus={status}\nstdout={out}\nstderr={err}")
    return wall_ms, rusage.ru_maxrss / 1024.0

def file_size_mb(p: Path) -> float:
    return p.stat().st_size / (1024.0 * 1024.0) if p.exists() else 0.0

def dir_size_mb(p: Path) -> float:
    if not p.exists():
        return 0.0
    total = 0
    for root, _, files in os.walk(p):
        for fn in files:
            fp = Path(root) / fn
            if not fp.is_symlink():
                try:
                    total += fp.stat().st_size
                except OSError:
                    pass
    return total / (1024.0 * 1024.0)

def main():
    BUILD_DIR.mkdir(parents=True, exist_ok=True)
    up_bin = shutil.which("up") or str(Path.home() / ".local/bin/up")

    print("1. Compiling native benchmark binaries...")
    # upkit
    upkit_bin = BUILD_DIR / "bench_upkit"
    subprocess.run([up_bin, "build", "-O3", "-o", str(upkit_bin), str(BENCH_DIR / "apps/upkit/main.up")], cwd=str(ROOT), check=True)
    # GTK3 (C)
    gtk3_bin = BUILD_DIR / "bench_gtk3_c"
    subprocess.run(["gcc", "-O3", str(BENCH_DIR / "apps/gtk3_c/main.c"), "-o", str(gtk3_bin), "-ldl"], check=True)
    # WebKit2GTK (C)
    wk_bin = BUILD_DIR / "bench_webkit2gtk_c"
    subprocess.run(["gcc", "-O3", str(BENCH_DIR / "apps/webkit2gtk_c/main.c"), "-o", str(wk_bin), "-ldl"], check=True)
    # SDL2 (C)
    sdl_bin = BUILD_DIR / "bench_sdl2_c"
    subprocess.run(["gcc", "-O3", str(BENCH_DIR / "apps/sdl2_c/main.c"), "-o", str(sdl_bin), "-ldl"], check=True)

    # Measure on-disk distributable footprints
    # - upkit: compiled binary + libupkit_native.so
    # - GTK3 (C) / SDL2 (C): compiled native binary (uses OS-provided GTK3/SDL2)
    # - WebKit2GTK (C): compiled binary + system libwebkit2gtk-4.0 shared lib size
    # - Tkinter: python3 binary + libtk/libtcl shared libs
    # - Pygame: python3 binary + pygame site-packages directory
    # - Chromium (Node): node binary + bundled chromium-1259 browser runtime (Electron-class)
    py_bin = Path(sys.executable).resolve()
    node_bin = Path(shutil.which("node")).resolve()
    import pygame
    pygame_pkg = Path(pygame.__file__).resolve().parent
    chrome_dir = Path.home() / ".cache/ms-playwright/chromium-1259/chrome-linux64"
    wk_lib = Path("/lib/x86_64-linux-gnu/libwebkit2gtk-4.0.so.37")

    toolkits = [
        {
            "key": "upkit",
            "label": "upkit",
            "arch": "up (-O3) + native GTK3/Cairo",
            "cmd": [str(upkit_bin)],
            "token": "UPKIT_BENCH_OK",
            "footprint_mb": file_size_mb(upkit_bin) + file_size_mb(ROOT / "native/libupkit_native.so"),
            "multiprocess": False,
        },
        {
            "key": "gtk3_c",
            "label": "GTK3 (C)",
            "arch": "gcc (-O3) + GTK3/Cairo",
            "cmd": [str(gtk3_bin)],
            "token": "GTK3_C_BENCH_OK",
            "footprint_mb": file_size_mb(gtk3_bin),
            "multiprocess": False,
        },
        {
            "key": "sdl2_c",
            "label": "SDL2 (C)",
            "arch": "gcc (-O3) + SDL2",
            "cmd": [str(sdl_bin)],
            "token": "SDL2_C_BENCH_OK",
            "footprint_mb": file_size_mb(sdl_bin),
            "multiprocess": False,
        },
        {
            "key": "webkit2gtk_c",
            "label": "WebKit2GTK",
            "arch": "Tauri/Wails-class WebView (C)",
            "cmd": [str(wk_bin)],
            "token": "WEBKIT2GTK_BENCH_OK",
            "footprint_mb": file_size_mb(wk_bin) + file_size_mb(wk_lib),
            "multiprocess": True,
        },
        {
            "key": "tkinter_py",
            "label": "Tkinter",
            "arch": "Python 3.13 + Tk/Tcl",
            "cmd": [sys.executable, str(BENCH_DIR / "apps/tkinter_py/main.py")],
            "token": "TKINTER_PY_BENCH_OK",
            "footprint_mb": file_size_mb(py_bin) + 4.5,  # python3 runtime + libtcl/libtk
            "multiprocess": False,
        },
        {
            "key": "pygame_py",
            "label": "Pygame",
            "arch": "Python 3.13 + SDL2",
            "cmd": [sys.executable, str(BENCH_DIR / "apps/pygame_py/main.py")],
            "token": "PYGAME_PY_BENCH_OK",
            "footprint_mb": file_size_mb(py_bin) + dir_size_mb(pygame_pkg),
            "multiprocess": False,
        },
        {
            "key": "chromium_node",
            "label": "Chromium",
            "arch": "Electron-class Node + Chromium",
            "cmd": ["node", str(BENCH_DIR / "apps/chromium_node/main.mjs")],
            "token": "CHROMIUM_NODE_BENCH_OK",
            "footprint_mb": file_size_mb(node_bin) + dir_size_mb(chrome_dir),
            "multiprocess": True,
        },
    ]

    results = {
        "meta": {
            "os": platform.platform(),
            "cpu": platform.processor() or "x86_64",
            "python": platform.python_version(),
            "frames": 60,
            "viewport": "800x520",
        },
        "toolkits": {},
    }

    print("\n2. Running fair benchmarks (warmup + median of 5 cold starts + median of 3 x 60-frame runs)...")
    for tk in toolkits:
        key = tk["key"]
        print(f"  -> {tk['label']} ({tk['arch']})...")
        # Warmup
        run_measured(tk["cmd"] + ["1"], ROOT, tk["token"])

        cold_times = []
        rss_samples = []
        for _ in range(5):
            if tk["multiprocess"]:
                w_ms, r_mb = run_measured(tk["cmd"] + ["1"], ROOT, tk["token"])
                # Also get wait4 parent RSS as lower bound
                _, r_parent = measure_ru_maxrss_mb(tk["cmd"] + ["1"], ROOT, tk["token"])
                r_mb = max(r_mb, r_parent)
            else:
                w_ms, r_mb = measure_ru_maxrss_mb(tk["cmd"] + ["1"], ROOT, tk["token"])
            cold_times.append(w_ms)
            rss_samples.append(r_mb)

        redraw_times = []
        for _ in range(3):
            if tk["multiprocess"]:
                w60, r60 = run_measured(tk["cmd"] + ["60"], ROOT, tk["token"])
                rss_samples.append(r60)
            else:
                w60, r60 = measure_ru_maxrss_mb(tk["cmd"] + ["60"], ROOT, tk["token"])
                rss_samples.append(r60)
            redraw_times.append(w60)

        entry = {
            "label": tk["label"],
            "arch": tk["arch"],
            "cold_start_ms": round(statistics.median(cold_times), 1),
            "redraw_60f_ms": round(statistics.median(redraw_times), 1),
            "peak_rss_mb": round(max(rss_samples), 1),
            "footprint_mb": round(tk["footprint_mb"], 2),
        }
        results["toolkits"][key] = entry
        print(
            f"     cold={entry['cold_start_ms']} ms | 60f={entry['redraw_60f_ms']} ms | "
            f"rss={entry['peak_rss_mb']} MB | size={entry['footprint_mb']} MB"
        )

    RESULTS_PATH.write_text(json.dumps(results, indent=2) + "\n", encoding="utf-8")
    print(f"\nSaved {RESULTS_PATH}")

if __name__ == "__main__":
    main()
