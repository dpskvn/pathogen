#!/bin/sh
# SPDX-License-Identifier: MIT
# Fails unless VERSION and move/module.json agree, and (if given) the git tag is v<VERSION>.
# Usage: scripts/check-version.sh [tag]
set -e
cd "$(dirname "$0")/.."
V=$(cat VERSION)
echo "$V" | grep -Eq '^[0-9]+\.[0-9]+\.[0-9]+$' || { echo "error: VERSION '$V' is not X.Y.Z" >&2; exit 1; }
grep -q "\"version\": \"$V\"" move/module.json || { echo "error: move/module.json version differs from VERSION ($V)" >&2; exit 1; }
if [ -n "${1:-}" ] && [ "$1" != "v$V" ]; then
    echo "error: tag $1 does not match VERSION ($V)" >&2
    exit 1
fi
echo "version $V ok"
