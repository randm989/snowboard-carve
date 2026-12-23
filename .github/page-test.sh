#!/usr/bin/env bash
# Builds the browser page and walks through its menus and rides, from the repository root.
#   .github/page-test.sh <models.json> [name ...]
# The models are not in this repository. Names pick parts of the walk; see BoardSim/tests/ui_page.mjs.
# Needs Node with Playwright, and Python. What it installs goes in node_modules, which git ignores.
set -euo pipefail
models=$1; shift
[ -d node_modules/three ] && [ -d node_modules/esbuild ] || npm install --silent --no-save --no-package-lock three@0.188.0 esbuild
zig=node_modules/.zig
[ -d "$zig" ] || { python3 -m venv "$zig" && "$zig/bin/pip" install -q ziglang==0.17.1; }
work=$(mktemp -d)
"$zig/bin/python" -m ziglang c++ -target wasm32-wasi -mexec-model=reactor -std=c++17 -O2 -s -fno-exceptions \
	BoardSim/rig/bindings.cpp -o "$work/board.wasm"
node BoardSim/rig/build.mjs "$work/board.wasm" "$models" "$work/page.html"
NODE_PATH=$(npm root -g) node BoardSim/tests/ui_page.mjs "$work/page.html" "$work/pictures" "$@"
