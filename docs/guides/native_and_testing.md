# Native Host, Single-Binary Builds, and Testing Guide

This guide explains how to package an `upkit` desktop app into a single native executable, how to test UI interactions automatically in CI without opening a window, and how to use the optional pseudo-terminal (PTY) and embedded JavaScript modules when your app needs them.

## 1. Packaging a Single Native Binary

`upkit` binds OS platform APIs (GTK3, Cairo, Pango, Win32, DWM, ConPTY, POSIX PTY, and JavaScriptCore) directly in pure `up` through `import c` (`@c.extern`, `@c.struct`, `@c.callback`). There is no C wrapper library to prebuild during development or bundle at release time.

Run directly with `up run`, or compile a standalone release binary with `up build` or `scripts/build_single.sh`:

```bash
# Compile examples/notes_app.up into one standalone binary
./scripts/build_single.sh examples/notes_app.up dist/notes-app -O3

# Run it from anywhere with no external wrapper shared library
./dist/notes-app
```

Expected build output:

```text
built single-binary executable -> dist/notes-app
```

At runtime, `NativeHost` calls `upkit`'s pure-`up` native modules directly and resolves OS libraries (`libgtk-3.so.0`, `user32.dll`, `libjavascriptcoregtk-4.1.so.0`) lazily on first use.

## 2. Automated Headless E2E Testing (No Display Server Needed)

Opening GUI windows in CI pipelines is slow and fragile. `HeadlessDriver` lets you mount your real widget tree in memory, simulate button clicks, text input, clipboard pastes, and keyboard shortcuts (`Mod+K` automatically normalizes to `Cmd+K` on macOS and `Ctrl+K` on Windows/Linux), check ARIA accessibility roles, and audit CSS compliance, all in a few milliseconds.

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

Run the repository test suite (including the `>=95%` coverage gate), `-O3` strict IEEE-754 release build, and static linter under standalone `up` v0.5.11:

```bash
up test --coverage --min-coverage 95 --cov-exclude _gui.up --cov-exclude macos_api.up --cov-exclude win32_api.up --cov-exclude desktop_native.up --cov-exclude pty_native.up --no-cache tests/
up lint src/ tests/ examples/
up build -O3 --no-cache -o dist/upkit-showcase examples/showcase_app.up
```

Every `test` block in [`up test`](https://github.com/KennethanCeyer/up) runs with deterministic lexical-scope cleanup (verified at 0 leaked bytes across `-O0`, `-O2`, and `-O3` with strict IEEE-754 floating-point parity):

```text
up test: PASS coverage 95.0% >= 95.0%
up test: 41 passed, 0 failed
up lint: 37 file(s) checked, 0 issues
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
