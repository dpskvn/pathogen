#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Runs the static benchmark binary on the Move. Override the host with MOVE_HOST=...
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
HOST="${MOVE_HOST:-move.local}"
scp "$ROOT/build/move/pathogen-bench" "ableton@$HOST:/tmp/pathogen-bench"
ssh "ableton@$HOST" 'grep -m1 -E "model name|CPU part" /proc/cpuinfo; for v in 8 16; do echo "--- $v voices"; /tmp/pathogen-bench --voices $v; done; rm -f /tmp/pathogen-bench'
