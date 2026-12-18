# App Icons, Window Icons, and System Tray Guide

Every polished desktop program needs three kinds of icons: a window and taskbar icon so users recognize the app in their OS switcher, an optional system tray icon for background status, and clean in-app icons for buttons and tabs. This guide walks through all three in `upkit` and shows what each step produces on screen.

## 1. Preparing and Setting a Window Icon

Start with a square PNG icon (64x64 or 256x256 pixels with transparent padding around the edges). This repository ships a 64x64 sample icon at [docs/assets/app_icon.png](../assets/app_icon.png):

<p align="center">
  <img src="../assets/app_icon.png" width="64" height="64" alt="64x64 monochrome upkit sample app icon" />
</p>

Call `host.setWindowIcon(path)` before calling `host.desktopRun(...)`:

```up
import NativeHost from upkit.platform.native_host

func main() {
    host = NativeHost("native")
    host.setWindowIcon("docs/assets/app_icon.png")

    host.desktopReset()
    host.desktopAddItem("release-notes.md", "docs/   1.4 KB", "# Notes\nWindow icon active.\n")
    host.desktopRun("Notes — upkit", "~/workspace/upkit", "dark", 920, 560, 0, "GTK3 Native")
}
```

### What Appears on Screen

On macOS (AppKit), `setWindowIcon` renders the PNG into the unified window titlebar alongside the native traffic lights. On Linux (GTK3), it loads the PNG into both the OS taskbar/Alt+Tab switcher (`gtk_window_set_icon_from_file`) and the left side of `GtkHeaderBar`. Below is a close-up capture of the macOS titlebar created by `examples/notes_app.up`:

<p align="center">
  <img src="../assets/guide_icon_header_dark.png#gh-dark-mode-only" width="820" alt="macOS window titlebar capture showing the app icon in dark mode" />
  <img src="../assets/guide_icon_header_light.png#gh-light-mode-only" width="820" alt="macOS window titlebar capture showing the app icon in light mode" />
</p>

On Windows (Win32), the same call loads an `.ico` file via `LoadImage` and applies both `ICON_SMALL` (titlebar) and `ICON_BIG` (taskbar and Alt+Tab) through `WM_SETICON`.

### Recommended Icon Files by Operating System

| Platform | Runtime File Format | Desktop Distribution Packaging |
| --- | --- | --- |
| **Linux (GTK3)** | `.png` (64x64 or 256x256) or `.svg` | Install PNGs into `~/.local/share/icons/hicolor/256x256/apps/<app>.png` and reference `Icon=<app>` in your `.desktop` file |
| **Windows (Win32)** | Multi-resolution `.ico` (16, 32, 48, 256 px) | Bundle `app.ico` next to your `.exe` or embed it as a Win32 resource |
| **macOS (AppKit)** | `.png` or `.icns` | Place `AppIcon.icns` in `MyApp.app/Contents/Resources/` and set `CFBundleIconFile` in `Info.plist` |

## 2. Adding a System Tray Icon

If your app runs background sync, watches files, or stays accessible when minimized, register a system tray icon with `host.trayCreate(id, iconPath, tooltip)`.

```up
import NativeHost from upkit.platform.native_host

func runWithTray() {
    host = NativeHost("native")
    host.setWindowIcon("docs/assets/app_icon.png")

    # 1. Create the system tray icon and store its integer handle
    tray = host.trayCreate("my-notes", "docs/assets/app_icon.png", "Notes — Connecting")

    # 2. Update the hover tooltip text whenever app status changes
    if tray > 0 {
        host.traySetTooltip(tray, "Notes — All files synced")
    }

    host.desktopReset()
    host.desktopAddItem("notes.md", "docs/   240 B", "Hover the system tray icon to see the live tooltip.\n")
    host.desktopRun("Notes — upkit", "~/workspace", "dark", 920, 560, 0, "Tray Active")

    # 3. Always remove the tray icon cleanly before exiting
    if tray > 0 {
        host.trayDestroy(tray)
    }
}
```

How `upkit` handles the tray across operating systems:

- **Linux:** Dynamically loads `libappindicator3.so.1` first (supported by Ubuntu, GNOME with AppIndicator extension, and KDE Plasma StatusNotifier), and falls back automatically to `GtkStatusIcon` on X11 desktops without AppIndicator.
- **Windows:** Uses `Shell_NotifyIconW` (`NIM_ADD`, `NIM_MODIFY`, `NIM_DELETE`) with UTF-16 tooltip text up to 127 characters. Calling `trayDestroy` on shutdown ensures Windows clears the icon immediately instead of leaving a ghost icon until mouse hover.
- **Headless CI:** When no display server is running, `trayCreate` returns a handle safely without crashing your tests.

## 3. Using Icons Inside Toolbars and Widgets

For icons inside buttons, tabs, and empty-state screens, `upkit` uses [Remix Icons](https://github.com/Remix-Design/RemixIcon) names (`ri-*`) rather than emojis so icons render at uniform stroke weights across Light and Dark themes.

```up
import UiNode from upkit.core.node
import TabSpec, uiRow, uiIcon, uiIconButton, uiTabBar, uiEmptyState from upkit.widgets.widgets

func buildToolbar() -> UiNode {
    tabs = [
        TabSpec("files", "Files", "ri-folder-line", false),
        TabSpec("search", "Search", "ri-search-line", false)
    ]

    bar = uiRow("toolbar", 8)
    bar.addChild(uiIcon("syncIc", "ri-checkbox-circle-line", 16))
    bar.addChild(uiIconButton("newBtn", "ri-add-line", "New File", "file:new"))
    bar.addChild(uiIconButton("themeBtn", "ri-contrast-2-line", "Toggle Theme", "theme:toggle"))
    bar.addChild(uiTabBar("navTabs", tabs, "files", "tab:select", "tab:close"))
    bar.addChild(uiEmptyState("empty", "ri-inbox-line", "No matching files", "Try another keyword."))
    return bar
}
```

How icon validation protects your UI:

- `uiIcon(id, remixName, sizePx)` verifies that `remixName` starts with `ri-` and contains no emoji characters. If a typo is passed, `upkit` substitutes `ri-checkbox-blank-circle-line` automatically instead of leaving a broken box.
- `uiIconButton(id, remixIcon, ariaLabel, actionId)` attaches `aria-label` automatically so icon-only buttons stay accessible to screen readers.

## Next Steps

- Run [examples/notes_app.up](../../examples/notes_app.up) to see `setWindowIcon` and `trayCreate` working together in a live native window.
- Continue to the [Layout and Widgets Guide](./layout_and_widgets.md) to build custom forms, split views, and keyboard-driven menus.
