# Layout and Widgets Guide

This guide explains how to arrange screens with `upkit`'s pure [`up`](https://github.com/KennethanCeyer/up) layout solvers and assemble interactive forms, split workspaces, and fuzzy command palettes with the widget library.

## 1. Flexbox and Grid Layouts

Use `layoutComputeFlex` when items should share remaining space along a row or column with minimum and maximum bounds, and use `layoutComputeGrid` when you want uniform multi-column tiles.

```up
import Rect, LayoutItem, FlexDirection, JustifyContent, AlignItems, layoutComputeFlex, layoutComputeGrid from upkit.core.layout

func computePageLayout() {
    bounds = Rect(0.0, 0.0, 1000.0, 600.0)
    items = [
        LayoutItem("nav", 220.0, 0.0, 180.0, 300.0, 600.0),
        LayoutItem("content", 400.0, 1.0, 320.0, 0.0, 600.0)
    ]
    flexBoxes = layoutComputeFlex(bounds, FlexDirection.Row, JustifyContent.Start, AlignItems.Stretch, 1.0, items)
    print("Content width:", flexBoxes[1].rect.width)

    cardBounds = Rect(0.0, 0.0, 900.0, 400.0)
    gridBoxes = layoutComputeGrid(cardBounds, 3, 120.0, 12.0, 12.0, ["c1", "c2", "c3", "c4", "c5", "c6"])
    print("Grid items positioned:", len(gridBoxes))
}
```

## 2. Recursive Split Panes and Hit-Testing

For terminals, code editors, and multi-pane dashboards, combine `SplitNode` and `splitMakeBranch` to build arbitrary nested horizontal and vertical splits. Pass the resulting `ComputedBox` list to `layoutHitTest` to find which pane sits under a pointer coordinate.

```up
import Rect, SplitAxis, SplitNode, splitMakeBranch, layoutComputeSplit, layoutHitTest from upkit.core.layout

func computeWorkspaceSplits() {
    left = SplitNode("n-main", "pane-main")
    topRight = SplitNode("n-preview", "pane-preview")
    botRight = SplitNode("n-console", "pane-console")

    rightCol = splitMakeBranch("split-right", SplitAxis.Vertical, 0.55, topRight, botRight)
    rootSplit = splitMakeBranch("split-root", SplitAxis.Horizontal, 0.5, left, rightCol)

    boxes = layoutComputeSplit(rootSplit, Rect(0.0, 0.0, 1200.0, 800.0), 4.0)
    hit = layoutHitTest(boxes, 920.0, 640.0)
    print("Focused pane under pointer:", hit)
}
```

## 3. Virtual Scroll Windows

When displaying tens of thousands of log lines or terminal scrollback rows, call `layoutVirtualWindow` so you only build widgets for the currently visible slice plus overscan rows.

```up
import layoutVirtualWindow from upkit.core.layout

func visibleLogSlice(scrollTop: float) {
    win = layoutVirtualWindow(50000, 22.0, 660.0, scrollTop, 4)
    print("Render rows:", win.startIdx, "to", win.endIdx, "offsetPx:", win.offsetY)
}
```

## 4. Forms and Validation

Combine input widgets (`uiTextInput`, `uiTextArea`, `uiSelect`, `uiToggle`, `uiCheckbox`, `uiSlider`) with the built-in validators (`validateRequired`, `validateLength`, `validateRange`) to check user input before submitting changes.

```up
import uiColumn, uiTextInput, uiSlider, uiButton, validateRequired, validateLength, validateRange from upkit.widgets.widgets

func buildProfileForm(name: str, fontSize: int) -> UiNode {
    form = uiColumn("profileForm", 12)
    form.addChild(uiTextInput("nameInput", name, "Display name", "profile:name"))
    form.addChild(uiSlider("fontSlider", 10.0, 24.0, float(fontSize), 1.0, "profile:font"))
    form.addChild(uiButton("saveBtn", "Save Changes", "primary", "profile:save"))

    r1 = validateRequired(name, "Name")
    r2 = validateLength(name, 2, 40, "Name")
    r3 = validateRange(fontSize, 10, 24, "Font size")
    if !r1.ok || !r2.ok || !r3.ok {
        print("Validation error:", r1.message, r2.message, r3.message)
    }
    return form
}
```

## 5. Command Palette with Fuzzy Search

Use `PaletteItem`, `fuzzyScore`, and `uiCommandPalette` to offer keyboard-driven command search. Items are scored and filtered automatically as the query changes.

```up
import PaletteItem, uiCommandPalette, fuzzyScore from upkit.widgets.widgets

func buildPalette(query: str) -> UiNode {
    items = [
        PaletteItem("split-h", "Split Pane Horizontally", "Mod+D", "ri-layout-column-line", "Workspace"),
        PaletteItem("split-v", "Split Pane Vertically", "Mod+Shift+D", "ri-layout-row-line", "Workspace"),
        PaletteItem("theme-toggle", "Toggle Light and Dark Theme", "Mod+Shift+T", "ri-contrast-2-line", "Appearance")
    ]
    print("Match score for 'spt':", fuzzyScore("spt", "Split Pane Horizontally"))
    return uiCommandPalette("cmdPalette", true, query, items, "palette:exec")
}
```

To style these widgets with built-in palettes and render inline images, audio, or video previews, continue to the [Theming and Media Guide](./theming_and_media.md).
