# upkit Developer Guide

This guide walks through building cross-platform desktop applications with `upkit`, covering UI trees, reactive state, layouts, shortcuts, `.colortheme` palettes, rich media widgets, native FFI bridges, and headless E2E testing.

## 1. Architecture Overview

`upkit` keeps application logic, layout math, theming, and widget trees in pure `up`, isolating OS integrations behind a thin C bridge (`native/upkit_native.c`) loaded via `up`'s `alwaysinline` `dynlib` FFI (~1.96 ns per call).

The update cycle runs in four predictable steps:

1. User or system input arrives as a `UiEvent`.
2. Shortcut and application handlers update `StateStore`.
3. Declarative widget builders produce a fresh `UiNode` tree.
4. `uiDiffTrees` computes structural patches, and the renderer or `HeadlessDriver` applies them.

## 2. UI Trees and Widgets

Every screen element is a `UiNode` carrying an `id`, `kind`, text content, properties, inline styles, ARIA metadata, event bindings, and child nodes. Prefer the builders in `src/widgets/widgets.up` (`uiColumn`, `uiRow`, `uiButton`, `uiTabBar`, `uiSplitView`, `uiDrawer`, `uiCommandPalette`, `uiImageView`, `uiMediaLightbox`, `uiAudioPlayer`, `uiVideoPlayer`, `Canvas2D`) so accessibility roles and Remix Icon (`ri-*`) rules stay consistent.

## 3. Reactive State and History

Store application state in `StateStore`, wrap multi-key updates in `beginBatch()` and `commitBatch()`, and pair editable state with `HistoryStack` for bounded undo/redo.

## 4. Layout Engine

`src/core/layout.up` computes exact `Rect` geometry in pure `up`:

- `layoutComputeFlex` for row/column flex distribution, growth weights, and min/max clamping.
- `layoutComputeGrid` for fixed-column grids.
- `layoutComputeSplit` for arbitrary nested horizontal and vertical `SplitNode` panes.
- `layoutVirtualWindow` for O(visible) windowed scrolling over large logs or terminal scrollback.

## 5. Themes, `.colortheme` Files, and Design Auditing

`ThemeRegistry` includes 45 built-in themes (flat monochrome Light/Dark palettes plus Brogrammer, Dracula, Tokyo Night, One Dark/Light, Catppuccin, Solarized, Gruvbox, Monokai Pro, GitHub, Nord, Ayu, Rose Pine, Kanagawa, Everforest, Night Owl, Cobalt2, Vesper, Zenburn, Snazzy, and Cyberpunk). Load external palettes via `loadColorThemeFile(path)` or `loadFromJson(raw)`, and validate rendered CSS with `designAuditCss` to guarantee zero drop shadows and zero emojis.

## 6. Native Host, PTY, and Fast JS Runtime

`NativeHost` wraps `libupkit_native.so` (Linux), `libupkit_native.dylib` (macOS), and `upkit_native.dll` (Windows):

- Native PTYs via POSIX `forkpty` (Linux/macOS) and Win32 `CreatePseudoConsole` ConPTY (Windows).
- In-process JavaScriptCore FTL JIT (`FastJsRuntime`) with V8 worker fallback.
- Native WebView window hosting (GTK3/WebKit2GTK, AppKit/WKWebView, Win32/WebView2).

See [API Reference](./REFERENCE.md) for the complete symbol list and [Native Host & Testing](./guides/native_and_testing.md) for build and E2E test commands.
