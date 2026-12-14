# Native Host and Testing Guide

`native/upkit_native.c` compiles cleanly with `zig cc` and zero external GUI or JS headers across Linux, macOS, and Windows.

## Building Native Artifacts and `dist/`

```bash
./native/build_native.sh
./scripts/build_dist.sh
```

`NativeHost` loads `libupkit_native.so` (Linux), `libupkit_native.dylib` (macOS), or `upkit_native.dll` (Windows) through `up`'s `alwaysinline` `dynlib` FFI (~1.96 ns per call).

## Headless E2E Testing and Zero-Leak Verification

```bash
up test --coverage tests/
up lint src/ tests/ examples/
```

Every `test` block in `up test` asserts `memLive() == 0` on exit, ensuring every widget tree, PTY session, and embedded JS context releases cleanly.
