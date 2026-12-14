<p align="center">
  <img src="./docs/assets/logo_dark.svg#gh-dark-mode-only" width="360" alt="upkit logo" />
  <img src="./docs/assets/logo_light.svg#gh-light-mode-only" width="360" alt="upkit logo" />
</p>

<h1 align="center">upkit</h1>

<p align="center">
  A cross-platform GUI toolkit written in <code>up</code> for Windows, Linux, and macOS.
</p>

`upkit` provides a unified component tree, reactive state store, layout engine, theme system, rich media widgets, native PTY bridge, and embedded JavaScript runtime for Windows, Linux, and macOS.

Because `upkit` follows `up`'s lexical scope memory model, widget trees, layout allocations, and native bridge handles are reclaimed deterministically with zero garbage collection pauses and zero reference counting overhead.

## Core Modules

`upkit` is organized into five cohesive layers that can be composed or tested independently.

- **Core Engine (`src/core/`)**: Virtual UI tree (`UiNode`), structural diffing (`uiDiffTrees`), batched reactive state with undo/redo (`StateStore`, `HistoryStack`), Flexbox, Grid, recursive split panes, and virtual scroll windowing (`layout.up`), cross-platform `Mod` shortcut normalization (`ShortcutRegistry`), URL routing, focus traps, localization (`I18nCatalog`), and easing curves.
- **Design System & Themes (`src/theme/`)**: Flat monochrome Light and Dark tokens with zero drop shadows, 4px spacing rhythm, `Gilroy` + `Pretendard` + `Roboto Mono` typography, and Remix Icons (`ri-*`) enforcement. Ships 45 built-in themes (`Sungmin Dark/Light`, `Up Minimal Dark/Light`, `Monochrome Ink`, `Nord Slate`, `Brogrammer`, `Dracula`, `Tokyo Night`, `One Dark/Light`, `Catppuccin Mocha/Macchiato/Frappe/Latte`, `Solarized Dark/Light`, `Gruvbox Dark/Light`, `Monokai Pro`, `GitHub Dark/Light`, `Nord`, `Ayu Dark/Mirage/Light`, `Rose Pine`, `Kanagawa`, `Everforest`, `Night Owl`, `Cobalt2`, `Material Ocean`, `SynthWave 84`, `Palenight`, `Horizon Dark`, `Vesper`, `Zenburn`, `Tomorrow Night`, `Snazzy`, `Cyberpunk`), full `.colortheme` file import/export, JSON theme loading, and static CSS/UI compliance auditing (`designAuditCss`).
- **Widget Library (`src/widgets/`)**: 40+ declarative widgets including layout primitives, form controls with validators, tabs, recursive split views, modals, slide-over drawers, fuzzy-search command palettes, tables, inline image zoom lightboxes, audio and video players, and SVG `Canvas2D`.
- **Cross-Platform Native Host (`native/`, `src/platform/`)**: Compiles `native/upkit_native.c` with `zig cc` and zero external GUI or JS headers. Exposes POSIX `forkpty` (Linux/macOS) and Win32 `CreatePseudoConsole` ConPTY (Windows), in-process JavaScriptCore FTL JIT (with V8 fallback), and native WebView hosting (GTK3/WebKit2GTK on Linux, AppKit/WKWebView on macOS, Win32/WebView2 on Windows) through `up`'s `alwaysinline` `dynlib` FFI (~1.96 ns per call).
- **Headless E2E Driver (`src/platform/headless.up`)**: Mounts UI trees, computes patches, simulates clicks, inputs, shortcuts, and clipboard media pastes, queries ARIA roles, renders Light/Dark HTML, and runs static design-style compliance audits without requiring a display server.

## Quick Start

Build the native bridge library, run the test suite with line coverage, lint the codebase, and run the showcase example:

```bash
./native/build_native.sh
up test --coverage tests/
up lint src/ tests/ examples/
up run examples/showcase_app.up
```

To use `upkit` from another `up` project, declare it in `upkg.toml`:

```toml
[dependencies]
upkit = "../upkit"
```

Then import modules directly from `upkit`:

```up
import UiNode from upkit.core.node
import ThemeRegistry from upkit.theme.tokens
import uiColumn, uiHeading, uiButton from upkit.widgets.widgets
```

## Documentation

| Guide | What it covers |
| --- | --- |
| [Developer Guide](./docs/GUIDE.md) | Architecture overview, UI trees, reactive state, layouts, shortcuts, and native integration |
| [API Reference](./docs/REFERENCE.md) | Complete module, class, enum, and function signatures across `core`, `theme`, `widgets`, and `platform` |
| [Layout & Widgets](./docs/guides/layout_and_widgets.md) | Flexbox, Grid, recursive `SplitNode`, virtual scrolling, form validation, and command palette |
| [Theming & Media](./docs/guides/theming_and_media.md) | Light/Dark tokens, `.colortheme` files, built-in palettes, clipboard media, and lightbox zoom |
| [Native Host & Testing](./docs/guides/native_and_testing.md) | `NativeHost`, PTY control, `FastJsRuntime`, and `HeadlessDriver` E2E verification |

## License

`upkit` is released under the Apache License 2.0.
