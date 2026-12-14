# Build Your First Native Sample App

This tutorial walks through building a real native desktop Notes application in [`up`](https://github.com/KennethanCeyer/up) using `upkit`. It includes a native OS window titlebar (`GtkHeaderBar` on Linux, Win32 DWM on Windows), a custom window icon, a system tray icon, a split sidebar and monospace editor, and Light/Dark themes. The complete runnable file is at [examples/notes_app.up](../../examples/notes_app.up).

<p align="center">
  <img src="../assets/sample_app_dark.png#gh-dark-mode-only" width="820" alt="upkit native desktop Notes sample app in dark mode" />
  <img src="../assets/sample_app_light.png#gh-light-mode-only" width="820" alt="upkit native desktop Notes sample app in light mode" />
</p>

## Prerequisites

Install [`up`](https://github.com/KennethanCeyer/up), [Zig](https://github.com/ziglang/zig), and `git`, then build and install the `upkit` native bridge once:

```bash
curl -fsSL https://raw.githubusercontent.com/KennethanCeyer/upkit/main/install.sh | sh
```

## Step 1: Create Your Project Manifest

Create a folder beside `upkit` and declare the dependency in `upkg.toml`:

```toml
[package]
name = "notes-app"
version = "0.1.0"

[dependencies]
upkit = "../upkit"
```

## Step 2: Set the Window Icon and System Tray

Load `NativeHost`, attach your `.png` or `.ico` application icon with `setWindowIcon`, and register a tray icon with `trayCreate`. See the [App Icons and System Tray Guide](./icons_and_tray.md) for OS packaging formats and tooltip updates.

```up
import NativeHost from upkit.platform.native_host

func main() {
    host = NativeHost("native")
    if !host.loaded {
        print("err  libupkit_native not found; run ./native/build_native.sh first")
        return
    }

    host.setWindowIcon("docs/assets/app_icon.png")
    tray = host.trayCreate("notes-app", "docs/assets/app_icon.png", "Notes — Active")

    host.desktopReset()
    host.desktopAddItem("release-notes.md", "docs/   1.4 KB", "# upkit 0.1 Release Notes\n\nNative desktop app in up.\n")
    host.desktopAddItem("upkg.toml", "root/   112 B", "[dependencies]\nupkit = \"../upkit\"\n")

    host.desktopRun("Notes — upkit", "~/workspace/upkit", "dark", 920, 560, 0, "GTK3 Native   Tray Ready")
    if tray > 0 { host.trayDestroy(tray) }
}
```

## Step 3: Run or Build a Single Native Binary

Run the bundled example directly from the `upkit` repository to open the live native desktop window:

```bash
up run examples/notes_app.up
```

To compile your app into one standalone native binary (~405 KB on Linux, with no external `libupkit_native.so` file required):

```bash
./scripts/build_single.sh examples/notes_app.up dist/notes-app -O3
./dist/notes-app
```

To launch in Light mode instead of Dark mode, pass `UPKIT_THEME_MODE=light`:

```bash
UPKIT_THEME_MODE=light up run examples/notes_app.up
```

To capture real native Dark and Light screenshots from the actual GTK3 window in CI or release scripts:

```bash
UPKIT_CAPTURE_DARK=out_dark.png UPKIT_CAPTURE_LIGHT=out_light.png up run examples/notes_app.up
```

## Step 4: Add Declarative Widgets and Headless Tests

When building custom screens or testing interactions without a display server, combine `upkit.widgets.widgets` with `HeadlessDriver`. See [examples/task_app.up](../../examples/task_app.up) and [examples/showcase_app.up](../../examples/showcase_app.up) for runnable widget-tree examples.

## Next Steps

- [App Icons and System Tray](./icons_and_tray.md) for custom window icons, system tray icons, `.ico`/`.png`/`.icns` packaging, and Remix Icons.
- [Developer Guide](../GUIDE.md) for reactive state batching, undo/redo history, layouts, shortcuts, and routing.
- [GUI Toolkit Benchmarks](../../benchmarks/README.md) for startup time, memory, and binary footprint comparisons with full source code.
