# upkit API Reference

This reference lists all public modules, enums, classes, and functions exported by `upkit`.

## 1. Core (`src/core/`)

- `core.node`: `NodeKind`, `PatchOp`, `UiPatch`, `UiNode` (`.setKey`, `.setText`, `.setProp`, `.getProp`, `.setStyle`, `.setAria`, `.onEvent`, `.addChild`, `.childCount`), `uiCountNodes`, `uiFindById`, `uiFindIdsByRole`, `uiCollectText`, `uiDiffTrees`, `uiNodeToJson`
- `core.reactive`: `StateChange`, `StateStore` (`.get`, `.getInt`, `.getBool`, `.set`, `.setInt`, `.setBool`, `.subscribe`, `.unsubscribe`, `.beginBatch`, `.commitBatch`, `.flushNotifiedListeners`, `.drainChanges`, `.snapshot`, `.restore`), `HistoryStack` (`.push`, `.canUndo`, `.canRedo`, `.undo`, `.redo`, `.current`)
- `core.layout`: `FlexDirection`, `JustifyContent`, `AlignItems`, `SplitAxis`, `Rect`, `LayoutItem`, `ComputedBox`, `SplitNode`, `splitMakeBranch`, `VirtualRange`, `layoutComputeFlex`, `layoutComputeGrid`, `layoutComputeSplit`, `layoutHitTest`, `layoutVirtualWindow`
- `core.events`: `EventKind`, `UiEvent`, `makeKeyEvent`, `makePasteEvent`, `shortcutNormalizeChord`, `ShortcutRegistry` (`.register`, `.resolve`, `.displayChord`)
- `core.router`: `RouteMatch`, `Router`, `FocusManager`, `I18nCatalog`, `easeLinear`, `easeOutCubic`, `easeInOutQuart`, `tweenSample`

## 2. Theme (`src/theme/tokens.up`)

- `ThemeMode` (`Light`, `Dark`, `System`)
- `ThemeSpec` and `ThemeRegistry` (88 built-in themes including `mono-dark`, `mono-light`, `brogrammer`, `dracula`, `tokyo-night`, `one-dark`, `catppuccin-mocha`, `kanagawa`, `rose-pine`, `vesper`, `oxocarbon-dark`, `flexoki-dark`, `campbell`, plus `.loadFromJson`, `.loadColorThemeContent`, `.loadColorThemeFile`, `.exportColorTheme`)
- `themeEmitCssVariables`, `designHasEmoji`, `designIsValidRemixIcon`, `designAuditCss`

## 3. Widgets (`src/widgets/widgets.up`)

- Layout and text: `uiBox`, `uiRow`, `uiColumn`, `uiSpacer`, `uiDivider`, `uiText`, `uiHeading`, `uiCode`, `uiIcon`, `uiBadge`, `uiKbd`
- Controls and validation: `uiButton`, `uiIconButton`, `uiToggle`, `uiCheckbox`, `uiSlider`, `uiSelect`, `uiTextInput`, `uiTextArea`, `uiSearchInput`, `validateRequired`, `validateLength`, `validateRange`
- Containers and overlays: `TabSpec`, `uiTabBar`, `uiSplitView`, `uiScrollView`, `uiModal`, `uiDrawer`, `uiToast`, `uiProgressBar`, `uiEmptyState`, `PaletteItem`, `fuzzyScore`, `uiCommandPalette`, `uiTable`
- Media and graphics: `uiImageView`, `uiMediaLightbox`, `uiAudioPlayer`, `uiVideoPlayer`, `Canvas2D`

## 4. Platform (`src/platform/`)

- `platform.platform`: `ClipboardKind`, `ClipboardPayload`, `WindowConfig`, `platformCurrentOs`, `platformIsWsl`, `platformDirOf`, `platformTempDir`, `platformConfigDir`, `platformMediaKindFromExt`, `platformMimeFromExt`, `platformMediaKindFromMime`, `platformClipboardFromFile`, `platformClipboardFromDataUri`, `platformNativeLibFilename`
- `platform.native_host`: `NativeHost` (PTY, JSC FTL, native window), `JsEvalResult`, `FastJsRuntime`
- `platform.renderer` and `platform.headless`: `renderBaseCss`, `renderDocument`, `HeadlessDriver`
