<p align="center">
  <img src="./docs/assets/logo_dark.svg#gh-dark-mode-only" width="72" alt="upkit icon" />
  <img src="./docs/assets/logo_light.svg#gh-light-mode-only" width="72" alt="upkit icon" />
</p>

<h1 align="center">upkit</h1>

<p align="center">
  Desktop GUI toolkit for <a href="https://uplang.dev">up</a> (macOS, Linux, Windows).
</p>

<p align="center">
  <a href="https://github.com/KennethanCeyer/upkit/actions/workflows/ci.yml"><img src="https://img.shields.io/github/actions/workflow/status/KennethanCeyer/upkit/ci.yml?branch=main&style=flat&label=CI&labelColor=222222" alt="CI" /></a>
  <a href="https://github.com/KennethanCeyer/upkit/releases"><img src="https://img.shields.io/github/v/release/KennethanCeyer/upkit?style=flat&label=release&labelColor=222222&color=555555" alt="Release" /></a>
  <a href="./LICENSE"><img src="https://img.shields.io/github/license/KennethanCeyer/upkit?style=flat&label=license&labelColor=222222&color=555555" alt="License" /></a>
  <a href="https://upkit.uplang.dev"><img src="https://img.shields.io/badge/docs-upkit.uplang.dev-555555?style=flat&labelColor=222222" alt="Docs" /></a>
</p>

<p align="center">
  <img src="./docs/assets/sample_app_dark.png#gh-dark-mode-only" width="800" alt="examples/notes_app.up running on macOS in dark mode" />
  <img src="./docs/assets/sample_app_light.png#gh-light-mode-only" width="800" alt="examples/notes_app.up running on macOS in light mode" />
</p>

`upkit` calls OS windowing and drawing APIs directly through `up`'s C FFI (AppKit and CoreGraphics on macOS, X11/Cairo or GTK3 on Linux, Win32 and DWM on Windows). Apps build into a standalone executable without bundling a browser engine.

Included modules:
- Layout solvers: Flexbox, Grid, nested split panes, and virtual lists
- Widgets, form validation, keyboard navigation, and command palette
- Window and system tray icons
- 88 Light/Dark themes and `.colortheme` import
- Headless UI test driver for CI
- Optional PTY (`forkpty` / ConPTY) and embedded JS modules

## Install

Requires [`up` v0.5.11](https://github.com/KennethanCeyer/up/releases/tag/v0.5.11) or later:

```bash
curl -fsSL https://raw.githubusercontent.com/KennethanCeyer/up/v0.5.11/install.sh | UP_VERSION=0.5.11 sh
```

Add `upkit` with [upkg](https://upkg.uplang.dev):

```bash
up pkg add upkit
```

Or declare it in `upkg.toml` and run `up pkg install`:

```toml
[toolchain]
up = "0.5.11"

[dependencies]
upkit = "^0.1.0"
```

<details>
<summary>Run from a local clone</summary>

```bash
git clone https://github.com/KennethanCeyer/upkit.git
cd upkit
up run examples/notes_app.up
```

</details>

## Quick Start

```up
import NativeHost from upkit.platform.native_host

func main() {
    host = NativeHost("native")
    host.setWindowIcon("docs/assets/app_icon.png")
    tray = host.trayCreate("upkit-notes", "docs/assets/app_icon.png", "upkit Notes")

    host.desktopReset()
    host.desktopAddItem("release-notes.md", "docs/   1.4 KB", "# upkit 0.1\nDesktop UI in up.\n")
    host.desktopAddItem("upkg.toml", "root/   112 B", "[dependencies]\nupkit = \"^0.1.0\"\n")

    host.desktopRun("Notes - upkit", "~/workspace/my-app", "dark", 920, 560, 0, "Mono Dark   Tray Ready")
    if tray > 0 { host.trayDestroy(tray) }
}
```

Run it directly or compile a release binary:

```bash
up run main.up
up build -O3 -o dist/notes-app main.up
```

## Benchmarks

Each toolkit opens the same `800x520` split-pane window on an isolated GCP `n2-standard-8` VM (Ubuntu 24.04.5 LTS, Xvfb, page caches dropped; [CI run 50098335964](https://github.com/KennethanCeyer/up/actions/runs/50098335964)). Numbers are medians of 5 runs after 1 warmup. Benchmark sources and scripts are in [benchmarks/](./benchmarks/README.md).

![GUI Toolkit Benchmarks](./docs/assets/bench_gui_dark.svg#gh-dark-mode-only)
![GUI Toolkit Benchmarks](./docs/assets/bench_gui_light.svg#gh-light-mode-only)

<details>
<summary>Results table (lower is better)</summary>

| Framework | Cold Start (1f) | 60 Frame Render | Peak Tree RSS | App + Runtime Size |
| --- | ---: | ---: | ---: | ---: |
| **`upkit` (`-O3`)** | **29.8 ms** | **43.5 ms** | **7.2 MB** | **0.08 MB** |
| Tkinter (Python 3) | 75.5 ms | 79.8 ms | 22.2 MB | 12.14 MB |
| PyQt6 (Python 3) | 87.7 ms | 98.8 ms | 47.9 MB | 23.73 MB |
| GTK3 (C `-O3`) | 101.0 ms | 130.5 ms | 84.6 MB | 0.01 MB |
| WebKit2GTK (C) | 221.0 ms | 232.3 ms | 316.7 MB | 90.52 MB |
| Avalonia (.NET 8) | 1,084.5 ms | 1,096.2 ms | 160.0 MB | 105.06 MB |
| Electron 32 | 332.1 ms | 1,325.3 ms | 608.2 MB | 265.04 MB |

</details>

## Built with `upkit`

[`upterm`](https://upterm.uplang.dev) is a terminal emulator built on `upkit` with split panes, 88 themes, inline media previews, and IME support. Captured on macOS:

<p align="center">
  <img src="./docs/assets/usecase_upterm_dark.png#gh-dark-mode-only" width="800" alt="upterm running on macOS in dark mode" />
  <img src="./docs/assets/usecase_upterm_light.png#gh-light-mode-only" width="800" alt="upterm running on macOS in light mode" />
</p>

## Docs

| Guide | Topic |
| --- | --- |
| [Sample App](./docs/guides/sample_app.md) | Build and package the Notes example |
| [Icons & System Tray](./docs/guides/icons_and_tray.md) | Window icons, tray icons, and OS icon files |
| [Developer Guide](./docs/GUIDE.md) | State store, undo/redo, shortcuts, routing, theming |
| [Layout & Widgets](./docs/guides/layout_and_widgets.md) | Flexbox, Grid, splits, virtual lists, command palette |
| [Theming & Media](./docs/guides/theming_and_media.md) | 88 themes, `.colortheme`, inline media, lightbox |
| [Native Host & Testing](./docs/guides/native_and_testing.md) | Single-binary builds, PTY/JS modules, headless tests |
| [API Reference](./docs/REFERENCE.md) | Exported modules, classes, and functions |

## License

Apache License 2.0. See [LICENSE](./LICENSE).
