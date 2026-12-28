# Build Your First Native Sample App

This tutorial walks through building a real desktop Notes application in [`up`](https://github.com/KennethanCeyer/up) using `upkit`. By the end, you will have a native desktop window with an OS titlebar, a custom app icon, a system tray icon, a selectable file list on the left, a monospace text editor on the right, and support for both Light and Dark themes.

The complete runnable file is included in this repository at [examples/notes_app.up](../../examples/notes_app.up).

## What You Will Build

Running the finished app opens a desktop OS window (AppKit on macOS, GTK3/X11 on Linux, Win32 on Windows). Every element below, including the window bar, traffic lights or window controls, search field, sidebar list, text editor, and status bar, is rendered directly without a browser engine.

<p align="center">
  <img src="../assets/sample_app_dark.png#gh-dark-mode-only" width="820" alt="examples/notes_app.up running on macOS in dark mode" />
  <img src="../assets/sample_app_light.png#gh-light-mode-only" width="820" alt="examples/notes_app.up running on macOS in light mode" />
</p>

## Prerequisites

Install standalone [`up` v0.5.11](https://github.com/KennethanCeyer/up/releases/tag/v0.5.11) (ships with the embedded LLVM 18 + LLD backend; no Zig or C compiler needed) and `git`:

```bash
curl -fsSL https://raw.githubusercontent.com/KennethanCeyer/up/v0.5.11/install.sh | UP_VERSION=0.5.11 sh
```

Then add `upkit` via `up pkg add upkit` (or verify the pure-`up` package with `install.sh`):

```bash
curl -fsSL https://raw.githubusercontent.com/KennethanCeyer/upkit/main/install.sh | sh
```

## Step 1: Create Your Project Manifest

Create a new project directory next to `upkit` and pin the `up` toolchain and `upkit` dependency in `upkg.toml`. This tells the `up` compiler which toolchain version to use and where to resolve `import ... from upkit.*` modules.

```toml
[package]
name = "notes-app"
version = "0.1.0"

[toolchain]
up = "0.5.11"

[dependencies]
upkit = "../upkit"
```

## Step 2: Load NativeHost and Attach Icons

Create `src/main.up` and initialize `NativeHost`. `NativeHost` connects your `up` code to the OS windowing system. Before opening the window, call `setWindowIcon` so your app displays a custom icon in the titlebar and taskbar, and call `trayCreate` if you also want an icon in the system tray.

```up
import NativeHost from upkit.platform.native_host

func setupIcons(host: NativeHost) -> int {
    host.setWindowIcon("docs/assets/app_icon.png")
    return host.trayCreate("notes-app", "docs/assets/app_icon.png", "upkit Notes, Active")
}
```

What each call does:

- `NativeHost("native")` connects directly to `upkit`'s pure-`up` OS bindings (GTK3/Cairo on Linux, Win32/DWM on Windows) with no external wrapper library.
- `host.setWindowIcon(...)` loads the `.png` or `.ico` image into the native window frame and OS taskbar.
- `host.trayCreate(id, iconPath, tooltip)` registers an OS system tray entry and returns a handle (`> 0`) so you can update its tooltip later or remove it cleanly on exit.

## Step 3: Populate Documents and Open the Window

Next, clear any previous items with `desktopReset()`, add each document with `desktopAddItem(title, subtitle, body)`, and call `desktopRun(...)` to start the native event loop.

```up
import NativeHost from upkit.platform.native_host

func main() {
    host = NativeHost("native")
    if !host.loaded {
        print("err  native GUI backend unavailable on this host")
        return
    }

    host.setWindowIcon("docs/assets/app_icon.png")
    tray = host.trayCreate("notes-app", "docs/assets/app_icon.png", "upkit Notes, Active")

    host.desktopReset()
    host.desktopAddItem(
        "release-notes.md",
        "docs/   1.4 KB",
        "# upkit 0.1 Release Notes\n\nNative desktop UI built with upkit.\n"
    )
    host.desktopAddItem(
        "upkg.toml",
        "root/   112 B",
        "[dependencies]\nupkit = \"../upkit\"\n"
    )
    host.desktopAddItem(
        "tray-config.up",
        "src/    420 B",
        "import NativeHost from upkit.platform.native_host\n"
    )

    host.desktopRun(
        "Notes, upkit",          # Window title shown in the OS titlebar
        "~/workspace/upkit",      # Subtitle shown under the window title
        "dark",                   # Theme mode: "dark" or "light"
        920, 560,                 # Initial window width and height in pixels
        0,                        # Initially selected document index (0 = first item)
        "GTK3 Native   Tray Ready" # Status text shown on the bottom-right status bar
    )

    if tray > 0 { host.trayDestroy(tray) }
}
```

When the window is open, clicking any row in the left sidebar automatically loads that document's text into the right editor pane and updates the active filename in the bottom status bar. Here is the real native window after selecting the fourth item (`tray-config.up`):

<p align="center">
  <img src="../assets/guide_sample_selected_dark.png#gh-dark-mode-only" width="820" alt="examples/notes_app.up running on macOS with tray-config.up selected in dark mode" />
  <img src="../assets/guide_sample_selected_light.png#gh-light-mode-only" width="820" alt="examples/notes_app.up running on macOS with tray-config.up selected in light mode" />
</p>

Closing the window ends `desktopRun`, and `host.trayDestroy(tray)` removes the tray icon before the process exits.

## Step 4: Run or Package as a Single Native Binary

During development, run the bundled sample directly with `up run`:

```bash
# Default Dark mode
up run examples/notes_app.up

# Light mode
UPKIT_THEME_MODE=light up run examples/notes_app.up
```

When you are ready to distribute your app, use `scripts/build_single.sh` to compile your `up` code and `upkit`'s native layer into one standalone executable (about 414 KB on Linux, with no separate `.so` file to distribute):

```bash
./scripts/build_single.sh examples/notes_app.up dist/notes-app -O3
./dist/notes-app
```

Expected build output:

```text
built single-binary executable -> dist/notes-app
```

You can also capture real native Dark and Light window screenshots automatically in CI by setting `UPKIT_CAPTURE_DARK` and `UPKIT_CAPTURE_LIGHT`:

```bash
UPKIT_CAPTURE_DARK=out_dark.png UPKIT_CAPTURE_LIGHT=out_light.png up run examples/notes_app.up
```

```text
captured dark: out_dark.png rc= 0
captured light: out_light.png rc= 0
```

## Next Steps

Now that you have built and run a native desktop window, continue to the focused guides:

- [App Icons and System Tray](./icons_and_tray.md) to customize window icons, system tray tooltips, OS icon packaging, and in-app Remix Icons.
- [Layout and Widgets](./layout_and_widgets.md) to compose custom screens, forms, and split layouts using `upkit`'s widget library.
- [Theming and Media](./theming_and_media.md) to switch between 88 built-in palettes, load `.colortheme` files, and render images or audio.
- [Native Host and Testing](./native_and_testing.md) to test UI trees headlessly in CI without opening a window.
