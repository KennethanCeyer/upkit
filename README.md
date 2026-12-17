<p align="center">
  <img src="./docs/assets/logo_dark.svg#gh-dark-mode-only" width="72" alt="upkit icon" />
  <img src="./docs/assets/logo_light.svg#gh-light-mode-only" width="72" alt="upkit icon" />
</p>

<h1 align="center">upkit</h1>

<p align="center">
  A cross-platform native desktop GUI toolkit for <a href="https://uplang.dev">up</a> on Linux, macOS, and Windows.
</p>

<p align="center">
  <a href="https://github.com/KennethanCeyer/upkit/actions/workflows/ci.yml"><img src="https://img.shields.io/github/actions/workflow/status/KennethanCeyer/upkit/ci.yml?branch=main&style=flat&label=CI&labelColor=222222" alt="CI" /></a>
  <a href="https://github.com/KennethanCeyer/upkit/releases"><img src="https://img.shields.io/github/v/release/KennethanCeyer/upkit?style=flat&label=release&labelColor=222222&color=555555" alt="Release" /></a>
  <a href="./LICENSE"><img src="https://img.shields.io/github/license/KennethanCeyer/upkit?style=flat&label=license&labelColor=222222&color=555555" alt="License" /></a>
  <a href="https://upkit.uplang.dev"><img src="https://img.shields.io/badge/docs-upkit.uplang.dev-555555?style=flat&labelColor=222222" alt="Docs" /></a>
</p>

<p align="center">
  <img src="./docs/assets/sample_app_dark.png#gh-dark-mode-only" width="800" alt="Native GTK3 window capture of examples/notes_app.up in dark mode" />
  <img src="./docs/assets/sample_app_light.png#gh-light-mode-only" width="800" alt="Native GTK3 window capture of examples/notes_app.up in light mode" />
</p>

`upkit` renders directly through native OS desktop frameworks (X11/Cairo with GTK3 fallback on Linux, Win32 + DWM on Windows, AppKit on macOS) through `up` C bindings, with no C wrapper build step, no bundled browser engine, and no garbage-collection pauses. Apps compile into a single native binary (from `82 KB` stripped for desktop apps up to `~405 KB` with full optional modules) with window and tray icons, declarative widgets, 88 Light/Dark themes, and optional PTY and embedded JS modules.

## Install

Requires standalone [`up` v0.3.0](https://github.com/KennethanCeyer/up/releases/tag/v0.3.0) (with embedded LLVM 18 + LLD backend — no external Zig or C compiler required):

```bash
curl -fsSL https://raw.githubusercontent.com/KennethanCeyer/up/v0.3.0/install.sh | UP_VERSION=0.3.0 sh
```

Add `upkit` to your `up` project with [upkg](https://upkg.uplang.dev):

```bash
up pkg add upkit
```

Or declare it in `upkg.toml` and run `up pkg install`:

```toml
[toolchain]
up = "0.3.0"

[dependencies]
upkit = "^0.1.0"
```

<details>
<summary>Local development from source</summary>

```bash
git clone https://github.com/KennethanCeyer/upkit.git
cd upkit
up run examples/notes_app.up
```

</details>

## Quick Start

Open a native window with a custom app icon, system tray icon, split sidebar, and monospace editor:

```up
import NativeHost from upkit.platform.native_host

func main() {
    host = NativeHost("native")
    host.setWindowIcon("docs/assets/app_icon.png")
    tray = host.trayCreate("upkit-notes", "docs/assets/app_icon.png", "upkit Notes")

    host.desktopReset()
    host.desktopAddItem("release-notes.md", "docs/   1.4 KB", "# upkit 0.1\nNative desktop UI in up.\n")
    host.desktopAddItem("upkg.toml", "root/   112 B", "[dependencies]\nupkit = \"^0.1.0\"\n")

    host.desktopRun("Notes - upkit", "~/workspace/my-app", "dark", 920, 560, 0, "GTK3 Native   Tray Ready")
    if tray > 0 { host.trayDestroy(tray) }
}
```

Run directly or compile into a single native executable:

```bash
up run main.up
up build -O3 -o dist/notes-app main.up
```

## Benchmarks

Measured on an isolated ephemeral **GCP `n2-standard-8` (Intel Ice Lake Xeon @ 2.60 GHz, 8 vCPU, 31.3 GiB RAM, Ubuntu 24.04.5 LTS under Xvfb, OS page caches dropped; [run 50098335964](https://github.com/KennethanCeyer/up/actions/runs/50098335964))** across 7 desktop GUI frameworks opening an identical `800x520` split-pane window (1 warmup + median of 5 cold starts, median of 5 x 60-frame redraws, and full process-tree Peak RSS; sources and methodology in [benchmarks/](./benchmarks/README.md)):

![GUI Toolkit Benchmarks](./docs/assets/bench_gui_dark.svg#gh-dark-mode-only)
![GUI Toolkit Benchmarks](./docs/assets/bench_gui_light.svg#gh-light-mode-only)

<details>
<summary>Full measured results table on GCP n2-standard-8 (lower is better)</summary>

| Framework | Cold Start (1f) | 60-Frame Render | Peak Tree RSS | App + Runtime Size |
| --- | ---: | ---: | ---: | ---: |
| **`upkit` (`-O3`)** | **29.8 ms** | **43.5 ms** | **7.2 MB** | **0.08 MB** |
| Tkinter (Python 3) | 75.5 ms | 79.8 ms | 22.2 MB | 12.14 MB |
| PyQt6 (Python 3) | 87.7 ms | 98.8 ms | 47.9 MB | 23.73 MB |
| GTK3 (C `-O3`) | 101.0 ms | 130.5 ms | 84.6 MB | 0.01 MB |
| WebKit2GTK (C) | 221.0 ms | 232.3 ms | 316.7 MB | 90.52 MB |
| Avalonia (.NET 8) | 1,084.5 ms | 1,096.2 ms | 160.0 MB | 105.06 MB |
| Electron 32 | 332.1 ms | 1,325.3 ms | 608.2 MB | 265.04 MB |

</details>

## Showcase (`upterm`)

[`upterm`](https://upterm.uplang.dev) is a cross-platform native terminal built on `upkit` with nested splits, 88 live themes, inline media, and native IME support:

<p align="center">
  <img src="./docs/assets/usecase_upterm_dark.png#gh-dark-mode-only" width="800" alt="Native window capture of upterm in dark mode" />
  <img src="./docs/assets/usecase_upterm_light.png#gh-light-mode-only" width="800" alt="Native window capture of upterm in light mode" />
</p>

## Documentation

| Guide | What it covers |
| --- | --- |
| [Sample App Tutorial](./docs/guides/sample_app.md) | Build and package a Light/Dark desktop app |
| [App Icons & System Tray](./docs/guides/icons_and_tray.md) | Window icons, tray icons, and `.png`/`.ico`/`.icns` packaging |
| [Developer Guide](./docs/GUIDE.md) | Reactive state, undo/redo, shortcuts, routing, and theming |
| [Layout & Widgets](./docs/guides/layout_and_widgets.md) | Flexbox, Grid, split panes, virtual scrolling, and command palette |
| [Theming & Media](./docs/guides/theming_and_media.md) | 88 palettes, `.colortheme` files, clipboard media, and lightbox |
| [Native Host & Testing](./docs/guides/native_and_testing.md) | Single-binary builds, optional PTY/JS modules, and headless E2E tests |
| [API Reference](./docs/REFERENCE.md) | Exported modules, classes, enums, and functions |

## License

Released under the [Apache License 2.0](./LICENSE).
