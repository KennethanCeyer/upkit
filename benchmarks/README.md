# GUI Toolkit Benchmarks

This directory contains the complete, auditable source code for every GUI toolkit compared in the `upkit` benchmark charts in [README.md](../README.md), so every number can be inspected and reproduced independently.

## Directory Layout

```text
benchmarks/
  apps/
    upkit/main.up           upkit (up -O3 + native GTK3/Cairo bridge)
    gtk3_c/main.c           C reference (gcc -O3 + GTK3/Cairo)
    sdl2_c/main.c           C reference (gcc -O3 + SDL2)
    webkit2gtk_c/main.c     Tauri/Wails-class system WebView (gcc -O3 + GTK3 + WebKit2GTK)
    tkinter_py/main.py      Python 3.13 stdlib Tkinter (Tk/Tcl)
    pygame_py/main.py       Python 3.13 + Pygame (SDL2)
    chromium_node/main.mjs  Electron-class Node.js + Chromium runtime
  run_benchmarks.py         Reproducible build, verification, timing, and tree-RSS runner
  generate_charts.py        up-style 960x520 Light and Dark 2x2 log-scale SVG chart generator
  results.json              Latest raw measured results
```

## Fairness Rules

1. **Identical window workload:** Every app opens a real `800x520` split-pane window containing a `220px` left sidebar with 12 document rows and a right document editor pane, renders `N` full frames (`1` for cold start, `60` for sustained frame redraw), prints a verified completion token to stdout, and exits cleanly.
2. **Honest multi-process memory accounting:** For single-process native toolkits (`upkit`, `GTK3 (C)`, `SDL2 (C)`, `Tkinter`, `Pygame`), peak RSS is captured via kernel `wait4` (`ru_maxrss`). For multi-process browser/WebView engines (`WebKit2GTK`, `Chromium`), peak RSS is sampled every `5 ms` across the entire `/proc` process tree (including WebKitWebProcess, WebKitNetworkProcess, Chromium Renderer, and GPU helper processes) so browser memory is not undercounted.
3. **Standard release flags:**
   - `upkit`: `up build -O3` (linked at runtime to `native/libupkit_native.so`)
   - `GTK3 (C)`, `SDL2 (C)`, `WebKit2GTK (C)`: `gcc -O3 ... -ldl`
   - `Tkinter`, `Pygame`: `python3` (Python 3.13)
   - `Chromium (Node)`: `node` + headless Chromium (`playwright`)
4. **App + runtime footprint:** Measures the compiled executable plus required non-OS runtime libraries/engines (`bench_upkit` + `libupkit_native.so` for `upkit`; compiled binary for system-linked C GTK3/SDL2; binary + `libwebkit2gtk-4.0` for WebKit2GTK; `python3` + Tk/Pygame runtime for Python; `node` + bundled Chromium runtime for Electron-class).

## Running

```bash
# Build all native binaries, run benchmarks, and update benchmarks/results.json
python3 benchmarks/run_benchmarks.py

# Regenerate Light and Dark SVG charts in docs/assets/
python3 benchmarks/generate_charts.py
```

## Latest Measured Results

Measured on Linux `5.15` (WSL2 x86_64, `DISPLAY=:0` X11) after 1 warmup run per toolkit: median of 5 cold starts (`1` frame), median of 3 sustained runs (`60` frames), peak tree RSS (`MB`), and app + runtime disk size (`MB`).

| Toolkit | Architecture | Cold Start (1f) | Render 60 Frames | Peak Tree RSS | App + Runtime Size |
| --- | --- | ---: | ---: | ---: | ---: |
| **upkit** | [`up`](https://github.com/KennethanCeyer/up) (`-O3`) + native GTK3/Cairo | **329.8 ms** | **330.0 ms** | **47.0 MB** | **0.63 MB** |
| **GTK3 (C)** | `gcc -O3` + GTK3/Cairo | 344.5 ms | 287.6 ms | 39.1 MB | 0.02 MB |
| **SDL2 (C)** | `gcc -O3` + SDL2 | 524.9 ms | 569.5 ms | 119.5 MB | 0.02 MB |
| **Tkinter** | Python 3.13 + Tk/Tcl | 316.9 ms | 334.4 ms | 39.1 MB | 35.71 MB |
| **Pygame** | Python 3.13 + SDL2 | 589.9 ms | 633.8 ms | 44.0 MB | 47.84 MB |
| **WebKit2GTK** | Tauri/Wails-class WebView (C) | 718.0 ms | 966.3 ms | 221.3 MB | 63.10 MB |
| **Chromium** | Electron-class Node + Chromium | 880.6 ms | 1,833.7 ms | 522.1 MB | 538.88 MB |
