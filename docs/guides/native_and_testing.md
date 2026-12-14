# Native Host, Single-Binary Builds, and Testing Guide

This guide explains how to package an `upkit` desktop app into a single native executable, how to test UI interactions automatically in CI without opening a window, and how to use the optional pseudo-terminal (PTY) and embedded JavaScript modules when your app needs them.

## 1. Packaging a Single Native Binary

During everyday development, `up run` loads the shared native runtime (`libupkit_native.so` on Linux, `libupkit_native.dylib` on macOS, or `upkit_native.dll` on Windows) so rebuilds stay fast.

When you are ready to ship your application, run `scripts/build_single.sh`. It emits LLVM IR via `up emit-llvm` and links `native/upkit_native.c` directly into one standalone executable with no external `.so` file required:

```bash
# Compile examples/notes_app.up into one standalone binary (~414 KB on Linux)
./scripts/build_single.sh examples/notes_app.up dist/notes-app -O3

# Run it from anywhere without libupkit_native.so beside it
./dist/notes-app
```

Expected build output:

```text
built single-binary executable -> dist/notes-app
```

If you prefer keeping the shared library separate during development, build it once with:

```bash
./native/build_native.sh
```

At startup, `NativeHost` first checks whether native symbols are already linked into the running executable (`self` mode). Otherwise, it searches your executable directory, `UPKIT_NATIVE_LIB`, `UPKIT_NATIVE_DIR`, `native/`, and `~/.local/lib/upkit`.

## 2. Automated Headless E2E Testing (No Display Server Needed)

Opening GUI windows in CI pipelines is slow and fragile. `HeadlessDriver` lets you mount your real widget tree in memory, simulate button clicks, text input, clipboard pastes, and keyboard shortcuts (`Mod+K` automatically normalizes to `Cmd+K` on macOS and `Ctrl+K` on Windows/Linux), check ARIA accessibility roles, and audit CSS compliance — all in a few milliseconds.

```up
import HeadlessDriver from upkit.platform.headless
import uiColumn, uiHeading, uiButton, uiTextInput from upkit.widgets.widgets

test "toolbar interaction and design compliance" {
    # Create a headless test driver simulating Linux keyboard shortcuts
    drv = HeadlessDriver("linux")
    drv.shortcuts.register("Mod+K", "palette:open", "Quick Actions", "global")

    root = uiColumn("root", 8)
    root.addChild(uiHeading("h1", 1, "Dashboard"))
    root.addChild(uiTextInput("search", "", "Filter items", "search:change"))
    root.addChild(uiButton("apply", "Apply", "primary", "filter:apply"))

    # Mount initial UI tree (returns patch count; 0 on first mount)
    assertEq(drv.mount(root), 0)

    # Simulate typing, clicking, and pressing Ctrl+K
    assertEq(drv.input("search", "notes"), "search:change")
    assertEq(drv.click("apply"), "filter:apply")
    assertEq(drv.pressKey("root", "k", true, false, false, false, "global"), "palette:open")

    # Query accessibility roles and verify zero drop shadows or emojis
    assertEq(len(drv.queryByRole("button")), 1)
    assertEq(len(drv.auditDesignCompliance()), 0)
}
```

Run the repository test suite and static linter:

```bash
up test --no-cache tests/
up lint src/ tests/ examples/
```

Expected output (every `test` block in [`up test`](https://github.com/KennethanCeyer/up) verifies `memLive() == 0` on exit, confirming zero memory leaks):

```text
PASS  ui node tree, queries, JSON, and structural diffing (0ms, tests/core_test.up)
PASS  reactive StateStore batching, subscriptions, snapshots, and HistoryStack (1ms, tests/core_test.up)
PASS  flexbox, grid, recursive split-view, hit-testing, and virtual window layout (0ms, tests/core_test.up)
PASS  shortcuts, router, focus manager, i18n, and animation curves (0ms, tests/core_test.up)
PASS  platform OS, config dir, MIME detection, and clipboard media payloads (6ms, tests/platform_native_test.up)
PASS  native FFI host: real POSIX PTY spawn, interactive I/O, resize, and clean exit (157ms, tests/platform_native_test.up)
PASS  native fastest JS runtime (JavaScriptCore FTL JIT) eval, JSON, and error isolation (56ms, tests/platform_native_test.up)
PASS  headless E2E driver, HTML/CSS rendering, media lightbox, and design compliance (2ms, tests/platform_native_test.up)
PASS  native window icon, system tray lifecycle, and desktop workspace queue (231ms, tests/platform_native_test.up)
PASS  theme registry, JSON import, and design-style static compliance audit (1ms, tests/widgets_theme_test.up)
PASS  declarative widgets, form validation, fuzzy palette, media, and Canvas2D (0ms, tests/widgets_theme_test.up)

up test: 11 passed, 0 failed
up lint: 18 file(s) checked, 0 issues
```

## 3. Optional Module: Interactive OS Shells (PTY)

If you are building an IDE, task runner, or developer tool that runs interactive command-line programs inside a pane, `NativeHost` provides a cross-platform pseudo-terminal (POSIX `forkpty` on Linux/macOS, Win32 `CreatePseudoConsole` on Windows). Standard desktop apps that do not need shell sessions can ignore these methods completely.

```up
import time
import NativeHost from upkit.platform.native_host

func runInteractiveShell() {
    host = NativeHost("native")
    sid = host.ptySpawn("/bin/sh", "/tmp")
    host.ptyResize(sid, 120, 40)
    host.ptyWrite(sid, "uname -s\nexit 0\n")

    output = StrBuf()
    for step in range(30) {
        chunk = host.ptyRead(sid)
        if len(chunk) > 0 { output.append(chunk) }
        if !host.ptyIsAlive(sid) { break }
        time.sleepMs(15)
    }

    print("Exit code:", host.ptyExitCode(sid))
    print(output.str())
    host.ptyClose(sid)
}
```

Expected output on Linux:

```text
Exit code: 0
Linux
```

## 4. Optional Module: Embedded JavaScript Plugins (`FastJsRuntime`)

If your desktop app supports user-written JavaScript plugins or formula evaluation, `FastJsRuntime` executes scripts in-process via JavaScriptCore FTL JIT (with automatic V8 fallback). Thrown JavaScript errors are captured inside `JsEvalResult.error` so a broken plugin never crashes your host window.

```up
import FastJsRuntime from upkit.platform.native_host

func runPluginScript() {
    js = FastJsRuntime("native")
    print("JS engine:", js.engineName)

    okRes = js.eval("JSON.stringify({ total: [10, 20, 30].reduce((a, b) => a + b, 0) })")
    if okRes.ok {
        print("Result:", okRes.output, "in", okRes.elapsedUs, "us")
    }

    errRes = js.eval("throw new Error('bad plugin input')")
    if !errRes.ok {
        print("Caught safely:", errRes.error)
    }

    js.shutdown()
}
```

Expected output:

```text
JS engine: JavaScriptCore-FTL
Result: {"total":60} in 42 us
Caught safely: {"__error":"Error: bad plugin input"}
```

For the complete list of exported classes, enums, and function signatures across every module, see the [API Reference](../REFERENCE.md).
