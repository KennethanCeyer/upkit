<p align="center">
  <img src="./docs/assets/logo_dark.svg#gh-dark-mode-only" width="380" alt="upkit logo" />
  <img src="./docs/assets/logo_light.svg#gh-light-mode-only" width="380" alt="upkit logo" />
</p>

<p align="center">
  A cross-platform GUI toolkit written in <a href="https://github.com/KennethanCeyer/up"><code>up</code></a> for Windows, Linux, and macOS.
</p>

<p align="center">
  <a href="https://github.com/KennethanCeyer/upkit/actions/workflows/ci.yml"><img src="https://img.shields.io/github/actions/workflow/status/KennethanCeyer/upkit/ci.yml?branch=main&style=flat&label=CI&labelColor=222222" alt="CI" /></a>
  <a href="https://github.com/KennethanCeyer/upkit/releases"><img src="https://img.shields.io/github/v/release/KennethanCeyer/upkit?style=flat&label=release&labelColor=222222&color=555555" alt="Release" /></a>
  <a href="./LICENSE"><img src="https://img.shields.io/github/license/KennethanCeyer/upkit?style=flat&label=license&labelColor=222222&color=555555" alt="License" /></a>
  <a href="https://github.com/KennethanCeyer/up"><img src="https://img.shields.io/badge/built%20with-up-555555?style=flat&labelColor=222222" alt="Built with up" /></a>
</p>

`upkit` lets you build desktop apps in [`up`](https://github.com/KennethanCeyer/up) using declarative widgets, reactive state, 88 Light and Dark themes, native OS [pseudo-terminals](https://en.wikipedia.org/wiki/Pseudoterminal), embedded JavaScript plugins, and a headless test driver. Memory is reclaimed on scope exit with no garbage collection pauses.

<p align="center">
  <img src="./docs/assets/sample_app_dark.png#gh-dark-mode-only" width="820" alt="upkit sample task app in dark mode" />
  <img src="./docs/assets/sample_app_light.png#gh-light-mode-only" width="820" alt="upkit sample task app in light mode" />
</p>

<p align="center">
  Built with <code>upkit</code> widgets and adaptive Light/Dark themes. <a href="./docs/guides/sample_app.md">Follow the Sample App Tutorial</a> or inspect <a href="./examples/task_app.up">examples/task_app.up</a>.
</p>

## Quick Example

Create a split-pane screen with tabs, an input field, and buttons in a few lines of [`up`](https://github.com/KennethanCeyer/up), then mount, interact, and render it with `HeadlessDriver`:

```up
import TabSpec, uiColumn, uiRow, uiHeading, uiTextInput, uiButton, uiTabBar, uiSplitView from upkit.widgets.widgets
import HeadlessDriver from upkit.platform.headless

func main() {
    tabs = [
        TabSpec("tasks", "Tasks", "ri-checkbox-multiple-line", false),
        TabSpec("done", "Done", "ri-archive-line", false)
    ]

    left = uiColumn("left", 12)
    left.addChild(uiHeading("title", 2, "My Tasks"))
    left.addChild(
        uiRow("inputRow", 8)
            .addChild(uiTextInput("draft", "Write sample app guide", "Add a task...", "task:draft"))
            .addChild(uiButton("addBtn", "Add", "primary", "task:add"))
    )

    right = uiColumn("right", 12)
    right.addChild(uiHeading("detail", 3, "Verify Light and Dark theme tokens"))
    right.addChild(uiButton("doneBtn", "Mark Complete", "primary", "task:complete"))

    root = uiColumn("root", 0)
    root.addChild(uiTabBar("tabs", tabs, "tasks", "tab:select", "tab:close"))
    root.addChild(uiSplitView("split", "horizontal", 0.54, left, right))

    drv = HeadlessDriver("linux")
    drv.mount(root)
    print("rendered:", len(drv.renderHtml("My Tasks")), "B | click:", drv.click("addBtn"), "| issues:", len(drv.auditDesignCompliance()))
}
```

Run the bundled sample app from the repository root to see the rendered output and interaction checks:

```bash
up run examples/task_app.up
```

```text
upkit task_app | dark: 12379 B | light: 12360 B | click: task:add | key: task:new | design issues: 0
```

Want to walk through project setup, state management, keyboard shortcuts, and theme switching step by step? Start with the [Sample App Tutorial](./docs/guides/sample_app.md).

## Installation

Install the native runtime bridge (requires [Zig](https://github.com/ziglang/zig) and `git`, plus [`up`](https://github.com/KennethanCeyer/up) to build and run apps):

```bash
curl -fsSL https://raw.githubusercontent.com/KennethanCeyer/upkit/main/install.sh | sh
```

With `wget`:

```bash
wget -qO- https://raw.githubusercontent.com/KennethanCeyer/upkit/main/install.sh | sh
```

Clone `upkit` next to your project and add it to `upkg.toml`:

```toml
[dependencies]
upkit = "../upkit"
```

To verify your local checkout, build the native bridge and run the tests:

```bash
git clone https://github.com/KennethanCeyer/upkit.git
cd upkit
./native/build_native.sh
up test tests/
```

## Use Case: upterm

[`upterm`](https://github.com/KennethanCeyer/upterm) is a cross-platform desktop terminal emulator built on `upkit` for Windows, Linux, and macOS.

<p align="center">
  <img src="./docs/assets/usecase_upterm_dark.png#gh-dark-mode-only" width="820" alt="upterm desktop terminal built with upkit in dark mode" />
  <img src="./docs/assets/usecase_upterm_light.png#gh-light-mode-only" width="820" alt="upterm desktop terminal built with upkit in light mode" />
</p>

- **Tabs and nested splits:** Uses `uiTabBar`, `uiSplitView`, and `layoutComputeSplit` to manage multi-pane terminal workspaces.
- **Cross-platform shells:** Spawns `zsh`, `bash`, [PowerShell](https://github.com/PowerShell/PowerShell), CMD, and [WSL](https://github.com/microsoft/WSL) via `NativeHost` (POSIX `forkpty` and Windows ConPTY).
- **Themes and inline media:** Uses `ThemeRegistry` (88 built-in themes plus `.colortheme` files) and `uiImageView` / `uiMediaLightbox` for inline previews.
- **In-process JS plugins:** Runs custom `@` commands and extensions through `FastJsRuntime` ([JavaScriptCore](https://en.wikipedia.org/wiki/WebKit#JavaScriptCore) FTL JIT with [V8](https://github.com/v8/v8) fallback).

## Documentation

Read the focused guides below when you are ready to explore specific features:

| Guide | What it covers |
| --- | --- |
| [Sample App Tutorial](./docs/guides/sample_app.md) | Build and run your first Light/Dark task app step by step |
| [Developer Guide](./docs/GUIDE.md) | Reactive state, undo/redo, layouts, shortcuts, routing, and theming |
| [Layout and Widgets](./docs/guides/layout_and_widgets.md) | Flexbox, Grid, recursive split panes, virtual scrolling, forms, and command palette |
| [Theming and Media](./docs/guides/theming_and_media.md) | 88 built-in palettes, `.colortheme` files, clipboard media, and lightbox zoom |
| [Native Host and Testing](./docs/guides/native_and_testing.md) | Building the native C bridge, PTY control, embedded JS, and headless E2E tests |
| [API Reference](./docs/REFERENCE.md) | Exported modules, classes, enums, and function signatures |

## Security and Limitations

> [!WARNING]
> **Native FFI, PTY, and embedded JavaScript boundaries.** `upkit` loads a native C library via dynamic [FFI](https://en.wikipedia.org/wiki/Foreign_function_interface), spawns OS pseudo-terminals, and evaluates JavaScript inside the host process.

- **Process and filesystem access:** PTY sessions spawned through `NativeHost` inherit host user permissions; validate user input and shell arguments.
- **Embedded JavaScript isolation:** `FastJsRuntime` catches JavaScript exceptions to prevent host crashes, but is not an OS-level sandbox for untrusted code.
- **No warranty:** `upkit` is built on the experimental [`up`](https://github.com/KennethanCeyer/up) toolchain and is provided as-is without warranty or liability.

## License

`upkit` is released under the [Apache License 2.0](LICENSE).
