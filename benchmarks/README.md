# Desktop GUI Framework Benchmarks

This directory contains the complete, auditable source code for every desktop GUI framework compared in the `upkit` benchmark charts in [README.md](../README.md), so every number can be inspected and reproduced independently.

## Directory Layout

```text
benchmarks/
  apps/
    upkit/main.up            upkit (up -O3 single native binary with GTK3/Cairo)
    gtk3_c/main.c            GTK3 (C) lower-bound baseline (gcc -O3)
    tkinter_py/main.py       Tkinter (Python 3.13 + Tk/Tcl)
    pyqt6_py/main.py         PyQt6 (Python 3.13 + Qt 6.4 XCB)
    avalonia_cs/             Avalonia 11 (.NET 8, cross-platform WPF/XAML family)
    webkit2gtk_c/main.c      WebKit2GTK (Tauri/Wails-class native system WebView)
    electron/                Electron 32.3 (Chromium + Node.js desktop app)
  run_benchmarks.up          Reproducible pure-up build, ext4 staging, verification, timing, and tree-RSS runner
  generate_charts.up         Pure-up 960x520 Light and Dark 2x2 log-scale SVG chart generator
  results.json               Latest raw measured results
```

## Fairness Rules

1. **Identical desktop window workload:** Every framework opens a real `800x520` split-pane desktop window containing a `220px` left sidebar with 12 document rows and a right document editor pane, renders `N` full frames (`1` for cold start, `60` for sustained redraw), prints a verified completion token to stdout, and exits cleanly.
2. **Equal filesystem footing (ext4 staging):** On WSL2, `run_benchmarks.up` stages all compiled binaries, Python scripts, and the Electron runtime onto native Linux ext4 (`/tmp/upkit-bench-stage`) before timing so cross-OS `/mnt/c` DrvFs I/O does not penalize larger runtimes like Electron or Avalonia.
3. **Honest multi-process memory accounting:** For single-process toolkits (`upkit`, `GTK3 (C)`, `Tkinter`, `PyQt6`, `Avalonia`), peak RSS is captured via kernel `wait4` (`ru_maxrss`). For multi-process browser/WebView frameworks (`WebKit2GTK`, `Electron`), peak RSS is sampled every `5 ms` across the entire `/proc` process tree (including WebKitWebProcess, Chromium Renderer, and GPU helper processes) so browser memory is never undercounted.
4. **Standard release flags:**
   - `upkit`: `./scripts/build_single.sh ... -O3` (single stripped native executable, zero external `.so`)
   - `GTK3 (C)`, `WebKit2GTK (C)`: `gcc -O3 -s ... -ldl`
   - `Avalonia`: `dotnet build -c Release` on `.NET 8.0`
   - `Tkinter`, `PyQt6`: `python3` (Python 3.13)
   - `Electron`: Electron `32.3.3` (`DBUS_SESSION_BUS_ADDRESS=/dev/null` to avoid container DBus stalls)
5. **App + runtime footprint:** Measures the compiled executable plus required non-OS runtime libraries (`bench_upkit_single` single binary for `upkit`; compiled binary for system-linked C GTK3; `python3` + Tk/PyQt6 packages for Python; Release output directory for Avalonia; binary + `libwebkit2gtk-4.0` for WebKit2GTK; `electron/dist` for Electron).

## Prerequisites for Reproducing All 7 Frameworks

```bash
python3 -m pip install --user --only-binary=:all: "PyQt6==6.4.2" "PyQt6-Qt6==6.4.3"
mkdir -p benchmarks/.deps/electron && (cd benchmarks/.deps/electron && npm init -y && npm install electron@32)
```

## Running

```bash
# Compile, stage on native ext4, run all 7 frameworks, and save benchmarks/results.json
up run benchmarks/run_benchmarks.up

# Regenerate Light and Dark SVG charts in docs/assets/
up run benchmarks/generate_charts.up
```

## Latest Measured Results

Measured on Linux `5.15` (WSL2 x86_64, `DISPLAY=:0` X11, ext4 staged) after 1 warmup run per framework: median of 5 cold starts (`1` frame), median of 3 sustained runs (`60` frames), peak process-tree RSS (`MB`), and app + runtime disk size (`MB`).

| Framework | Architecture | Cold Start (1f) | Render 60 Frames | Peak Tree RSS | App + Runtime Size |
| --- | --- | ---: | ---: | ---: | ---: |
| **upkit** | [`up`](https://github.com/KennethanCeyer/up) (`-O3`) single native binary (GTK3/Cairo) | **355.8 ms** | **310.0 ms** | **42.0 MB** | **0.40 MB** |
| **GTK3 (C)** | `gcc -O3` native GTK3/Cairo baseline | 329.8 ms | 309.6 ms | 39.4 MB | 0.01 MB |
| **Tkinter** | Python 3.13 + Tk/Tcl | 314.1 ms | 406.1 ms | 20.9 MB | 35.71 MB |
| **PyQt6** | Python 3.13 + Qt 6.4 (XCB) | 282.1 ms | 314.9 ms | 49.0 MB | 223.29 MB |
| **WebKit2GTK** | Tauri/Wails-class WebView (C) | 999.5 ms | 1,236.8 ms | 220.8 MB | 63.09 MB |
| **Avalonia** | .NET 8 + Avalonia 11 (WPF/XAML family) | 2,026.3 ms | 1,886.2 ms | 197.4 MB | 105.06 MB |
| **Electron** | Electron 32.3 (Chromium + Node.js) | 1,341.8 ms | 2,364.6 ms | 481.2 MB | 265.04 MB |
