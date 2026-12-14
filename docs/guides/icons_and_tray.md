# App Icons, Window Icons, and System Tray Guide

This guide explains how to attach a custom application icon to native desktop windows, display and update a system tray icon, package OS-specific icon assets, and use [Remix Icons](https://github.com/Remix-Design/RemixIcon) inside widgets.

## 1. Setting the Native Window Icon

Call `host.setWindowIcon(path)` before launching your desktop window so the OS window titlebar, taskbar, and Alt+Tab switcher display your application icon.

```up
import NativeHost from upkit.platform.native_host

func launchWithIcon() {
    host = NativeHost("native")
    host.setWindowIcon("docs/assets/app_icon.png")

    host.desktopReset()
    host.desktopAddItem("welcome.md", "docs/   120 B", "# Welcome\nCustom icon applied to window and taskbar.\n")
    host.desktopRun("Notes — upkit", "~/workspace", "dark", 920, 560, 0, "GTK3 Native")
}
```

### Recommended Icon Formats by OS

| Platform | Runtime API Support | Recommended Packaging Format |
| --- | --- | --- |
| **Linux (GTK3)** | `.png` (64x64 or 256x256) or `.svg` via `gtk_window_set_icon_from_file` | Install PNGs under `~/.local/share/icons/hicolor/256x256/apps/<app>.png` and set `Icon=<app>` in your `.desktop` launcher |
| **Windows (Win32)** | `.ico` (multi-size 16/32/48/256 px) via `LoadImage` + `WM_SETICON`, or built-in preset (`0` to `3`) | Embed a `.ico` resource or ship alongside your `.exe` and call `host.setWindowIcon("app.ico")` |
| **macOS (AppKit)** | `.png` / `.icns` inside `.app/Contents/Resources/` | Set `CFBundleIconFile` in `Info.plist` to your bundled `.icns` file |

For terminal-style apps using `host.appRun(...)`, you can also select one of the four built-in vector icon presets (`0` = up mark, `1` = box, `2` = window, `3` = linux) or pass a custom `.ico` path:

```up
host.appSetAppIcon(0, "")
# Or override with a custom icon file on Windows
host.appSetAppIcon(0, "./assets/app.ico")
```

## 2. Adding a System Tray Icon

Use `host.trayCreate(id, iconPath, tooltip)` to place an icon in the desktop notification area (Linux AppIndicator3 / `GtkStatusIcon`, Windows `Shell_NotifyIconW`). Update the hover tooltip dynamically with `traySetTooltip` and remove the tray icon cleanly on exit with `trayDestroy`.

```up
import NativeHost from upkit.platform.native_host

func runWithSystemTray() {
    host = NativeHost("native")
    host.setWindowIcon("docs/assets/app_icon.png")

    tray = host.trayCreate("upkit-notes", "docs/assets/app_icon.png", "upkit Notes — Syncing")
    if tray > 0 {
        host.traySetTooltip(tray, "upkit Notes — All changes saved")
    }

    host.desktopReset()
    host.desktopAddItem("notes.md", "docs/   240 B", "Running with system tray active.\n")
    host.desktopRun("Notes — upkit", "~/workspace", "dark", 920, 560, 0, "Tray Active")

    if tray > 0 {
        host.trayDestroy(tray)
    }
}
```

### Linux System Tray Requirements

- On GNOME, Ubuntu, and KDE desktop sessions, `upkit` dynamically loads `libappindicator3.so.1` first (supporting modern StatusNotifier / AppIndicator trays) and falls back to `GtkStatusIcon` automatically when AppIndicator is unavailable.
- Always pass an absolute or repository-relative `.png` path (for example `docs/assets/app_icon.png`, 32x32 or 64x64 with transparent margins) so the icon scales crisply on both 1x and 2x HiDPI panels.

### Windows System Tray Notes

- On Windows, `upkit` uses `Shell_NotifyIconW` (`NIM_ADD`, `NIM_MODIFY`, `NIM_DELETE`) with UTF-16 tooltip strings up to 127 characters.
- Always call `host.trayDestroy(tray)` before process exit so Windows removes the tray icon immediately instead of leaving a stale icon until mouse hover.

## 3. Using Icons Inside Widgets

For toolbar buttons, tabs, empty states, and command palette rows, `upkit` standardizes on [Remix Icons](https://github.com/Remix-Design/RemixIcon) (`ri-*` class names) and forbids emojis in UI chrome.

```up
import TabSpec, uiRow, uiIcon, uiIconButton, uiTabBar, uiEmptyState from upkit.widgets.widgets

func buildIconControls() -> UiNode {
    tabs = [
        TabSpec("files", "Files", "ri-folder-line", false),
        TabSpec("search", "Search", "ri-search-line", false)
    ]

    bar = uiRow("toolbar", 8)
    bar.addChild(uiIcon("statusIc", "ri-checkbox-circle-line", 16))
    bar.addChild(uiIconButton("newBtn", "ri-add-line", "New File", "file:new"))
    bar.addChild(uiIconButton("themeBtn", "ri-contrast-2-line", "Toggle Theme", "theme:toggle"))
    bar.addChild(uiTabBar("navTabs", tabs, "files", "tab:select", "tab:close"))
    bar.addChild(uiEmptyState("empty", "ri-inbox-line", "No results", "Try a different filter."))
    return bar
}
```

If an invalid icon identifier is passed to `uiIcon`, `upkit` substitutes `ri-checkbox-blank-circle-line` automatically, and `HeadlessDriver.auditDesignCompliance()` verifies that zero emoji characters enter your UI.

## Next Steps

- See [examples/notes_app.up](../../examples/notes_app.up) for a complete runnable desktop app combining `setWindowIcon`, `trayCreate`, and `desktopRun`.
- Follow the [Sample App Tutorial](./sample_app.md) to build and run your first native window from scratch.
