#!/usr/bin/env bash
# Cross-compiles the Move module (and the benchmark) for aarch64 Linux.
# Runs itself inside a Docker/Podman container unless CROSS_PREFIX is set.
#
# Output: dist/pathogen/ and dist/pathogen-module.tar.gz, build/move/pathogen-bench
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(dirname "$SCRIPT_DIR")"
IMAGE="pathogen-move-builder"

if [ -z "${CROSS_PREFIX:-}" ]; then
    ENGINE="$(command -v docker || command -v podman || true)"
    if [ -z "$ENGINE" ]; then
        echo "error: need docker or podman (or set CROSS_PREFIX to a local aarch64 toolchain)" >&2
        exit 1
    fi
    if ! "$ENGINE" image inspect "$IMAGE" >/dev/null 2>&1; then
        echo "=== Building $IMAGE image (first time only) ==="
        "$ENGINE" build -t "$IMAGE" -f "$SCRIPT_DIR/Dockerfile" "$SCRIPT_DIR"
    fi
    exec "$ENGINE" run --rm -v "$ROOT:/build" -w /build "$IMAGE" ./scripts/build-move.sh
fi

cd "$ROOT"
CXX="${CROSS_PREFIX}g++"
OUT=build/move
DIST=dist/pathogen
mkdir -p "$OUT" "$DIST"

CORE_SRC="core/src/Params.cpp core/src/Voice.cpp core/src/Engine.cpp core/src/Patch.cpp core/src/Presets.cpp core/src/Effects.cpp core/src/Mutate.cpp"
# Cortex-A72 tuning (Move's CPU class) but generic ARMv8-A code, so it runs on any aarch64 core.
FLAGS="-std=c++17 -O3 -march=armv8-a -mtune=cortex-a72 -fno-math-errno -ffp-contract=fast \
       -fno-exceptions -fno-rtti -Icore/include -Wall -Wextra"

echo "=== Compiling dsp.so ==="
# -fno-gnu-unique: keeps the module unloadable (Schwung reloads modules on update).
# Static libstdc++/libgcc: no dependency on the C++ runtime installed on the Move.
"$CXX" $FLAGS -shared -fPIC -fvisibility=hidden -fno-gnu-unique \
    move/pathogen_move.cpp $CORE_SRC \
    -static-libstdc++ -static-libgcc -Wl,--exclude-libs,ALL -Wl,--gc-sections -Wl,-z,defs -lm \
    -o "$OUT/dsp.so"
"${CROSS_PREFIX}strip" --strip-unneeded "$OUT/dsp.so"

echo "=== Compiling pathogen-bench (static) ==="
"$CXX" $FLAGS -static tools/bench.cpp $CORE_SRC -o "$OUT/pathogen-bench"
"$CXX" $FLAGS -static tools/engine_tests.cpp $CORE_SRC -o "$OUT/engine-tests"
"$CXX" -std=c++17 -O2 tools/move_harness.cpp -o "$OUT/move-harness" -ldl

echo "=== Checks ==="
file "$OUT/dsp.so"
echo "dynamic deps:"; "${CROSS_PREFIX}readelf" -d "$OUT/dsp.so" | grep NEEDED || true
echo "exports:"; "${CROSS_PREFIX}nm" -D --defined-only "$OUT/dsp.so" | grep -v ' [wW] ' || true
if [ "$("${CROSS_PREFIX}nm" -D --defined-only "$OUT/dsp.so" | grep -v ' [wW] ' | grep -vc move_plugin_init_v2)" != "0" ]; then
    echo "error: dsp.so exports more than move_plugin_init_v2" >&2
    exit 1
fi
if "${CROSS_PREFIX}readelf" -W --dyn-syms "$OUT/dsp.so" | awk '$5=="UNIQUE"' | grep -q .; then
    echo "error: STB_GNU_UNIQUE symbols found (module could never be unloaded)" >&2
    exit 1
fi

echo "=== Packaging ==="
cat move/module.json > "$DIST/module.json"
cat move/help.json > "$DIST/help.json"
cat "$OUT/dsp.so" > "$DIST/dsp.so"
chmod +x "$DIST/dsp.so"
(cd dist && tar -czf pathogen-module.tar.gz pathogen/)
ls -l "$DIST" dist/pathogen-module.tar.gz
echo "=== Done ==="
