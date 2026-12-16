#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Copies the built module to the Move. Override the host with MOVE_HOST=...
# Files are uploaded under a temporary name and renamed into place, so a
# dsp.so that Schwung currently has loaded is never overwritten in place.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
HOST="${MOVE_HOST:-move.local}"
DEST=/data/UserData/schwung/modules/sound_generators/pathogen

[ -f "$ROOT/dist/pathogen/dsp.so" ] || { echo "run scripts/build-move.sh first" >&2; exit 1; }
echo "=== Installing to ableton@$HOST:$DEST ==="
ssh "ableton@$HOST" "mkdir -p $DEST/.incoming"
scp -q -r "$ROOT"/dist/pathogen/* "ableton@$HOST:$DEST/.incoming/"
# Folders (ui/) are replaced whole; mv would otherwise nest the new one inside the old.
ssh "ableton@$HOST" "cd $DEST && for f in .incoming/*; do n=\$(basename \"\$f\"); [ -d \"\$f\" ] && rm -rf \"./\$n\"; mv -f \"\$f\" ./; done && rmdir .incoming && chmod -R a+rw $DEST && ls -l $DEST"
echo "Installed. Rescan modules (or restart Schwung) to load the new version."
