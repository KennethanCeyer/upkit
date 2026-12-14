<p align="center">
  <img src="./docs/assets/logo_dark.svg#gh-dark-mode-only" width="449" alt="upkit logo" />
  <img src="./docs/assets/logo_light.svg#gh-light-mode-only" width="449" alt="upkit logo" />
</p>

<p align="center">
  A cross-platform native GUI toolkit written in <a href="https://github.com/KennethanCeyer/up"><code>up</code></a> for Windows, Linux, and macOS.
</p>

`upkit` builds native desktop apps in [`up`](https://github.com/KennethanCeyer/up) without bundling a browser engine. It provides native OS windows (GTK3 + Cairo on Linux, Win32 + DWM on Windows), window and system tray icons, declarative widgets, 88 Light and Dark themes, native OS [pseudo-terminals](https://en.wikipedia.org/wiki/Pseudoterminal), an embedded JavaScript engine, and a headless test driver.

<p align="center">
  <img src="./docs/assets/sample_app_dark.png#gh-dark-mode-only" width="820" alt="Real native GTK3 window capture of examples/notes_app.up in dark mode" />
  <img src="./docs/assets/sample_app_light.png#gh-light-mode-only" width="820" alt="Real native GTK3 window capture of examples/notes_app.up in light mode" />
</p>

<p align="center">
  Real native GTK3 window capture of <a href="./examples/notes_app.up">examples/notes_app.up</a>. Follow the <a href="./docs/guides/sample_app.md">Sample App Tutorial</a> or the <a href="./docs/guides/icons_and_tray.md">App Icons &amp; System Tray Guide</a>.
</p>

## Quick Example

Open a native desktop window with an OS titlebar, custom app icon, system tray icon, split sidebar, and monospace editor:

```up
import NativeHost from upkit.platform.native_host

func main() {
    host = NativeHost("native")
    host.setWindowIcon("docs/assets/app_icon.png")
    tray = host.trayCreate("upkit-notes", "docs/assets/app_icon.png", "upkit Notes")

    host.desktopReset()
    host.desktopAddItem("release-notes.md", "docs/   1.4 KB", "# upkit 0.1\nNative desktop UI in up.\n")
    host.desktopAddItem("upkg.toml", "root/   112 B", "[dependencies]\nupkit = \"../upkit\"\n")

    host.desktopRun("Notes — upkit", "~/workspace/upkit", "dark", 920, 560, 0, "GTK3 Native   Tray Ready")
    if tray > 0 { host.trayDestroy(tray) }
}
```

Run the bundled native sample app directly:

```bash
up run examples/notes_app.up
```

For step-by-step project setup, Light/Dark switching, window icons, and system tray usage, see the [Sample App Tutorial](./docs/guides/sample_app.md) and [App Icons & System Tray Guide](./docs/guides/icons_and_tray.md).

## Installation

Install the native runtime bridge (requires [Zig](https://github.com/ziglang/zig) and `git`, plus [`up`](https://github.com/KennethanCeyer/up) to build and run apps):

```bash
curl -fsSL https://raw.githubusercontent.com/KennethanCeyer/upkit/main/install.sh | sh
```

With `wget`:

```bash
wget -qO- https://raw.githubusercontent.com/KennethanCeyer/upkit/main/install.sh | sh
```

Clone `upkit` beside your project and declare it in `upkg.toml`:

```toml
[dependencies]
upkit = "../upkit"
```

Verify your checkout locally:

```bash
git clone https://github.com/KennethanCeyer/upkit.git
cd upkit
./native/build_native.sh
up test tests/
```

## Benchmarks

Measured across 7 desktop GUI toolkits and architectures opening an identical `800x520` split-pane window (12-item sidebar + editor pane) on Linux x86_64 (`DISPLAY=:0`). Every competitor's full source code, build flags, and reproducible runner are published in [benchmarks/](./benchmarks/README.md).

![GUI Toolkit Benchmarks](./docs/assets/bench_gui_dark.svg#gh-dark-mode-only)
![GUI Toolkit Benchmarks](./docs/assets/bench_gui_light.svg#gh-light-mode-only)

<details>
<summary><strong>Full Measured Results</strong> (median of 5 cold starts, median of 3 x 60-frame runs, full process-tree Peak RSS)</summary>

| Toolkit | Architecture | Cold Start (1f) | Render 60 Frames | Peak Tree RSS | App + Runtime Size |
| --- | --- | ---: | ---: | ---: | ---: |
| **upkit** | [`up`](https://github.com/KennethanCeyer/up) (`-O3`) + native GTK3/Cairo | **329.8 ms** | **330.0 ms** | **47.0 MB** | **0.63 MB** |
| **GTK3 (C)** | `gcc -O3` + GTK3/Cairo | 344.5 ms | 287.6 ms | 39.1 MB | 0.02 MB |
| **SDL2 (C)** | `gcc -O3` + SDL2 | 524.9 ms | 569.5 ms | 119.5 MB | 0.02 MB |
| **Tkinter** | Python 3.13 + Tk/Tcl | 316.9 ms | 334.4 ms | 39.1 MB | 35.71 MB |
| **Pygame** | Python 3.13 + SDL2 | 589.9 ms | 633.8 ms | 44.0 MB | 47.84 MB |
| **WebKit2GTK** | Tauri/Wails-class WebView (C) | 718.0 ms | 966.3 ms | 221.3 MB | 63.10 MB |
| **Chromium** | Electron-class Node + Chromium | 880.6 ms | 1,833.7 ms | 522.1 MB | 538.88 MB |

</details>

See [benchmarks/README.md](./benchmarks/README.md) for fairness rules, process-tree RSS methodology, and reproduction commands.

## Use Case: upterm

[`upterm`](https://github.com/KennethanCeyer/upterm) is a cross-platform native desktop terminal built on `upkit` for Windows, Linux, and macOS.

<p align="center">
  <img src="./docs/assets/usecase_upterm_dark.png#gh-dark-mode-only" width="820" alt="Real native GTK3+Cairo window capture of upterm in dark mode" />
  <img src="./docs/assets/usecase_upterm_light.png#gh-light-mode-only" width="820" alt="Real native GTK3+Cairo window capture of upterm in light mode" />
</p>

- **Native window chrome and nested splits:** Uses `upkit`'s CSD titlebar, `uiTabBar`, `uiSplitView`, and `layoutComputeSplit` with zero browser engine.
- **Cross-platform shells:** Connects to `zsh`, `bash`, [PowerShell](https://github.com/PowerShell/PowerShell), CMD, and [WSL](https://github.com/microsoft/WSL) via `NativeHost` (POSIX `forkpty` and Windows ConPTY).
- **88 themes and app icons:** Uses `ThemeRegistry` plus `.colortheme` files and `appSetAppIcon` presets.
- **In-process JS plugins:** Runs `@` commands and extensions through `FastJsRuntime` ([JavaScriptCore](https://en.wikipedia.org/wiki/WebKit#JavaScriptCore) FTL JIT with [V8](https://github.com/v8/v8) fallback).

## Documentation

| Guide | What it covers |
| --- | --- |
| [Sample App Tutorial](./docs/guides/sample_app.md) | Build and run a real native Light/Dark desktop app step by step |
| [App Icons & System Tray](./docs/guides/icons_and_tray.md) | Window icons, system tray icons, `.png`/`.ico`/`.icns` packaging, and Remix Icons |
| [Developer Guide](./docs/GUIDE.md) | Reactive state, undo/redo, layouts, shortcuts, routing, and theming |
| [Layout and Widgets](./docs/guides/layout_and_widgets.md) | Flexbox, Grid, recursive split panes, virtual scrolling, forms, and command palette |
| [Theming and Media](./docs/guides/theming_and_media.md) | 88 built-in palettes, `.colortheme` files, clipboard media, and lightbox zoom |
| [Native Host and Testing](./docs/guides/native_and_testing.md) | Building the native C bridge, PTY control, embedded JS, and headless E2E tests |
| [GUI Benchmarks](./benchmarks/README.md) | Full benchmark source code, fairness rules, and reproduction steps |
| [API Reference](./docs/REFERENCE.md) | Exported modules, classes, enums, and function signatures |

## Security and Limitations

> [!WARNING]
> **Native FFI, PTY, and embedded JavaScript boundaries.** `upkit` loads a native C library via dynamic [FFI](https://en.wikipedia.org/wiki/Foreign_function_interface), spawns OS pseudo-terminals, and evaluates JavaScript inside the host process.

- **Process and filesystem access:** PTY sessions spawned through `NativeHost` inherit host user permissions; validate user input and shell arguments.
- **Embedded JavaScript isolation:** `FastJsRuntime` catches JavaScript exceptions to prevent host crashes, but is not an OS-level sandbox for untrusted code.
- **No warranty:** `upkit` is built on the experimental [`up`](https://github.com/KennethanCeyer/up) toolchain and is provided as-is without warranty or liability.

## License

`upkit` is released under the [Apache License 2.0](LICENSE).
