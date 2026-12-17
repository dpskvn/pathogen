#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Builds the owner's manual, dist/Pathogen-<version>-Manual.pdf, from manual/manual.html with headless Chrome.
#   --capture   first retake the UI pictures in manual/img (after UI changes)
# Needs Node 22+ and Google Chrome (CHROME=<path> to use another Chromium-based browser).
set -euo pipefail
cd "$(dirname "$0")/.."
V="$(cat VERSION)"
if [ "${1:-}" = "--capture" ]; then
    node manual/capture-ui.mjs
fi
mkdir -p dist
node manual/build-pdf.mjs "dist/Pathogen-$V-Manual.pdf" "$V"
