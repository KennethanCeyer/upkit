# Build Your First Sample App

This tutorial walks through building a flat Light and Dark task workspace in [`up`](https://github.com/KennethanCeyer/up) using `upkit`. The complete runnable source lives in [examples/task_app.up](../../examples/task_app.up).

<p align="center">
  <img src="../assets/sample_app_dark.png#gh-dark-mode-only" width="820" alt="upkit sample task app in dark mode" />
  <img src="../assets/sample_app_light.png#gh-light-mode-only" width="820" alt="upkit sample task app in light mode" />
</p>

## Prerequisites

Make sure [`up`](https://github.com/KennethanCeyer/up), [Zig](https://github.com/ziglang/zig), and `git` are installed, then install the `upkit` native bridge once:

```bash
curl -fsSL https://raw.githubusercontent.com/KennethanCeyer/upkit/main/install.sh | sh
```

## Step 1: Set Up Your Project

Create a project directory beside `upkit` and declare `upkit` as a dependency in `upkg.toml`:

```toml
[package]
name = "my-tasks"
version = "0.1.0"

[dependencies]
upkit = "../upkit"
```

With the manifest in place, you can import `upkit` widgets, state, and drivers from any `.up` file.

## Step 2: Compose the Screen

Every screen in `upkit` is a tree of `UiNode` widgets. Start with a `buildScreen` function that combines a top tab bar (`uiTabBar`) and a horizontal split view (`uiSplitView`) containing a task list on the left and a detail panel on the right.

```up
import UiNode from upkit.core.node
import StateStore from upkit.core.reactive
import TabSpec, uiColumn, uiRow, uiHeading, uiText, uiButton, uiTextInput, uiToggle, uiTabBar, uiSplitView from upkit.widgets.widgets

func buildScreen(store: StateStore, darkMode: bool) -> UiNode {
    tabs = [
        TabSpec("tasks", "Tasks", "ri-checkbox-multiple-line", false),
        TabSpec("done", "Done", "ri-archive-line", false)
    ]

    left = uiColumn("leftPane", 12)
    left.addChild(uiHeading("title", 2, "My Tasks"))
    left.addChild(
        uiRow("inputRow", 8)
            .addChild(uiTextInput("taskInput", store.get("draft", ""), "Add a new task...", "task:draft"))
            .addChild(uiButton("addBtn", "Add", "primary", "task:add"))
    )

    right = uiColumn("rightPane", 12)
    right.addChild(uiHeading("detailTitle", 3, "Verify Light and Dark theme tokens"))
    right.addChild(uiText("detailDesc", "Audit contrast and spacing across themes.", "secondary"))
    right.addChild(uiToggle("darkToggle", "Use Dark Theme (mono-dark)", darkMode, "theme:toggle"))
    right.addChild(uiButton("completeBtn", "Mark Complete", "primary", "task:complete"))

    root = uiColumn("appRoot", 0)
    root.addChild(uiTabBar("topTabs", tabs, store.get("tab", "tasks"), "tab:select", "tab:close"))
    root.addChild(uiSplitView("split", "horizontal", 0.54, left, right))
    return root
}
```

Every icon name starting with `ri-` maps to [Remix Icons](https://github.com/Remix-Design/RemixIcon), and invalid icon names fall back safely instead of breaking the layout.

## Step 3: Mount, Switch Themes, and Handle Events

Connect your screen to `StateStore` and `HeadlessDriver` in `main()`. Mounting the tree computes minimal diffs, lets you trigger button clicks and keyboard shortcuts, switches between `mono-dark` and `mono-light`, and checks rendered CSS with `auditDesignCompliance()`.

```up
import HeadlessDriver from upkit.platform.headless

func main() {
    store = StateStore()
    store.set("tab", "tasks")
    store.set("draft", "Write sample app guide")

    drv = HeadlessDriver("linux")
    drv.shortcuts.register("Mod+N", "task:new", "New Task", "global")

    drv.setTheme("mono-dark")
    drv.mount(buildScreen(store, true))
    darkHtml = drv.renderHtml("upkit Tasks")

    clickAct = drv.click("addBtn")
    keyAct = drv.pressKey("appRoot", "n", true, false, false, false, "global")

    drv.setTheme("mono-light")
    drv.mount(buildScreen(store, false))
    lightHtml = drv.renderHtml("upkit Tasks")

    issues = drv.auditDesignCompliance()
    print("dark:", len(darkHtml), "B | light:", len(lightHtml), "B | click:", clickAct, "| key:", keyAct, "| issues:", len(issues))
}
```

## Step 4: Run the Sample App

Run the bundled full version directly from the `upkit` repository:

```bash
up run examples/task_app.up
```

Expected output:

```text
upkit task_app | dark: 12379 B | light: 12360 B | click: task:add | key: task:new | design issues: 0
```

You can also run the media showcase example (`examples/showcase_app.up`) or export the rendered HTML from `task_app.up` to preview it in any browser:

```bash
up build -O2 -o /tmp/task_app examples/task_app.up
/tmp/task_app --dump-html /tmp/task_dark.html /tmp/task_light.html
```

## Next Steps

Once your first sample app is running, explore the topic guides for deeper features:

- [Developer Guide](../GUIDE.md) for reactive batching, undo/redo history, routing, and localization.
- [Layout and Widgets](./layout_and_widgets.md) for Flexbox, grids, recursive split panes, virtual scrolling, and fuzzy command palettes.
- [Theming and Media](./theming_and_media.md) for the 88 built-in palettes, `.colortheme` files, and inline media lightboxes.
- [Native Host and Testing](./native_and_testing.md) for OS pseudo-terminals, embedded JavaScript plugins, and automated E2E tests.
