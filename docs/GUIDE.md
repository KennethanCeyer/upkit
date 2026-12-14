# upkit Developer Guide

This guide walks you through building cross-platform desktop applications with `upkit`. You will learn how to compose declarative screens, manage reactive state, calculate layouts, apply themes, connect to native OS features, and verify your UI with headless tests.

## 1. How an upkit Application Works

`upkit` keeps your application logic, state, layout geometry, theming, and widget trees in pure [`up`](https://github.com/KennethanCeyer/up), while delegating OS-specific features (windows, pseudo-terminals, and embedded JavaScript) to a small native C bridge compiled with [`zig cc`](https://ziglang.org/).

Every interaction follows a clear four-step loop:

1. Input arrives from a button click, text input, clipboard paste, or keyboard shortcut as a `UiEvent`.
2. Your handlers update `StateStore` (and optionally push a snapshot onto `HistoryStack`).
3. Declarative widget builders construct the next `UiNode` tree from that state.
4. `uiDiffTrees` computes the minimal set of changes, and the renderer or `HeadlessDriver` applies them.

Because `upkit` follows [`up`](https://github.com/KennethanCeyer/up)'s lexical scope memory model, temporary widget trees, diff patches, and layout boxes are reclaimed deterministically as scopes exit.

## 2. Composing Screens with Widgets

Every visual element is represented as a `UiNode`. Rather than building raw nodes by hand, assemble screens with the declarative builders in `upkit.widgets.widgets` so ARIA roles, properties, and Remix Icon (`ri-*`) validation are handled consistently.

```up
import uiColumn, uiRow, uiHeading, uiText, uiButton, uiBadge, uiSpacer, uiKbd from upkit.widgets.widgets

func buildHeader(version: str) -> UiNode {
    row = uiRow("header", 8)
    row.addChild(uiHeading("appTitle", 1, "Notes"))
    row.addChild(uiBadge("verBadge", version))
    row.addChild(uiSpacer("headerSpacer"))
    row.addChild(uiKbd("paletteHint", "Mod+K"))
    row.addChild(uiButton("newBtn", "New Note", "primary", "note:create"))
    return row
}
```

You can inspect or diff any two widget trees directly with `uiFindById`, `uiFindIdsByRole`, `uiCollectText`, and `uiDiffTrees` from `upkit.core.node`.

## 3. Managing Reactive State and Undo History

Keep mutable application data in `StateStore`. When an action updates multiple keys at once, wrap the updates between `beginBatch()` and `commitBatch()` so each subscribed listener is notified once with the combined change set.

```up
import StateStore, HistoryStack from upkit.core.reactive

func updateEditorState() {
    store = StateStore()
    store.subscribe("title", "header")
    store.subscribe("dirty", "header")

    store.beginBatch()
    store.set("title", "Release Checklist")
    store.setBool("dirty", true)
    listeners = store.commitBatch()
    print("Updated listeners:", len(listeners))

    history = HistoryStack(100)
    history.push("Initial draft")
    history.push("Updated draft")
    restored = history.undo()
    print("Current text after undo:", restored)
}
```

Once your state is structured cleanly, you can compute exact screen geometry for responsive panels and scrollback buffers.

## 4. Computing Layouts in Pure up

`upkit.core.layout` solves Flexbox rows and columns, fixed-column grids, recursive split panes, hit-testing, and virtual scroll windows without relying on an external browser engine.

```up
import Rect, LayoutItem, FlexDirection, JustifyContent, AlignItems, layoutComputeFlex from upkit.core.layout

func computeToolbarBounds() {
    viewport = Rect(0.0, 0.0, 960.0, 48.0)
    items = [
        LayoutItem("sidebarToggle", 40.0, 0.0, 40.0, 40.0, 32.0),
        LayoutItem("searchBar", 200.0, 1.0, 160.0, 600.0, 32.0),
        LayoutItem("settingsBtn", 40.0, 0.0, 40.0, 40.0, 32.0)
    ]
    boxes = layoutComputeFlex(viewport, FlexDirection.Row, JustifyContent.Start, AlignItems.Center, 8.0, items)
    for i in range(len(boxes)) {
        print(boxes[i].id, "x=", boxes[i].rect.x, "w=", boxes[i].rect.width)
    }
}
```

See the [Layout and Widgets Guide](./guides/layout_and_widgets.md) for recursive `SplitNode` trees, virtual scrolling, form validation, and fuzzy command palettes.

## 5. Applying Themes and Checking Design Compliance

`ThemeRegistry` includes 88 built-in themes, starting with flat monochrome Light and Dark defaults (`mono-dark`, `mono-light`, `up-minimal-dark`, `up-minimal-light`, `monochrome-ink`, `nord-slate`) alongside popular editor and terminal palettes (`brogrammer`, `dracula`, `tokyo-night`, `one-dark`, `catppuccin-mocha`, `solarized-dark`, `gruvbox-dark`, `monokai-pro`, `github-dark`, `nord`, `ayu-dark`, `rose-pine`, `kanagawa`, `everforest`, and more).

```up
import ThemeRegistry, themeEmitCssVariables, designAuditCss from upkit.theme.tokens

func loadUserTheme() {
    reg = ThemeRegistry()
    reg.loadColorThemeFile("./themes/brogrammer.colortheme")
    theme = reg.get("brogrammer")
    css = themeEmitCssVariables(theme)
    issues = designAuditCss(css)
    print("Theme:", theme.name, "Audit issues:", len(issues))
}
```

`designAuditCss` flags accidental drop shadows (`box-shadow`, `drop-shadow`, `text-shadow`) and emoji characters so your UI stays consistent with the flat monochrome system. Read the [Theming and Media Guide](./guides/theming_and_media.md) for `.colortheme` syntax, JSON loading, and inline media widgets.

## 6. Keyboard Shortcuts, Routing, and Localization

Applications with multiple views and global keybindings can combine `ShortcutRegistry`, `Router`, `FocusManager`, and `I18nCatalog`:

```up
import ShortcutRegistry, makeKeyEvent from upkit.core.events
import Router, I18nCatalog from upkit.core.router

func setupNavigation() {
    shortcuts = ShortcutRegistry("macos")
    shortcuts.register("Mod+T", "tab:new", "New Tab", "global")
    print("Shortcut label:", shortcuts.displayChord("Mod+T"))

    ev = makeKeyEvent("workspace", "t", false, true, false, false)
    print("Resolved action:", shortcuts.resolve(ev, "global"))

    router = Router("/")
    router.register("/projects/:id")
    match = router.navigate("/projects/upterm")
    print("Matched pattern:", match.pattern, "id=", match.params["id"])

    i18n = I18nCatalog("en", "en")
    i18n.define("en", "welcome", "Welcome back, {name}")
    params = Map<str, str>()
    params["name"] = "upkit"
    print(i18n.translate("welcome", params))
}
```

## 7. Native Host, PTYs, Embedded JS, and Testing

When your application needs interactive OS shells, in-process JavaScript plugins, native desktop windows, or automated CI verification, use `NativeHost`, `FastJsRuntime`, and `HeadlessDriver`. The [Native Host and Testing Guide](./guides/native_and_testing.md) covers building the native bridge, spawning PTYs, evaluating JS safely, and writing headless E2E tests.

For the full list of exported classes and function signatures, continue to the [API Reference](./REFERENCE.md).
