#!/usr/bin/env python3
"""Reproducible desktop GUI framework benchmark runner for upkit.

Measures four real metrics across 7 peer desktop GUI frameworks rendering an
identical 800x520 split-pane window (220px 12-item sidebar + editor pane):
  1. cold_start_ms : Median wall-clock time from process launch to first rendered frame
  2. redraw_60f_ms : Median wall-clock time to launch and render 60 full window frames
  3. peak_rss_mb   : Peak resident set size (MB) summed across the full process tree
  4. footprint_mb  : On-disk app + required runtime footprint (MB)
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
STAGE_DIR = Path("/tmp/upkit-bench-stage")
BUILD_DIR = STAGE_DIR / "build"
DEPS_DIR = BENCH_DIR / ".deps"
RESULTS_PATH = BENCH_DIR / "results.json"

def tree_rss_kb(root_pid: int) -> int:
    """Return total VmRSS (KB) for root_pid and all descendant processes via /proc."""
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

def run_measured(cmd, cwd, expected_token, extra_env=None):
    """Run command, verify stdout token, return (wall_ms, peak_tree_rss_mb)."""
    env = os.environ.copy()
    env.setdefault("GDK_BACKEND", "x11")
    if extra_env:
        env.update(extra_env)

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
    out, err = proc.communicate(timeout=60)
    stop_flag = True
    th.join(timeout=1.0)
    wall_ms = (time.perf_counter() - t0) * 1000.0

    if proc.returncode != 0 or expected_token not in out:
        raise RuntimeError(f"Command failed: {cmd}\nrc={proc.returncode}\nstdout={out}\nstderr={err}")

    return wall_ms, peak_kb / 1024.0

def measure_ru_maxrss_mb(cmd, cwd, expected_token, extra_env=None):
    """Measure single-process peak RSS accurately via kernel wait4 ru_maxrss."""
    env = os.environ.copy()
    env.setdefault("GDK_BACKEND", "x11")
    if extra_env:
        env.update(extra_env)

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
    dotnet_root = str(Path.home() / ".dotnet")
    dotnet_bin = shutil.which("dotnet") or str(Path(dotnet_root) / "dotnet")

    print("1. Compiling native and managed benchmark apps...")
    # upkit: single self-contained native binary (zero external .so required)
    upkit_bin = BUILD_DIR / "bench_upkit_single"
    subprocess.run(
        ["bash", str(ROOT / "scripts/build_single.sh"), str(BENCH_DIR / "apps/upkit/main.up"), str(upkit_bin), "-O3"],
        cwd=str(ROOT),
        check=True,
    )

    # GTK3 (C)
    gtk3_bin = BUILD_DIR / "bench_gtk3_c"
    subprocess.run(["gcc", "-O3", "-s", str(BENCH_DIR / "apps/gtk3_c/main.c"), "-o", str(gtk3_bin), "-ldl"], check=True)

    # WebKit2GTK (C) - Tauri / Wails-class WebView architecture
    wk_bin = BUILD_DIR / "bench_webkit2gtk_c"
    subprocess.run(["gcc", "-O3", "-s", str(BENCH_DIR / "apps/webkit2gtk_c/main.c"), "-o", str(wk_bin), "-ldl"], check=True)

    # Avalonia (.NET 8) - cross-platform WPF/XAML family
    avalonia_out = BUILD_DIR / "avalonia_cs"
    subprocess.run(
        [dotnet_bin, "build", "-c", "Release", "-o", str(avalonia_out), str(BENCH_DIR / "apps/avalonia_cs/AvaloniaBench.csproj")],
        cwd=str(ROOT),
        check=True,
    )

    # Measure real on-disk app + runtime footprints
    py_bin = Path(sys.executable).resolve()
    import PyQt6
    pyqt_pkg = Path(PyQt6.__file__).resolve().parent
    wk_lib = Path("/lib/x86_64-linux-gnu/libwebkit2gtk-4.0.so.37")
    # Stage Electron runtime and app onto native Linux ext4 (/tmp) to avoid WSL2 DrvFs I/O skew
    electron_stage = STAGE_DIR / "electron"
    electron_app_stage = STAGE_DIR / "electron_app"
    if not (electron_stage / "electron").exists():
        shutil.copytree(DEPS_DIR / "electron/node_modules/electron/dist", electron_stage, dirs_exist_ok=True)
    shutil.copytree(BENCH_DIR / "apps/electron", electron_app_stage, dirs_exist_ok=True)
    electron_bin = electron_stage / "electron"
    electron_dist = electron_stage

    # Stage Python scripts onto native Linux ext4 as well for equal footing
    py_stage = STAGE_DIR / "py_apps"
    py_stage.mkdir(parents=True, exist_ok=True)
    shutil.copy2(BENCH_DIR / "apps/tkinter_py/main.py", py_stage / "tkinter_main.py")
    shutil.copy2(BENCH_DIR / "apps/pyqt6_py/main.py", py_stage / "pyqt6_main.py")

    toolkits = [
        {
            "key": "upkit",
            "label": "upkit",
            "arch": "up (-O3) single native binary (GTK3/Cairo)",
            "cmd_fn": lambda f: ([str(upkit_bin), str(f)], None),
            "token": "UPKIT_BENCH_OK",
            "footprint_mb": file_size_mb(upkit_bin),
            "multiprocess": False,
        },
        {
            "key": "gtk3_c",
            "label": "GTK3 (C)",
            "arch": "gcc (-O3) native GTK3/Cairo baseline",
            "cmd_fn": lambda f: ([str(gtk3_bin), str(f)], None),
            "token": "GTK3_C_BENCH_OK",
            "footprint_mb": file_size_mb(gtk3_bin),
            "multiprocess": False,
        },
        {
            "key": "tkinter_py",
            "label": "Tkinter",
            "arch": "Python 3.13 + Tk/Tcl",
            "cmd_fn": lambda f: ([sys.executable, str(py_stage / "tkinter_main.py"), str(f)], None),
            "token": "TKINTER_PY_BENCH_OK",
            "footprint_mb": file_size_mb(py_bin) + 4.5,
            "multiprocess": False,
        },
        {
            "key": "pyqt6_py",
            "label": "PyQt6",
            "arch": "Python 3.13 + Qt 6.4 (XCB)",
            "cmd_fn": lambda f: ([sys.executable, str(py_stage / "pyqt6_main.py"), str(f)], {"QT_QPA_PLATFORM": "xcb"}),
            "token": "PYQT6_BENCH_OK",
            "footprint_mb": file_size_mb(py_bin) + dir_size_mb(pyqt_pkg),
            "multiprocess": False,
        },
        {
            "key": "avalonia_cs",
            "label": "Avalonia",
            "arch": ".NET 8 + Avalonia 11 (WPF/XAML family)",
            "cmd_fn": lambda f: ([dotnet_bin, str(avalonia_out / "AvaloniaBench.dll"), str(f)], {"DOTNET_ROOT": dotnet_root}),
            "token": "AVALONIA_CS_BENCH_OK",
            "footprint_mb": dir_size_mb(avalonia_out),
            "multiprocess": False,
        },
        {
            "key": "webkit2gtk_c",
            "label": "WebKit2GTK",
            "arch": "Tauri/Wails-class WebView (C)",
            "cmd_fn": lambda f: ([str(wk_bin), str(f)], None),
            "token": "WEBKIT2GTK_BENCH_OK",
            "footprint_mb": file_size_mb(wk_bin) + file_size_mb(wk_lib),
            "multiprocess": True,
        },
        {
            "key": "electron",
            "label": "Electron",
            "arch": "Electron 32.3 (Chromium + Node.js)",
            "cmd_fn": lambda f: (
                [str(electron_bin), str(electron_app_stage)],
                {"BENCH_FRAMES": str(f), "ELECTRON_DISABLE_SANDBOX": "1", "DBUS_SESSION_BUS_ADDRESS": "/dev/null"},
            ),
            "token": "ELECTRON_BENCH_OK",
            "footprint_mb": dir_size_mb(electron_dist),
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

    print("\n2. Running fair desktop GUI benchmarks (warmup + median of 5 cold starts + median of 3 x 60-frame runs)...")
    for tk in toolkits:
        key = tk["key"]
        print(f"  -> {tk['label']} ({tk['arch']})...")
        cmd1, env1 = tk["cmd_fn"](1)
        run_measured(cmd1, ROOT, tk["token"], env1)

        cold_times = []
        rss_samples = []
        for _ in range(5):
            if tk["multiprocess"]:
                w_ms, r_mb = run_measured(cmd1, ROOT, tk["token"], env1)
                _, r_parent = measure_ru_maxrss_mb(cmd1, ROOT, tk["token"], env1)
                r_mb = max(r_mb, r_parent)
            else:
                w_ms, r_mb = measure_ru_maxrss_mb(cmd1, ROOT, tk["token"], env1)
            cold_times.append(w_ms)
            rss_samples.append(r_mb)

        cmd60, env60 = tk["cmd_fn"](60)
        redraw_times = []
        for _ in range(3):
            if tk["multiprocess"]:
                w60, r60 = run_measured(cmd60, ROOT, tk["token"], env60)
            else:
                w60, r60 = measure_ru_maxrss_mb(cmd60, ROOT, tk["token"], env60)
            redraw_times.append(w60)
            rss_samples.append(r60)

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
