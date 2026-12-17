# Pathogen

A virtual analog synth inspired by the Access Virus A: evocative of it, never an emulation (the
Schwung catalog already has a real Virus emulator, Osirus, so Pathogen must stay distinct). It
should be fun to play. One C++17 core feeds two targets:

- **Ableton Move**: a [Schwung](https://github.com/charlesvestal/schwung) sound generator module
  (`move/`). The Move's CPU is a Cortex-A72 with little headroom, so **efficiency comes first**:
  every change to the per-sample path needs a benchmark (`pathogen-bench`, `scripts/bench-move.sh`).
- **Desktop**: a JUCE 9 AU / VST3 / Standalone plugin (`plugin/`) for macOS and Windows.

README.md describes the engine, UI and presets for users; this file is how to work on it.

## Layout

```
core/       engine. Real-time contract: after prepare(), no allocation, locks, logging or I/O.
  include/pathogen/Params.h   X-macro parameter table: the single source of truth for every target
  src/Presets.cpp             factory presets (only values that differ from the defaults)
move/       pathogen_move.cpp (Schwung plugin API v2, knob pages), schwung_api.h, module.json, help.json
plugin/     PluginProcessor/PluginEditor (JUCE; AGPLv3) and ui/ (web UI shared with the Move; MIT)
tools/      engine_tests, move_harness (Schwung host simulator), bench, ui_data + gen_ui_spec.py
manual/     the owner's manual (HTML + CSS, printed to PDF by scripts/build-manual.sh; MIT)
scripts/    build-move.sh, install-move.sh, bench-move.sh, gen-ui-data.sh, package-mac.sh,
            installer-windows.iss, check-version.sh, release.sh
VERSION     the version, and the only place it is written by hand
```

`docs/` is the user's untracked scratch folder (the UI design brief): never commit it.

## Build and test

```sh
cmake -S . -B build/native -DPATHOGEN_BUILD_PLUGIN=OFF && cmake --build build/native
./build/native/engine-tests
./build/native/move-harness build/native/move-native/dsp.so build/harness-out
node tools/schwung_checks.mjs <schwung checkout> build/harness-out   # Schwung's help + knob-page checks
./scripts/gen-ui-data.sh        # after changing parameters, options or presets; commit the result

cmake -S . -B build/plugin && cmake --build build/plugin --target Pathogen_AU Pathogen_VST3 Pathogen_Standalone
auval -v aumu Ptgn Dpsk         # after copying the .component to ~/Library/Audio/Plug-Ins/Components
PATHOGEN_UI_SELFTEST=1 build/plugin/plugin/Pathogen_artefacts/Release/Standalone/Pathogen.app/Contents/MacOS/Pathogen

./scripts/build-manual.sh       # dist/Pathogen-<version>-Manual.pdf (Chrome); --capture retakes the UI pictures
./scripts/build-move.sh         # aarch64 cross build in Docker/Podman (this Mac has podman) -> dist/
./scripts/install-move.sh       # needs the Move on the network (move.local); ask the user to power it on
```

The aarch64 test binaries in `build/move/` can run in the arm64 podman VM without the device:
`podman run --rm --arch arm64 -v "$PWD:/build" -w /build public.ecr.aws/docker/library/debian:bookworm ./build/move/move-harness dist/pathogen/dsp.so`.
That is also how to run the realtime tripwire locally: it only works on Linux (see below).
`plugin/ui/index.html` opens in a browser with a mock bridge, for UI work without a host.

## Rules that are easy to break

- **Parameters**: patches, plugin state and Move sets store values by key, so never rename or
  remove a key (a new parameter can go anywhere in the table). Choice values are stored as option
  indices: add new options at the end of an option list, never in between. After any change run
  `scripts/gen-ui-data.sh`; CI fails if `plugin/ui/parameters.*` is stale.
- **Patch format** (`core/src/Patch.cpp`): the Move's state, Schwung's My Presets files and the
  plugin's user preset files (`plugin/UserPresets.cpp`) all carry the same flat patch object. The
  captured strain is `"strain":1` plus one `"s.<key>"` per parameter; never change that prefix. A
  patch without a strain must leave the current strain and Strain Source alone (engine, Move and
  plugin all follow this, and so does a factory preset load).
- **Move knob pages** (`move/pathogen_move.cpp`): `move-harness` fails on duplicate keys, two knobs
  with the same label on one page, or knobs missing from chain_params. Short labels must be
  distinct within a page.
- **Realtime**: Schwung runs `render_block`, `on_midi` and every live `set_param`/`get_param` on
  the audio callback (only `create_instance`/`destroy_instance` and the state-restoring
  `set_param` run on a loader thread). No allocation, file I/O, logging (`host->log`, `fprintf`),
  locks or threads there; `get_param` is called on every screen repaint. `move-harness` enforces
  this on Linux with `tools/rt_tripwire.h`, which intercepts those calls (the harness is linked
  with `-rdynamic`) while it drives every parameter, preset, Mutate and the transport. On macOS
  it prints "skipped".
- **Help text** (`move/help.json`): top-level `children`, lines at most 128 px wide in Schwung's
  font (about 20 characters), ASCII only. `tools/schwung_checks.mjs` measures it with Schwung's
  own test.
- **Schwung ABI**: `move/schwung_api.h` must match Schwung's `src/host/plugin_api_v1.h` exactly.
  Using a newer host field (such as `get_beat_position`, Schwung 0.11.5) means raising
  `min_host_version` in `move/module.json` and in the catalog entry.
- **Portability**: core and tools also build with MSVC on Windows; standard C++ only (no POSIX
  headers such as `strings.h`).
- **Licences**: core, move, tools, scripts and `plugin/ui/` are MIT; the JUCE wrapper
  (`plugin/*.cpp|h`) is AGPL-3.0-only. Every new source file starts with an
  `SPDX-License-Identifier` line.

## Working conventions

- Commit only when asked. Commits and tags are signed through 1Password (SSH signing); the user
  approves each prompt. Never disable signing.
- End commit messages with the attribution lines the session provides.

## CI

`.github/workflows/build.yml` runs on every push to `main` and every pull request:

| Job | Runs |
|---|---|
| Core and Move module tests (Linux) | version check, engine tests, move-harness with the realtime tripwire, Schwung's help and knob-page checks (pinned Schwung commit in the workflow), UI data up to date |
| Move module | `scripts/build-move.sh`, then the aarch64 tests (incl. tripwire) on an arm64 runner |
| macOS | universal AU/VST3/Standalone, engine tests, auval, pluginval, installer (`scripts/package-mac.sh`) |
| Windows | x64 VST3/Standalone with WebView2 (NuGet), engine tests, pluginval, Inno Setup installer |

Each run keeps the installers and the Move module as downloadable artifacts (unsigned except on
releases).

## Releasing

```sh
scripts/release.sh 0.7.0
```

On a clean `main` this pulls, writes the version into `VERSION` and `move/module.json`, commits
"Release v0.7.0", creates a signed tag and pushes both. The tag's build then:

1. signs the macOS bundles (Developer ID, hardened runtime), notarizes and staples them, builds the
   `.pkg` (choices: AU, VST3, app), signs, notarizes and staples it;
2. publishes the GitHub release with `Pathogen-X.Y.Z-macOS.pkg`, `Pathogen-X.Y.Z-Windows-Setup.exe`
   and `pathogen-module.tar.gz`;
3. writes `release.json` on `main` through the GitHub API. Schwung Manager reads it to offer Move
   updates, so pull before the next commit.

If a tag build fails: fix it, delete the tag (`git tag -d vX.Y.Z && git push origin :vX.Y.Z`) and
run the script again with the same version.

Repository secrets used by the macOS release build (a tag build fails without them, so nothing is
ever published unsigned):

| Secret | Contents |
|---|---|
| `MACOS_CERTIFICATES_P12` | base64 of a .p12 with the Developer ID Application and Developer ID Installer identities |
| `MACOS_CERTIFICATES_PASSWORD` | the .p12 password |
| `NOTARY_API_KEY` | base64 of the App Store Connect API key (`AuthKey_*.p8`, Developer role) |
| `NOTARY_API_KEY_ID`, `NOTARY_API_ISSUER_ID` | that key's ID and the issuer ID |

The Windows installer is not code-signed yet (SmartScreen warns on install).

### Schwung module catalog

To list Pathogen in Schwung Manager, open a pull request on charlesvestal/schwung adding this to
`module-catalog.json` (after a release, once `release.json` exists on `main`):

```json
{
  "id": "pathogen",
  "name": "Pathogen",
  "description": "Virtual analog synth: morphing oscillators, sync, FM, dual filters, unison, mod matrix, arp, effects, mutation",
  "author": "dpskvn",
  "component_type": "sound_generator",
  "github_repo": "dpskvn/pathogen",
  "default_branch": "main",
  "asset_name": "pathogen-module.tar.gz",
  "min_host_version": "0.11.5"
}
```
