#!/bin/sh
# SPDX-License-Identifier: MIT
# Regenerates plugin/ui/parameters.json and parameters.js from the engine and
# the Move module. Run after changing parameters, options or presets.
set -e
cd "$(dirname "$0")/.."
cmake --build build/native --target pathogen_move_native move-harness ui-data >/dev/null
OUT=build/harness-out
mkdir -p "$OUT"
./build/native/move-harness build/native/move-native/dsp.so "$OUT" >/dev/null
./build/native/ui-data > "$OUT/engine.json"
python3 -I tools/gen_ui_spec.py "$OUT" "$OUT/engine.json" plugin/ui
