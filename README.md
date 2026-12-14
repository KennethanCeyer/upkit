<p align="center">
  <img src="./docs/assets/logo_dark.svg#gh-dark-mode-only" width="380" alt="upkit logo" />
  <img src="./docs/assets/logo_light.svg#gh-light-mode-only" width="380" alt="upkit logo" />
</p>

<p align="center">
  A cross-platform GUI toolkit written in <a href="https://github.com/KennethanCeyer/up"><code>up</code></a> for building desktop applications on Windows, Linux, and macOS.
</p>

`upkit` gives [`up`](https://github.com/KennethanCeyer/up) developers everything needed to build responsive desktop applications from a single codebase. It combines declarative widgets, reactive state management, layout geometry, 88 built-in Light and Dark themes, rich media viewers, native OS [pseudo-terminals](https://en.wikipedia.org/wiki/Pseudoterminal) (PTY), an embedded JavaScript engine, and a headless test driver. Because `upkit` follows [`up`](https://github.com/KennethanCeyer/up)'s [lexical scope](https://en.wikipedia.org/wiki/Scope_(computer_science)#Lexical_scope) memory model, widget trees, layout buffers, and native bridge resources are freed deterministically without garbage collection pauses.

The sections below walk through installing the native bridge, writing your first screens with representative code snippets, and seeing how a full desktop application uses `upkit` in practice.

## Installation

Getting started with `upkit` takes two steps: installing the native runtime library on your machine and declaring `upkit` in your project manifest.

### 1. Install the Native Runtime Bridge

Install the prebuilt native bridge library (`libupkit_native.so` on Linux, `libupkit_native.dylib` on macOS, or `upkit_native.dll` on Windows) into `~/.local/lib/upkit` with one command. Building the bridge requires [Zig](https://github.com/ziglang/zig) (`zig`) and `git`, and running `upkit` applications requires the [`up`](https://github.com/KennethanCeyer/up) toolchain.

```bash
curl -fsSL https://raw.githubusercontent.com/KennethanCeyer/upkit/main/install.sh | sh
```

If you prefer `wget`, run the same installer with:

```bash
wget -qO- https://raw.githubusercontent.com/KennethanCeyer/upkit/main/install.sh | sh
```

### 2. Add `upkit` to Your Project

Clone `upkit` next to your application repository and add it under `[dependencies]` in your `upkg.toml` file:

```toml
[dependencies]
upkit = "../upkit"
```

### 3. Run the Bundled Showcase and Tests

To verify your local setup right away, clone `upkit`, compile the native bridge, run the test suite, and launch the showcase example:

```bash
git clone https://github.com/KennethanCeyer/upkit.git
cd upkit
./native/build_native.sh
up test tests/
up run examples/showcase_app.up
```

With the library installed and verified, you can start assembling screens, state, and native integrations in your own [`up`](https://github.com/KennethanCeyer/up) files.

## Usage Guide

Each example below shows a common task using `upkit`'s public modules. You can copy these patterns directly into your application and combine them as your interface grows.

### Build a Screen with Tabs and Split Panes

Construct your interface by composing widget builders into a `UiNode` tree. Every builder assigns accessibility roles and validates [Remix Icon](https://github.com/Remix-Design/RemixIcon) (`ri-*`) names automatically.

```up
import TabSpec, uiColumn, uiRow, uiHeading, uiText, uiButton, uiTabBar, uiSplitView from upkit.widgets.widgets
import HeadlessDriver from upkit.platform.headless

func main() {
    tabs = [
        TabSpec("overview", "Overview", "ri-layout-grid-line", false),
        TabSpec("logs", "Logs", "ri-terminal-box-line", true)
    ]

    leftPane = uiColumn("left", 8)
    leftPane.addChild(uiHeading("title", 2, "Workspace"))
    leftPane.addChild(uiText("subtitle", "Cross-platform desktop UI in up.", "secondary"))
    leftPane.addChild(
        uiRow("actions", 8)
            .addChild(uiButton("runBtn", "Run Task", "primary", "task:run"))
            .addChild(uiButton("themeBtn", "Switch Theme", "secondary", "theme:toggle"))
    )

    rightPane = uiColumn("right", 8)
    rightPane.addChild(uiHeading("outputTitle", 3, "Output"))
    rightPane.addChild(uiText("outputBody", "Ready.", "secondary"))

    root = uiColumn("root", 0)
    root.addChild(uiTabBar("tabs", tabs, "overview", "tab:select", "tab:close"))
    root.addChild(uiSplitView("split", "horizontal", 0.45, leftPane, rightPane))

    drv = HeadlessDriver("linux")
    drv.mount(root)
    html = drv.renderHtml("Workspace")
    print("Rendered HTML bytes:", len(html))
}
```

### Manage Reactive State and Themes

Store UI state in `StateStore` and batch related updates so listeners only fire once per change. Pair it with `ThemeRegistry` to switch across 88 built-in themes or load custom `.colortheme` files from disk.

```up
import StateStore, HistoryStack from upkit.core.reactive
import ThemeRegistry, themeEmitCssVariables from upkit.theme.tokens

func configureApp() {
    store = StateStore()
    store.subscribe("theme", "renderer")

    store.beginBatch()
    store.set("theme", "mono-dark")
    store.setInt("fontSize", 14)
    notified = store.commitBatch()
    print("Notified listeners:", len(notified))

    history = HistoryStack(50)
    history.push("draft v1")
    history.push("draft v2")
    prev = history.undo()
    print("Reverted to:", prev)

    themes = ThemeRegistry()
    themes.loadColorThemeFile("./themes/custom.colortheme")
    active = themes.get(store.get("theme", "mono-dark"))
    css = themeEmitCssVariables(active)
    print("Active theme:", active.name, "CSS bytes:", len(css))
}
```

### Spawn a Native PTY or Run Embedded JavaScript

Applications that host interactive shells or user plugins can talk directly to the OS through `NativeHost` and `FastJsRuntime` without writing C boilerplate.

```up
import time
import NativeHost, FastJsRuntime from upkit.platform.native_host

func runNativeTools() {
    host = NativeHost("native")
    sid = host.ptySpawn("/bin/sh", "/tmp")
    host.ptyResize(sid, 120, 40)
    host.ptyWrite(sid, "echo hello from upkit\nexit 0\n")
    time.sleepMs(50)
    print(host.ptyRead(sid))
    host.ptyClose(sid)

    js = FastJsRuntime("native")
    res = js.eval("JSON.stringify({ total: 12 + 8, engine: 'ready' })")
    if res.ok {
        print("Plugin result:", res.output)
    }
    js.shutdown()
}
```

### Test Interactions Without a Display Server

`HeadlessDriver` lets you mount screens, click buttons, dispatch platform-normalized keyboard shortcuts (`Mod+K` maps to `Cmd+K` on macOS and `Ctrl+K` on Windows and Linux), and audit rendered CSS in CI without opening a desktop window.

```up
import HeadlessDriver from upkit.platform.headless
import uiColumn, uiButton from upkit.widgets.widgets

func verifyInteractions() {
    drv = HeadlessDriver("macos")
    drv.shortcuts.register("Mod+K", "palette:open", "Command Palette", "global")

    root = uiColumn("root", 8)
    root.addChild(uiButton("save", "Save", "primary", "doc:save"))
    drv.mount(root)

    clickAction = drv.click("save")
    keyAction = drv.pressKey("root", "k", false, true, false, false, "global")
    issues = drv.auditDesignCompliance()

    print("Click:", clickAction, "Shortcut:", keyAction, "Design issues:", len(issues))
}
```

These four patterns cover the core building blocks of an `upkit` app. To see how they fit together in a shipping desktop program, look at [`upterm`](https://github.com/KennethanCeyer/upterm) next.

## Use Case: upterm

[`upterm`](https://github.com/KennethanCeyer/upterm) is a cross-platform desktop terminal emulator built on `upkit` for Windows, Linux, and macOS. It demonstrates how `upkit`'s widgets, layout math, theme engine, native PTY bridge, and embedded JavaScript runtime work together in a real application.

<p align="center">
  <img src="./docs/assets/usecase_upterm_dark.png#gh-dark-mode-only" width="820" alt="upterm desktop terminal built with upkit in dark mode" />
  <img src="./docs/assets/usecase_upterm_light.png#gh-light-mode-only" width="820" alt="upterm desktop terminal built with upkit in light mode" />
</p>

Every visible area of `upterm` maps directly to a reusable capability in `upkit`:

- **Multi-tab workspace and recursive split panes:** `upterm` uses `uiTabBar`, `uiSplitView`, and `layoutComputeSplit` to arrange nested horizontal and vertical terminal panes, resize split ratios smoothly, and focus active panes.
- **Native shells across operating systems:** Each pane connects to `zsh`, `bash`, `fish`, [PowerShell](https://github.com/PowerShell/PowerShell), CMD, or [WSL](https://github.com/microsoft/WSL) through `NativeHost`'s POSIX `forkpty` and Windows [ConPTY](https://en.wikipedia.org/wiki/Pseudoterminal) bindings.
- **Adaptive monochrome UI and 88 themes:** `ThemeRegistry` drives the Light and Dark interface tokens (`mono-dark` and `mono-light`) alongside 86 additional color palettes and user-supplied `.colortheme` files.
- **Inline media previews and zoom lightbox:** Pasting or attaching images, audio clips, or videos renders flat preview cards inside the terminal scrollback via `uiImageView`, `uiAudioPlayer`, `uiVideoPlayer`, and `uiMediaLightbox`.
- **JavaScript plugins and custom `@` commands:** Extensions such as `@calc`, `youtube-preview`, and `json-inspector` run in-process through `FastJsRuntime` ([JavaScriptCore](https://en.wikipedia.org/wiki/WebKit#JavaScriptCore) FTL JIT with automatic [V8](https://github.com/v8/v8) fallback) with exception isolation so a failing plugin never terminates the terminal.

Seeing `upterm` in action illustrates the range of features available out of the box. The summary below groups `upkit`'s capabilities by what they help you build.

## Key Capabilities

`upkit` organizes its toolkit into focused layers that you can adopt together or use individually.

- **Declarative Widgets and Forms:** Over 40 ready-to-use widgets covering layouts (`uiRow`, `uiColumn`, `uiSplitView`, `uiScrollView`), navigation (`uiTabBar`, `uiDrawer`, `uiModal`, `uiCommandPalette` with fuzzy matching), data tables (`uiTable`), form inputs with built-in validators (`validateRequired`, `validateLength`, `validateRange`), inline media players, and vector `Canvas2D`.
- **Deterministic Layout Engine:** Pure [`up`](https://github.com/KennethanCeyer/up) layout solvers for [Flexbox](https://en.wikipedia.org/wiki/CSS_Flexible_Box_Layout) (`layoutComputeFlex`), uniform grids (`layoutComputeGrid`), nested split trees (`layoutComputeSplit`), pointer hit-testing (`layoutHitTest`), and virtualized scroll windows (`layoutVirtualWindow`) for large logs or lists.
- **Reactive State, Routing, and Shortcuts:** `StateStore` with batched updates and snapshots, `HistoryStack` for undo/redo, URL `Router`, `FocusManager`, `I18nCatalog`, animation easing helpers, and cross-platform `ShortcutRegistry` (`Mod` normalization).
- **Theme System and Design Auditing:** Adaptive Light and Dark monochrome tokens with zero drop shadows, 4px spacing tokens, Remix Icon validation, 88 built-in developer palettes, `.colortheme` and JSON import/export, and `designAuditCss` to catch style regressions automatically.
- **Cross-Platform Native Host and Headless Testing:** A self-contained C bridge compiled with `zig cc` exposing POSIX and Windows PTYs, native desktop windows ([GTK3](https://github.com/GNOME/gtk)/WebKit2GTK on Linux, [AppKit](https://en.wikipedia.org/wiki/AppKit)/WKWebView on macOS, [Win32](https://en.wikipedia.org/wiki/Windows_API)/WebView2 on Windows), in-process JavaScriptCore FTL JIT, and `HeadlessDriver` for fast E2E tests.

When you are ready to go deeper into a specific area, explore the topic guides listed below.

## Documentation

| Guide | What you will learn |
| --- | --- |
| [Developer Guide](./docs/GUIDE.md) | Step-by-step walkthrough covering screens, reactive state, layouts, theming, native host, and testing |
| [Layout and Widgets](./docs/guides/layout_and_widgets.md) | Flexbox, Grid, recursive `SplitNode` panes, virtual scroll windows, form validation, and command palettes |
| [Theming and Media](./docs/guides/theming_and_media.md) | Switching Light and Dark modes, `.colortheme` import/export, clipboard media classification, and lightbox zoom |
| [Native Host and Testing](./docs/guides/native_and_testing.md) | Building native libraries, spawning PTYs, running embedded JavaScript, and writing headless E2E tests |
| [API Reference](./docs/REFERENCE.md) | Complete index of exported modules, classes, enums, and functions |

Before deploying an application that embeds PTYs or JavaScript plugins, review the security boundaries outlined in the next section.

## Security and Limitations

> [!WARNING]
> **Native FFI, PTY, and embedded JavaScript execution boundaries.** `upkit` loads a native C library via dynamic [FFI](https://en.wikipedia.org/wiki/Foreign_function_interface), spawns interactive OS pseudo-terminals, and evaluates JavaScript inside the host process.

Keep the following operational boundaries in mind when embedding `upkit`:

- **Process and filesystem access:** PTY sessions spawned through `NativeHost` inherit the host user's permissions and environment. Applications must validate user input and restrict shell arguments according to their threat model.
- **Embedded JavaScript isolation:** `FastJsRuntime` catches JavaScript exceptions so host crashes are avoided, but it is not a hardened OS-level sandbox for untrusted code. Run untrusted scripts only inside dedicated process or container isolation.
- **Environment responsibility and liability:** Security depends on host OS configuration, native library integrity, and application-level access controls. `upkit` is built on the experimental [`up`](https://github.com/KennethanCeyer/up) toolchain and is provided as-is without warranty or liability.

## License

`upkit` is released under the [Apache License 2.0](LICENSE).
