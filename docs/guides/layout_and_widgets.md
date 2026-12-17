# Layout and Widgets Guide

Desktop screens are built from two complementary layers in `upkit`:

1. **Layout solvers (`upkit.core.layout`)** calculate exact pixel rectangles (`x`, `y`, `width`, `height`) for sidebars, grids, split panes, and large scrollable lists in pure [`up`](https://github.com/KennethanCeyer/up).
2. **Declarative widgets (`upkit.widgets.widgets`)** assemble interactive controls such as forms, tabs, buttons, sliders, and keyboard quick-action popups into a `UiNode` tree.

Each section below explains when to use a feature, walks through the code, and shows the exact output or rendered visual result.

## 1. Arranging Panes with Flexbox and Grid

Use `layoutComputeFlex` when you have a fixed-width sidebar next to a main area that should expand to fill the remaining window width. Use `layoutComputeGrid` when you want equal-width cards arranged in uniform columns (for example, a file gallery or settings tiles).

```up
import Rect, LayoutItem, FlexDirection, JustifyContent, AlignItems, layoutComputeFlex, layoutComputeGrid from upkit.core.layout

func computePageLayout() {
    # Window bounds: x=0, y=0, width=1000, height=600
    bounds = Rect(0.0, 0.0, 1000.0, 600.0)

    # Sidebar starts at 220px (grow=0 -> fixed); main content grows (grow=1) to fill remaining space
    items = [
        LayoutItem("sidebar", 220.0, 0.0, 180.0, 300.0, 600.0),
        LayoutItem("content", 400.0, 1.0, 320.0, 0.0, 600.0)
    ]
    flexBoxes = layoutComputeFlex(bounds, FlexDirection.Row, JustifyContent.Start, AlignItems.Stretch, 1.0, items)
    print("sidebar:", flexBoxes[0].rect.x, flexBoxes[0].rect.width)
    print("content:", flexBoxes[1].rect.x, flexBoxes[1].rect.width)

    # 3 equal columns, each 120px tall, with 12px horizontal and vertical gaps
    cardBounds = Rect(0.0, 0.0, 900.0, 400.0)
    gridBoxes = layoutComputeGrid(cardBounds, 3, 120.0, 12.0, 12.0, ["c1", "c2", "c3", "c4", "c5", "c6"])
    print("grid card 0:", gridBoxes[0].rect.width, "x", gridBoxes[0].rect.height)
    print("grid card 3 (row 2):", gridBoxes[3].rect.x, gridBoxes[3].rect.y)
}
```

Resulting coordinates printed by the solver:

```text
sidebar: 0 220
content: 221 779
grid card 0: 292 x 120
grid card 3 (row 2): 0 132
```

Notice how `content` starts at `x=221` (220px sidebar + 1px divider gap) and automatically receives the exact remaining `779px` width.

## 2. Nested Split Panes and Click Hit-Testing

Many desktop tools (code editors, mail clients, log inspectors, and note apps) let users split the workspace horizontally or vertically and nest splits inside each other. `SplitNode` models a split tree: leaf nodes hold a single pane ID, and branch nodes created with `splitMakeBranch` divide space along `SplitAxis.Horizontal` (left/right) or `SplitAxis.Vertical` (top/bottom) at a chosen ratio (`0.1` to `0.9`).

After `layoutComputeSplit` returns every leaf pane's `Rect`, pass any mouse click `(px, py)` into `layoutHitTest` to find which pane the user clicked.

```up
import Rect, SplitAxis, SplitNode, splitMakeBranch, layoutComputeSplit, layoutHitTest from upkit.core.layout

func computeWorkspaceSplits() {
    left = SplitNode("n-main", "pane-editor")
    topRight = SplitNode("n-preview", "pane-preview")
    botRight = SplitNode("n-output", "pane-output")

    # Right half is split top/bottom (55% preview, 45% output)
    rightCol = splitMakeBranch("split-right", SplitAxis.Vertical, 0.55, topRight, botRight)
    # Whole window is split left/right (50% editor, 50% right column)
    rootSplit = splitMakeBranch("split-root", SplitAxis.Horizontal, 0.5, left, rightCol)

    boxes = layoutComputeSplit(rootSplit, Rect(0.0, 0.0, 1200.0, 800.0), 4.0)
    for i in range(len(boxes)) {
        b = boxes[i]
        print(b.id, "->", b.rect.x, b.rect.y, b.rect.width, b.rect.height)
    }

    # Check which pane contains a pointer click at (x=920, y=640)
    print("Clicked pane:", layoutHitTest(boxes, 920.0, 640.0))
}
```

Resulting pane geometry and hit-test output:

```text
pane-editor  -> 0   0   598 800
pane-preview -> 602 0   598 438
pane-output  -> 602 442 598 358
Clicked pane: pane-output
```

## 3. Handling Very Long Lists (Virtual Scrolling)

If an application needs to display 50,000 rows (such as a large CSV table, file search results, or audit log), building 50,000 widgets at once wastes memory and slows down rendering. Instead, call `layoutVirtualWindow` to compute the narrow slice of rows currently visible inside the viewport plus a few extra buffer rows (`overscan`) above and below.

```up
import layoutVirtualWindow from upkit.core.layout

func visibleRowRange(scrollTop: float) {
    # 50,000 total rows, 22px each, inside a 660px-tall viewport, scrolled to scrollTop
    win = layoutVirtualWindow(50000, 22.0, 660.0, scrollTop, 4)
    print("Build only rows:", win.startIdx, "to", win.endIdx)
    print("Total scroll height:", win.totalHeight, "px | top offset:", win.offsetY, "px")
}
```

For `scrollTop = 2200.0` (scrolled down 100 rows), only 39 rows are rendered instead of 50,000:

```text
Build only rows: 96 to 135
Total scroll height: 1100000 px | top offset: 2112 px
```

## 4. Forms, Validation, and Quick-Action Popups

2 common UI patterns in desktop apps are validated settings forms and keyboard-triggered quick-action popups (like the `Ctrl+K` / `Cmd+K` launcher in modern editors that filters menu actions as you type a few letters).

- **Form validation:** `validateRequired`, `validateLength`, and `validateRange` check user input before saving and return a `ValidationResult(ok, message)` you can show inline.
- **Quick-action popup (`uiCommandPalette`):** Pass a list of `PaletteItem` entries and the current search query. `fuzzyScore` automatically matches partial substrings and abbreviations (for example, typing `split` or `sph` surfaces `Split Pane Horizontally`) and ranks closer matches higher.

```up
import UiNode from upkit.core.node
import PaletteItem, uiColumn, uiRow, uiHeading, uiTextInput, uiSlider, uiToggle, uiButton, uiSplitView, uiCommandPalette, validateRequired, validateRange from upkit.widgets.widgets

func buildSettingsAndLauncher() -> UiNode {
    # Left side: settings form with input validation
    left = uiColumn("formPane", 12)
    left.addChild(uiHeading("fTitle", 2, "Editor Settings"))
    left.addChild(uiTextInput("nameIn", "workspace-notes", "Enter project name...", "form:name"))
    left.addChild(uiSlider("fontSl", 10.0, 24.0, 14.0, 1.0, "form:font"))
    left.addChild(uiToggle("wrapTg", "Word Wrap", true, "form:wrap"))
    left.addChild(
        uiRow("formBtns", 8)
            .addChild(uiButton("saveBtn", "Save Settings", "primary", "form:save"))
            .addChild(uiButton("resetBtn", "Reset", "secondary", "form:reset"))
    )

    # Check values before saving
    rName = validateRequired("workspace-notes", "Project Name")
    rFont = validateRange(14, 10, 24, "Font Size")
    print("valid name:", rName.ok, "| valid font:", rFont.ok)

    # Right side: Ctrl+K quick-action popup filtered by "split"
    items = [
        PaletteItem("split-h", "Split Pane Horizontally", "Mod+D", "ri-layout-column-line", "Workspace"),
        PaletteItem("split-v", "Split Pane Vertically", "Mod+Shift+D", "ri-layout-row-line", "Workspace"),
        PaletteItem("theme", "Toggle Light and Dark Theme", "Mod+Shift+L", "ri-contrast-2-line", "Theme")
    ]
    right = uiColumn("palettePane", 12)
    right.addChild(uiHeading("pTitle", 2, "Quick Actions Popup"))
    right.addChild(uiTextInput("palQ", "split", "Type a command...", "pal:query"))
    right.addChild(uiCommandPalette("cmdPal", true, "split", items, "pal:run"))

    return uiSplitView("mainSplit", "horizontal", 0.5, left, right)
}
```

### Rendered Visual Result

Mounting `buildSettingsAndLauncher()` with `HeadlessDriver` renders the exact split form and filtered `Ctrl+K` quick-action list shown below (notice that `Toggle Light and Dark Theme` is automatically filtered out because the user typed `split`):

<p align="center">
  <img src="../assets/guide_widgets_dark.png#gh-dark-mode-only" width="820" alt="Rendered upkit settings form and quick actions popup in dark mode" />
  <img src="../assets/guide_widgets_light.png#gh-light-mode-only" width="820" alt="Rendered upkit settings form and quick actions popup in light mode" />
</p>

## Next Steps

To style these screens across 88 Light and Dark palettes and display images, audio, or video inline, continue to the [Theming and Media Guide](./theming_and_media.md).
