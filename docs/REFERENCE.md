# upkit API 레퍼런스

이 문서는 `upkit`의 모든 공개 모듈, 열거형, 클래스, 함수를 계층별로 정리한 레퍼런스입니다. 각 항목은 실제 `src/` 소스 코드와 1:1로 대응하며 `camelCase` 메서드 명명 규칙을 따릅니다.

## 1. 코어 모듈 (`src/core/`)

### 1.1 `core.node`

UI 트리를 구성하고 비교하며 직렬화하는 핵심 타입입니다.

- `enum NodeKind`: `Box`, `Row`, `Column`, `Text`, `Heading`, `Code`, `Icon`, `Button`, `Input`, `TextArea`, `Toggle`, `Checkbox`, `Slider`, `Select`, `Tabs`, `Split`, `Scroll`, `VirtualList`, `Modal`, `Drawer`, `Popover`, `Menu`, `Palette`, `Toast`, `Table`, `Tree`, `Image`, `Audio`, `Video`, `Lightbox`, `Canvas`, `Terminal`, `Divider`, `Spacer`, `Badge`, `Kbd`, `Progress`
- `enum PatchOp`: `Replace`, `UpdateProps`, `UpdateStyles`, `UpdateText`, `InsertChild`, `RemoveChild`
- `class UiPatch(op: str, targetId: str, key: str, value: str, index: int)`
- `class UiNode(id: str, kind: str)`
  - `.setKey(k: str) -> UiNode`
  - `.setText(t: str) -> UiNode`
  - `.setProp(k: str, v: str) -> UiNode`
  - `.getProp(k: str, fallback: str) -> str`
  - `.setStyle(k: str, v: str) -> UiNode`
  - `.setAria(k: str, v: str) -> UiNode`
  - `.onEvent(eventName: str, actionId: str) -> UiNode`
  - `.addChild(child: UiNode) -> UiNode`
  - `.childCount() -> int`
- 트리 유틸리티 함수:
  - `uiCountNodes(root: UiNode) -> int`
  - `uiFindById(root: UiNode, targetId: str) -> UiNode?`
  - `uiFindIdsByRole(root: UiNode, role: str, out: list<str>) -> nil`
  - `uiCollectText(root: UiNode, acc: StrBuf) -> nil`
  - `uiDiffTrees(prev: UiNode, next: UiNode) -> list<UiPatch>`
  - `uiNodeToJson(node: UiNode) -> Json`

### 1.2 `core.reactive`

상태 보관, 배치 알림, 스냅샷 복원, 실행 취소 스택을 제공합니다.

- `class StateChange(key: str, oldVal: str, newVal: str, revision: int)`
- `class StateStore()`
  - `.get(key: str, fallback: str) -> str`
  - `.getInt(key: str, fallback: int) -> int`
  - `.getBool(key: str, fallback: bool) -> bool`
  - `.set(key: str, val: str) -> bool`
  - `.setInt(key: str, val: int) -> bool`
  - `.setBool(key: str, val: bool) -> bool`
  - `.subscribe(key: str, listenerId: str) -> nil`
  - `.unsubscribe(key: str, listenerId: str) -> nil`
  - `.beginBatch() -> nil`
  - `.commitBatch() -> list<str>`
  - `.flushNotifiedListeners() -> list<str>`
  - `.drainChanges() -> list<StateChange>`
  - `.snapshot() -> Map<str, str>`
  - `.restore(snap: Map<str, str>) -> nil`
- `class HistoryStack(maxSize: int)`
  - `.push(stateJson: str) -> nil`
  - `.canUndo() -> bool` / `.canRedo() -> bool`
  - `.undo() -> str` / `.redo() -> str` / `.current() -> str`

### 1.3 `core.layout`

화면 영역 계산, 분할창 트리, 히트 테스트, 가상 리스트 윈도우 계산을 담당합니다.

- `enum FlexDirection`: `Row`, `Column`
- `enum JustifyContent`: `Start`, `Center`, `End`, `SpaceBetween`
- `enum AlignItems`: `Start`, `Center`, `End`, `Stretch`
- `enum SplitAxis`: `Horizontal`, `Vertical`
- `class Rect(x: float, y: float, width: float, height: float)`
  - `.right() -> float`, `.bottom() -> float`, `.contains(px: float, py: float) -> bool`, `.inset(top, rightV, bottomV, left) -> Rect`
- `class LayoutItem(id, basis, grow, minSize, maxSize, crossSize)`
- `class ComputedBox(id: str, rect: Rect)`
- `class SplitNode(id: str, paneId: str)` 및 `splitMakeBranch(id, axis, ratio, first, second) -> SplitNode`
- `class VirtualRange(startIdx, endIdx, totalHeight, offsetY)`
- 함수:
  - `layoutComputeFlex(container, dir, justify, align, gap, items) -> list<ComputedBox>`
  - `layoutComputeGrid(container, cols, rowHeight, colGap, rowGap, ids) -> list<ComputedBox>`
  - `layoutComputeSplit(root, bounds, sashPx) -> list<ComputedBox>`
  - `layoutHitTest(boxes, px, py) -> str`
  - `layoutVirtualWindow(totalItems, itemHeight, viewportHeight, scrollTop, overscan) -> VirtualRange`

### 1.4 `core.events`

입력 이벤트 객체와 크로스플랫폼 단축키 레지스트리를 정의합니다.

- `enum EventKind`: `Click`, `DoubleClick`, `ContextMenu`, `Input`, `Change`, `Submit`, `KeyDown`, `KeyUp`, `MouseDown`, `MouseMove`, `MouseUp`, `Wheel`, `Paste`, `Drop`, `Resize`, `Focus`, `Blur`, `Custom`
- `class UiEvent(kind, targetId, actionId, value)`
- `makeKeyEvent(targetId, key, ctrl, meta, alt, shift) -> UiEvent`
- `makePasteEvent(targetId, mimeType, payload) -> UiEvent`
- `shortcutNormalizeChord(raw: str, platformName: str) -> str`
- `class ShortcutRegistry(platformName: str)`
  - `.register(chord, actionId, description, scope) -> nil`
  - `.resolve(ev: UiEvent, activeScope: str) -> str`
  - `.displayChord(raw: str) -> str`

### 1.5 `core.router`

라우팅, 키보드 포커스 이동, 다국어 번역, 이징 곡선을 제공합니다.

- `class Router(initialPath: str)`: `.register(pattern)`, `.currentPath()`, `.navigate(path)`, `.replace(path)`, `.canBack()`, `.canForward()`, `.back()`, `.forward()`, `.resolve(path)`
- `class FocusManager()`: `.setOrder(ids)`, `.focus(id)`, `.focusNext()`, `.focusPrev()`, `.pushTrap(ids)`, `.popTrap()`
- `class I18nCatalog(locale, fallbackLocale)`: `.setLocale(locale)`, `.define(locale, key, text)`, `.translate(key, params)`
- 애니메이션 함수: `easeLinear(t)`, `easeOutCubic(t)`, `easeInOutQuart(t)`, `tweenSample(fromVal, toVal, progress, reducedMotion)`

## 2. 테마 모듈 (`src/theme/tokens.up`)

- `enum ThemeMode`: `Light`, `Dark`, `System`
- `class ThemeSpec(id, name, mode)`: 캔버스, 표면, 텍스트, 보더, 액센트, 상태, 터미널 전경/배경, ANSI 16색 팔레트 필드 보관
- 기본 테마 생성 함수: `themeSungminDark()`, `themeSungminLight()`, `themeUpMinimalDark()`, `themeUpMinimalLight()`, `themeMonochromeInk()`, `themeNordSlate()`
- `class ThemeRegistry()`: `.register(spec)`, `.get(id)`, `.has(id)`, `.listIds()`, `.loadFromJson(raw)`
- 유틸리티: `themeEmitCssVariables(t)`, `designHasEmoji(text)`, `designIsValidRemixIcon(iconName)`, `designAuditCss(cssText)`

## 3. 위젯 모듈 (`src/widgets/widgets.up`)

- **레이아웃과 텍스트**: `uiBox`, `uiRow`, `uiColumn`, `uiSpacer`, `uiDivider`, `uiText`, `uiHeading`, `uiCode`, `uiIcon`, `uiBadge`, `uiKbd`
- **컨트롤과 폼 검증**: `uiButton`, `uiIconButton`, `uiToggle`, `uiCheckbox`, `uiSlider`, `uiSelect`, `uiTextInput`, `uiTextArea`, `uiSearchInput`, `validateRequired`, `validateLength`, `validateRange`
- **컨테이너와 오버레이**: `TabSpec`, `uiTabBar`, `uiSplitView`, `uiScrollView`, `uiModal`, `uiDrawer`, `uiToast`, `uiProgressBar`, `uiEmptyState`, `PaletteItem`, `fuzzyScore`, `uiCommandPalette`, `uiTable`
- **미디어와 벡터 그래픽**: `uiImageView`, `uiMediaLightbox`, `uiAudioPlayer`, `uiVideoPlayer`, `Canvas2D` (`.fillRect`, `.strokeLine`, `.circle`, `.label`, `.toSvg`, `.toNode`)

## 4. 플랫폼과 네이티브 모듈 (`src/platform/`)

### 4.1 `platform.platform`

- `enum ClipboardKind`: `Empty`, `Text`, `Image`, `Audio`, `Video`, `File`
- `class ClipboardPayload`, `class WindowConfig`
- `platformCurrentOs()`, `platformIsWsl()`, `platformConfigDir(appName)`, `platformMediaKindFromExt(ext)`, `platformMimeFromExt(ext)`, `platformMediaKindFromMime(mime)`, `platformClipboardFromFile(filePath)`, `platformClipboardFromDataUri(uri, label)`, `platformNativeLibFilename()`

### 4.2 `platform.native_host`

- `class NativeHost(searchHint: str)`
  - `.abiVersion()`, `.nativePlatform()`, `.windowAvailable()`
  - `.ptySpawn(shellCmd, cwd)`, `.ptyWrite(sid, data)`, `.ptyRead(sid)`, `.ptyResize(sid, cols, rows)`, `.ptyIsAlive(sid)`, `.ptyExitCode(sid)`, `.ptyClose(sid)`
  - `.jsEngineName()`, `.jsCreate()`, `.jsEvalInProcess(ctxId, code)`, `.jsDestroy(ctxId)`
- `class FastJsRuntime(searchHint: str)`: `.eval(code) -> JsEvalResult`, `.shutdown()`

### 4.3 `platform.renderer` 및 `platform.headless`

- `renderBaseCss(theme: ThemeSpec) -> str`
- `renderDocument(title: str, root: UiNode, theme: ThemeSpec) -> str`
- `class HeadlessDriver(platformName: str)`: `.mount(tree)`, `.setTheme(themeId)`, `.currentTheme()`, `.click(nodeId)`, `.input(nodeId, value)`, `.pressKey(...)`, `.paste(...)`, `.queryByRole(role)`, `.textContent()`, `.renderHtml(title)`, `.auditDesignCompliance()`

세부 활용 예제는 [레이아웃과 위젯 가이드](./guides/layout_and_widgets.md), [테마와 미디어 가이드](./guides/theming_and_media.md), [네이티브 호스트와 테스트 가이드](./guides/native_and_testing.md)에서 이어서 확인할 수 있습니다.
