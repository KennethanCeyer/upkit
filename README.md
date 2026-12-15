<p align="center">
  <img src="./docs/assets/logo_dark.svg#gh-dark-mode-only" width="449" alt="upkit logo" />
  <img src="./docs/assets/logo_light.svg#gh-light-mode-only" width="449" alt="upkit logo" />
</p>

<p align="center">
  A cross-platform native GUI toolkit written in <a href="https://github.com/KennethanCeyer/up"><code>up</code></a> for Windows, Linux, and macOS.
</p>

`upkit` compiles desktop applications in [`up`](https://github.com/KennethanCeyer/up) directly to native OS windows (GTK3 + Cairo on Linux, Win32 + DWM on Windows, AppKit on macOS) using `up`'s built-in `import c` ABI layer, with zero C wrapper files, no bundled browser engine, and no garbage collection pauses. Apps compile into a single self-contained native binary with custom window icons, system tray icons, declarative widgets, 88 Light and Dark themes, optional [pseudo-terminal](https://en.wikipedia.org/wiki/Pseudoterminal) and embedded JavaScript modules, and a headless test driver.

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

Run directly during development, or compile into a single self-contained native binary with no external shared library:

```bash
# Run directly
up run examples/notes_app.up

# Build a single self-contained native executable (~405 KB on Linux)
./scripts/build_single.sh examples/notes_app.up dist/notes-app -O3
```

For step-by-step project setup, Light/Dark switching, window icons, and system tray usage, see the [Sample App Tutorial](./docs/guides/sample_app.md) and [App Icons & System Tray Guide](./docs/guides/icons_and_tray.md).

## Installation

`upkit` is written in pure `up` and requires no separate C native build step. Clone `upkit` beside your project (or run the install script) and declare it in `upkg.toml`:

```bash
curl -fsSL https://raw.githubusercontent.com/KennethanCeyer/upkit/main/install.sh | sh
```

With `wget`:

```bash
wget -qO- https://raw.githubusercontent.com/KennethanCeyer/upkit/main/install.sh | sh
```

Declare `upkit` in `upkg.toml`:

```toml
[dependencies]
upkit = "../upkit"
```

Verify your checkout locally:

```bash
git clone https://github.com/KennethanCeyer/upkit.git
cd upkit
up test tests/
up lint src/ tests/
```

## Benchmarks

Measured across 7 peer desktop GUI frameworks opening an identical `800x520` split-pane window (220px 12-item sidebar + editor pane) staged on native Linux ext4 (`DISPLAY=:0`). Every framework's complete source code, build flags, and reproducible runner are published in [benchmarks/](./benchmarks/README.md).

![GUI Toolkit Benchmarks](./docs/assets/bench_gui_dark.svg#gh-dark-mode-only)
![GUI Toolkit Benchmarks](./docs/assets/bench_gui_light.svg#gh-light-mode-only)

<details>
<summary><strong>Full Measured Results</strong> (median of 5 cold starts, median of 3 x 60-frame runs, full process-tree Peak RSS)</summary>

| Framework | Architecture | Cold Start (1f) | Render 60 Frames | Peak Tree RSS | App + Runtime Size |
| --- | --- | ---: | ---: | ---: | ---: |
| **upkit** | [`up`](https://github.com/KennethanCeyer/up) (`-O3`) single native binary (GTK3/Cairo) | **355.8 ms** | **310.0 ms** | **42.0 MB** | **0.40 MB** |
| **GTK3 (C)** | `gcc -O3` native GTK3/Cairo baseline | 329.8 ms | 309.6 ms | 39.4 MB | 0.01 MB |
| **Tkinter** | Python 3.13 + Tk/Tcl | 314.1 ms | 406.1 ms | 20.9 MB | 35.71 MB |
| **PyQt6** | Python 3.13 + Qt 6.4 (XCB) | 282.1 ms | 314.9 ms | 49.0 MB | 223.29 MB |
| **WebKit2GTK** | Tauri/Wails-class WebView (C) | 999.5 ms | 1,236.8 ms | 220.8 MB | 63.09 MB |
| **Avalonia** | .NET 8 + Avalonia 11 (WPF/XAML family) | 2,026.3 ms | 1,886.2 ms | 197.4 MB | 105.06 MB |
| **Electron** | Electron 32.3 (Chromium + Node.js) | 1,341.8 ms | 2,364.6 ms | 481.2 MB | 265.04 MB |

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
| [Sample App Tutorial](./docs/guides/sample_app.md) | Build, run, and single-binary package a real native Light/Dark desktop app |
| [App Icons & System Tray](./docs/guides/icons_and_tray.md) | Window icons, system tray icons, `.png`/`.ico`/`.icns` packaging, and Remix Icons |
| [Developer Guide](./docs/GUIDE.md) | Reactive state, undo/redo, layouts, shortcuts, routing, and theming |
| [Layout and Widgets](./docs/guides/layout_and_widgets.md) | Flexbox, Grid, recursive split panes, virtual scrolling, forms, and command palette |
| [Theming and Media](./docs/guides/theming_and_media.md) | 88 built-in palettes, `.colortheme` files, clipboard media, and lightbox zoom |
| [Native Host and Testing](./docs/guides/native_and_testing.md) | Single-binary builds, optional PTY and embedded JS modules, and headless E2E tests |
| [GUI Benchmarks](./benchmarks/README.md) | Full benchmark source code for all 7 frameworks, fairness rules, and reproduction steps |
| [API Reference](./docs/REFERENCE.md) | Exported modules, classes, enums, and function signatures |

## Runtime Scope and Optional Modules

`upkit` binds directly to OS desktop frameworks (GTK3/Cairo on Linux, Win32/DWM on Windows, AppKit on macOS) and is built on the experimental [`up`](https://github.com/KennethanCeyer/up) toolchain. Standard GUI apps only use the native window and widget layers.

If your application opts into the optional terminal or scripting modules, apply standard application-level isolation:

- **Optional PTY module (`NativeHost.ptySpawn`):** Spawned shells inherit the current user's OS permissions; validate command arguments before launching external shells.
- **Optional JavaScript module (`FastJsRuntime`):** JavaScript exceptions are caught so plugin errors do not crash the host app, but untrusted third-party scripts still require OS process or container sandboxing.

## Code signing policy

Free code signing provided by [SignPath.io](https://signpath.io/), certificate by [SignPath Foundation](https://signpath.org/).

- **Committers and reviewers**: [@KennethanCeyer](https://github.com/KennethanCeyer)
- **Approvers**: [@KennethanCeyer](https://github.com/KennethanCeyer)
- **Privacy policy**: This program will not transfer any information to other networked systems unless specifically requested by the user or the person installing or operating it.

## License

`upkit` is released under the [Apache License 2.0](LICENSE).
