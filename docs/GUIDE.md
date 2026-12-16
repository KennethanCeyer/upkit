# upkit Developer Guide

This guide explains how desktop applications are built with `upkit`, starting from the core render loop and moving through widgets, reactive state, layout geometry, theming, navigation, and native OS integration. Every section explains what the API solves before showing a focused code example and the output it produces.

If you are looking for a specific task right away, jump straight to one of the topic guides:

| Guide | What you will learn |
| :--- | :--- |
| [Sample App Guide](./guides/sample_app.md) | Build, run, and package a complete native Notes desktop app with a live sidebar and editor. |
| [Icons and System Tray Guide](./guides/icons_and_tray.md) | Add window icons, Remix Icon toolbar buttons, and system tray icons with hover tooltips. |
| [Layout and Widgets Guide](./guides/layout_and_widgets.md) | Arrange split panes, handle large lists with virtual scrolling, validate forms, and add a `Ctrl+K` quick-action menu. |
| [Theming and Media Guide](./guides/theming_and_media.md) | Switch between 88 built-in themes, load custom `.colortheme` files, and display images or audio controls. |
| [Native Host and Testing Guide](./guides/native_and_testing.md) | Package a single binary, enable optional PTY or JS plugins, and run headless UI tests in CI. |
| [API Reference](./REFERENCE.md) | Look up every exported class, enum, and function signature across `upkit`. |

## 1. How an upkit Application Works

`upkit` separates UI logic from operating-system glue. Your screens, reactive state, layout calculations, themes, and widgets are written in pure [`up`](https://github.com/KennethanCeyer/up). Direct pure-`up` `import c` bindings open real OS windows (GTK3 on Linux, Win32 on Windows, AppKit on macOS), set window and tray icons, and expose optional modules such as pseudo-terminals and an embedded JavaScript engine when an application opts into them.

Every user interaction follows four steps:

1. Input arrives from a button click, key press, text edit, or clipboard paste as a `UiEvent`.
2. Your event handler updates `StateStore` (and optionally saves a snapshot to `HistoryStack` for undo/redo).
3. Your view function builds the next declarative `UiNode` tree from that state.
4. `uiDiffTrees` computes the minimal set of node changes, and the active renderer or `HeadlessDriver` applies only the differences.

Because `upkit` follows [`up`](https://github.com/KennethanCeyer/up)'s lexical scope memory model, temporary widget trees, diff patches, and layout boxes are freed automatically when functions return, without garbage-collection pauses.

The screenshots below show a complete native desktop application built with this loop (from [examples/notes_app.up](../examples/notes_app.up)), captured directly from the live GTK3 window in Dark and Light modes:

<p align="center">
  <img src="./assets/sample_app_dark.png#gh-dark-mode-only" alt="upkit native Notes desktop application in Dark mode" width="840" />
  <img src="./assets/sample_app_light.png#gh-light-mode-only" alt="upkit native Notes desktop application in Light mode" width="840" />
</p>

## 2. Composing Screens with Widgets

Every visual element in `upkit` is a `UiNode` carrying an ID, a widget kind, ARIA accessibility attributes, and child nodes. Instead of assembling raw `UiNode` structs by hand, use the helper constructors in `upkit.widgets.widgets`. These builders enforce consistent accessibility roles and validate Remix Icon (`ri-*`) class names automatically.

The function below builds a horizontal application header with a title, a version badge, a flexible spacer that pushes controls to the right edge, a keyboard hint, and a primary action button:

```up
import uiRow, uiHeading, uiBadge, uiSpacer, uiKbd, uiButton from upkit.widgets.widgets
import UiNode, uiFindById, uiCollectText from upkit.core.node

func buildHeader(version: str) -> UiNode {
    row = uiRow("header", 8)
    row.addChild(uiHeading("appTitle", 1, "Notes"))
    row.addChild(uiBadge("verBadge", version))
    row.addChild(uiSpacer("headerSpacer"))
    row.addChild(uiKbd("paletteHint", "Mod+K"))
    row.addChild(uiButton("newBtn", "New Note", "primary", "note:create"))
    return row
}

func main() {
    header = buildHeader("v0.1.0")
    btn = uiFindById(header, "newBtn")
    textBuf = StrBuf()
    uiCollectText(header, textBuf)
    print("Button label:", btn.text, "action:", btn.props["action"])
    print("Visible text:", textBuf.str())
}
```

How each widget behaves in the tree:

- `uiRow("header", 8)` creates a horizontal flex container with an 8px gap between children.
- `uiSpacer("headerSpacer")` expands to fill leftover space, aligning `paletteHint` and `newBtn` to the right side of the bar.
- `uiButton("newBtn", "New Note", "primary", "note:create")` attaches the `"note:create"` action ID so your event handler does not need to match raw button labels.

Running `main()` prints:

```text
Button label: New Note action: note:create
Visible text: Notes v0.1.0 Mod+K New Note
```

When state changes later, call `uiDiffTrees(previousTree, nextTree)` from `upkit.core.node` to inspect the exact node insertions, attribute updates, and removals.

## 3. Managing Reactive State and Undo History

Desktop views often display values from several state keys at once, such as a document title and an unsaved-changes indicator in the title bar. If you update two keys separately, subscribed components would re-render twice. Wrapping multiple writes in `beginBatch()` and `commitBatch()` tells `StateStore` to collect every modified key and notify each subscribed listener once.

For text editors or canvas tools, pair `StateStore` with `HistoryStack` to support bounded undo and redo snapshots:

```up
import StateStore, HistoryStack from upkit.core.reactive

func main() {
    store = StateStore()
    store.subscribe("title", "header")
    store.subscribe("dirty", "header")

    store.beginBatch()
    store.set("title", "Release Checklist")
    store.setBool("dirty", true)
    listeners = store.commitBatch()
    print("Notified listeners:", len(listeners), listeners[0])

    history = HistoryStack(100)
    history.push("Initial draft")
    history.push("Updated draft")
    restored = history.undo()
    print("Current text after undo:", restored)
}
```

Expected output:

```text
Notified listeners: 1 header
Current text after undo: Initial draft
```

Even though both `"title"` and `"dirty"` changed inside the batch, `"header"` is returned only once in `listeners`. Calling `history.redo()` after `history.undo()` restores `"Updated draft"`.

## 4. Computing Layouts in Pure up

`upkit.core.layout` calculates pixel rectangles for Flexbox rows and columns, fixed-column grids, recursive split panes, point hit-testing, and virtual scroll windows directly in `up` without an embedded browser engine.

Each `LayoutItem(id, basis, grow, minSize, maxSize, crossSize)` describes one child along the main axis:

- `basis` is the starting size in pixels.
- `grow` is the share of leftover space the item claims (`0.0` keeps its fixed size).
- `minSize` and `maxSize` clamp the final main-axis dimension.
- `crossSize` sets the height in a row (or width in a column).

In this 960x48 toolbar, the left and right buttons stay fixed at 40px while the search bar grows to fill space up to its 600px maximum, with an 8px gap between items:

```up
import Rect, LayoutItem, FlexDirection, JustifyContent, AlignItems, layoutComputeFlex from upkit.core.layout

func main() {
    viewport = Rect(0.0, 0.0, 960.0, 48.0)
    items = [
        LayoutItem("sidebarToggle", 40.0, 0.0, 40.0, 40.0, 32.0),
        LayoutItem("searchBar", 200.0, 1.0, 160.0, 600.0, 32.0),
        LayoutItem("settingsBtn", 40.0, 0.0, 40.0, 40.0, 32.0)
    ]
    boxes = layoutComputeFlex(
        viewport,
        FlexDirection.Row,
        JustifyContent.Start,
        AlignItems.Center,
        8.0,
        items
    )
    for i in range(len(boxes)) {
        b = boxes[i]
        print(b.id, "x=", b.rect.x, "y=", b.rect.y, "w=", b.rect.width)
    }
}
```

Expected output:

```text
sidebarToggle x= 0.0 y= 8.0 w= 40.0
searchBar x= 48.0 y= 8.0 w= 600.0
settingsBtn x= 656.0 y= 8.0 w= 40.0
```

Because `AlignItems.Center` centers each 32px-tall control inside the 48px bar, every item starts at `y=8.0`. The `searchBar` starts at `40 + 8 = 48.0` and clamps at its 600px limit, placing `settingsBtn` at `48 + 600 + 8 = 656.0`.

Combining these layout primitives with form validation and keyboard-driven menus lets you build rich settings panels and quick-action popups like the example below:

<p align="center">
  <img src="./assets/guide_widgets_dark.png#gh-dark-mode-only" alt="Form validation and Ctrl+K quick actions popup in Dark mode" width="840" />
  <img src="./assets/guide_widgets_light.png#gh-light-mode-only" alt="Form validation and Ctrl+K quick actions popup in Light mode" width="840" />
</p>

Read the [Layout and Widgets Guide](./guides/layout_and_widgets.md) for step-by-step walkthroughs of split panes, virtual scrolling for 10,000+ rows, form validation, and `Ctrl+K` quick-action popups.

## 5. Applying Themes and Checking Design Compliance

`ThemeRegistry` ships with 88 built-in themes covering flat monochrome Light and Dark defaults (`mono-dark`, `mono-light`, `up-dark`, `up-light`, `monochrome-ink`, `nord-slate`) as well as popular developer palettes (`brogrammer`, `dracula`, `tokyo-night`, `one-dark`, `catppuccin-mocha`, `solarized-dark`, `gruvbox-dark`, `monokai-pro`, `github-dark`, `nord`, `ayu-dark`, `rose-pine`, `kanagawa`, `everforest`, and more).

You can select any built-in theme by name, export its tokens as CSS custom properties with `themeEmitCssVariables`, and verify with `designAuditCss` that no drop shadows or emoji characters slipped into your styling:

```up
import ThemeRegistry, themeEmitCssVariables, designAuditCss from upkit.theme.tokens

func main() {
    reg = ThemeRegistry()
    theme = reg.get("tokyo-night")
    css = themeEmitCssVariables(theme)
    issues = designAuditCss(css)
    print("Theme:", theme.name, "mode:", theme.mode)
    print("Canvas:", theme.bgCanvas, "Text:", theme.textPrimary)
    print("Audit issues:", len(issues))
}
```

Expected output:

```text
Theme: Tokyo Night mode: dark
Canvas: #16161E Text: #C0CAF5
Audit issues: 0
```

Below are six built-in `ThemeRegistry` palettes rendered directly from their token values:

<p align="center">
  <img src="./assets/guide_themes_dark.png#gh-dark-mode-only" alt="Six built-in upkit themes rendered in Dark showcase" width="840" />
  <img src="./assets/guide_themes_light.png#gh-light-mode-only" alt="Six built-in upkit themes rendered in Light showcase" width="840" />
</p>

See the [Theming and Media Guide](./guides/theming_and_media.md) to load external `.colortheme` or JSON theme files and render inline images, SVG diagrams, and audio controls.

## 6. Keyboard Shortcuts, Routing, and Localization

Multi-screen desktop apps need three everyday utilities: cross-platform shortcuts that map `Mod` to `Cmd` on macOS and `Ctrl` on Linux or Windows, a path router with URL-style parameters and Back/Forward history, and a string catalog for localized text.

```up
import ShortcutRegistry, makeKeyEvent from upkit.core.events
import Router, I18nCatalog from upkit.core.router

func main() {
    shortcuts = ShortcutRegistry("macos")
    shortcuts.register("Mod+T", "tab:new", "New Tab", "global")
    print("Shortcut label:", shortcuts.displayChord("Mod+T"))

    ev = makeKeyEvent("workspace", "t", false, true, false, false)
    print("Resolved action:", shortcuts.resolve(ev, "global"))

    router = Router("/")
    router.register("/projects/:id")
    routeMatch = router.navigate("/projects/notes")
    print("Matched pattern:", routeMatch.pattern, "id=", routeMatch.params["id"])

    i18n = I18nCatalog("en", "en")
    i18n.define("en", "welcome", "Welcome back, {name}")
    params = Map<str, str>()
    params["name"] = "upkit"
    print(i18n.translate("welcome", params))
}
```

Expected output:

```text
Shortcut label: Cmd+T
Resolved action: tab:new
Matched pattern: /projects/:id id= notes
Welcome back, upkit
```

Switching `ShortcutRegistry("macos")` to `ShortcutRegistry("linux")` or `ShortcutRegistry("windows")` automatically changes `displayChord("Mod+T")` to `Ctrl+T` and matches the `ctrl` modifier flag instead of `meta`.

## 7. Native Windows, Optional Extensions, and Headless Testing

Every desktop application uses the core native host for OS windows, window icons, and system tray icons. You can run your application with `up run` during development or compile a single standalone native executable (~414 KB on Linux x86_64) with `./scripts/build_single.sh`.

For specialized applications, `upkit` also includes two optional modules that remain dormant unless imported:

- **Pseudo-terminals (`NativeHost.ptySpawn`)** for tools that host interactive shells or build runners.
- **Embedded JavaScript (`FastJsRuntime`)** for apps that want user-written extension scripts.

Finally, `HeadlessDriver` lets you mount your real widget tree, dispatch clicks and keystrokes, and assert visible output in milliseconds inside CI pipelines with no display server required.

Continue with the [Sample App Guide](./guides/sample_app.md) to build your first runnable desktop window, the [Native Host and Testing Guide](./guides/native_and_testing.md) for packaging and CI testing, or the [API Reference](./REFERENCE.md) for the complete symbol index.
