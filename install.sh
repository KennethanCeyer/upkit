#!/bin/sh
# upkit is 100% pure up using native @c.extern / @c.struct / @c.callback bindings (no separate C library required).
set -eu
printf 'ok   upkit uses pure-up native C interop; no separate shared library build is required.\n'
printf '     Add it to your project with: up pkg add github.com/KennethanCeyer/upkit\n'
