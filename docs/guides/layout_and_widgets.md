# Layout and Widgets Guide

Use `src/core/layout.up` to compute deterministic box coordinates in pure `up`, and combine `src/widgets/widgets.up` builders to assemble accessible screens.

## Flex, Grid, and Recursive Splits

- `layoutComputeFlex(bounds, dir, justify, align, gap, items)` distributes remaining space across `grow > 0` items while respecting `minSize` and `maxSize`.
- `layoutComputeGrid(bounds, cols, rowHeight, colGap, rowGap, ids)` places items across uniform columns.
- `layoutComputeSplit(root, bounds, sashPx)` recursively resolves nested horizontal and vertical `SplitNode` trees and feeds directly into `layoutHitTest(boxes, px, py)`.
- `layoutVirtualWindow(totalItems, itemHeight, viewportHeight, scrollTop, overscan)` bounds rendering cost for large scrollback buffers.

## Forms and Command Palette

Validate fields with `validateRequired`, `validateLength`, and `validateRange`, and wire `uiCommandPalette` with `fuzzyScore` to filter keyboard commands dynamically.
