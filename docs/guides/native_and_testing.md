# Native Host and Testing Guide

This guide shows how to build the `upkit` native C bridge, spawn interactive OS pseudo-terminals, evaluate JavaScript plugins in-process, and test your UI headlessly in CI with zero memory leaks.

## 1. Building Native Artifacts and Single-Binary Executables

`native/upkit_native.c` compiles with [`zig cc`](https://ziglang.org/) and zero external GUI or JavaScript headers across Linux, macOS, and Windows.

For release distribution, link your `.up` application and `upkit`'s native layer into one standalone executable with zero external shared libraries:

```bash
./scripts/build_single.sh examples/notes_app.up dist/notes-app -O3
```

For fast `up run` iteration during development, build the shared native library once:

```bash
# Build the shared library for your current OS
./native/build_native.sh

# Package distributable binaries and libraries into dist/
./scripts/build_dist.sh
```

At runtime, `NativeHost` first resolves statically linked symbols inside the current executable (`self` mode from `build_single.sh`), and otherwise falls back to searching your executable directory, `UPKIT_NATIVE_LIB`, `UPKIT_NATIVE_DIR`, `native/`, and `~/.local/lib/upkit` for `libupkit_native.so` (Linux), `libupkit_native.dylib` (macOS), or `upkit_native.dll` (Windows).

## 2. Spawning Interactive PTY Sessions

`NativeHost` wraps POSIX `forkpty` on Linux and macOS and Win32 `CreatePseudoConsole` (ConPTY) on Windows behind one consistent API.

```up
import time
import NativeHost from upkit.platform.native_host

func runShellCommand() {
    host = NativeHost("native")
    if !host.loaded {
        print("Native library not found")
        return
    }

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

## 3. Running JavaScript Plugins with FastJsRuntime

`FastJsRuntime` executes JavaScript inside your process using JavaScriptCore FTL JIT when available, and falls back transparently to a V8 worker otherwise. Thrown JavaScript exceptions are returned in `JsEvalResult.error` so plugin bugs do not crash the host application.

```up
import FastJsRuntime from upkit.platform.native_host

func evaluatePluginScript() {
    js = FastJsRuntime("native")
    print("Active JS engine:", js.engineName)

    okRes = js.eval("JSON.stringify({ sum: [1, 2, 3, 4].reduce((a, b) => a + b, 0) })")
    if okRes.ok {
        print("Result:", okRes.output, "elapsedUs:", okRes.elapsedUs)
    }

    errRes = js.eval("throw new Error('invalid plugin payload')")
    if !errRes.ok {
        print("Caught plugin error safely:", errRes.error)
    }

    js.shutdown()
}
```

## 4. Headless E2E Testing and Zero-Leak Verification

`HeadlessDriver` lets you test full user flows without opening a native window. You can mount trees, inspect diff patch counts, trigger clicks and text inputs, verify keyboard shortcuts, query nodes by ARIA role, render Light and Dark HTML, and run static design compliance checks.

```up
import HeadlessDriver from upkit.platform.headless
import uiColumn, uiHeading, uiButton, uiTextInput from upkit.widgets.widgets

test "toolbar interaction and design compliance" {
    drv = HeadlessDriver("linux")
    drv.shortcuts.register("Mod+K", "palette:open", "Command Palette", "global")

    root = uiColumn("root", 8)
    root.addChild(uiHeading("h1", 1, "Dashboard"))
    root.addChild(uiTextInput("search", "", "Filter items", "search:change"))
    root.addChild(uiButton("apply", "Apply", "primary", "filter:apply"))

    drv.mount(root)
    assertEq(drv.input("search", "upkit"), "search:change")
    assertEq(drv.click("apply"), "filter:apply")
    assertEq(drv.pressKey("root", "k", true, false, false, false, "global"), "palette:open")
    assertEq(len(drv.queryByRole("button")), 1)
    assertEq(len(drv.auditDesignCompliance()), 0)
}
```

Run the full test suite and static linter at any time:

```bash
up test --coverage tests/
up lint src/ tests/ examples/
```

Every `test` block in [`up test`](https://github.com/KennethanCeyer/up) checks that `memLive() == 0` on exit, confirming that widget trees, PTY sessions, and embedded JavaScript contexts release cleanly. For complete symbol signatures across all modules, see the [API Reference](../REFERENCE.md).
