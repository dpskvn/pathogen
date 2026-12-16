#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Cuts a release: bumps the version, commits, tags v<version> (signed) and pushes.
# GitHub Actions then builds, signs and publishes it (see CLAUDE.md, Releasing).
# Usage: scripts/release.sh 0.7.0
set -euo pipefail
cd "$(dirname "$0")/.."
V="${1:-}"
echo "$V" | grep -Eq '^[0-9]+\.[0-9]+\.[0-9]+$' || { echo "usage: $0 X.Y.Z" >&2; exit 1; }
[ "$(git branch --show-current)" = main ] || { echo "error: not on main" >&2; exit 1; }
git diff --quiet && git diff --cached --quiet || { echo "error: uncommitted changes" >&2; exit 1; }
git rev-parse -q --verify "refs/tags/v$V" >/dev/null && { echo "error: tag v$V exists" >&2; exit 1; }
git pull --ff-only # picks up release.json, which the release job updates on main

echo "$V" > VERSION
sed -i.bak -e "s/\"version\": \"[^\"]*\"/\"version\": \"$V\"/" move/module.json && rm move/module.json.bak
./scripts/check-version.sh "v$V"
if ! git diff --quiet; then
    git add VERSION move/module.json
    git commit -m "Release v$V"
fi
git tag -s "v$V" -m "Pathogen $V"
git push origin main "v$V"
echo "Pushed v$V: follow the build at https://github.com/$(gh repo view --json nameWithOwner -q .nameWithOwner)/actions"
