# Pathogen

![The Pathogen plugin window](assets/screenshot.png)

A virtual analog synth inspired by late-90s German VA flagships (not an emulation),
with one C++ core shared by:

- **Ableton Move** — a [Schwung](https://github.com/charlesvestal/schwung) sound generator module (`move/`)
- **AU / VST3 / Standalone** — a JUCE plugin (`plugin/`)

## Layout

```
core/      platform-independent engine: no allocation, locks or I/O after prepare()
  include/pathogen/Params.h   the parameter table: single source of truth for both targets
move/      Schwung plugin API v2 adapter, module.json, help.json
plugin/    JUCE wrapper (parameters generated from Params.h) and its web-view editor
  ui/      the user interface (HTML/CSS/JS), shared by the plugin and the Move's browser editor
tools/     pathogen-bench (CPU benchmark + demo WAV), move-harness (host simulator), engine-tests,
           ui-data + gen_ui_spec.py (generate the UI's parameter data)
scripts/   aarch64 cross build (Docker/Podman), install + benchmark on the Move, gen-ui-data.sh
```

## Engine

Per voice: 2 oscillators with a continuous shape morph (sine → triangle → saw → pulse,
polyBLEP/BLAMP band-limited) or, per oscillator, one of 32 spectral waves morphing into saw and
pulse (generated additive mip-mapped tables, `core/src/Spectral.cpp`), PWM, osc 2 detune / semitone / FM from osc 1 / band-limited
hard sync, sub oscillator (square/triangle), noise and saturation.

Two filters: filter 1 is a TPT state-variable filter (LP24 / LP12 / BP / HP); filter 2 is a 12 dB SVF
(LP / HP / BP / notch) whose cutoff follows filter 1 plus an offset. Routing: off, serial,
parallel or split (osc 1 → filter 1, osc 2 → filter 2), with a balance control.

Modulation: filter and amp ADSR, LFO 1 (fixed routes to pitch, cutoff, PW) and LFO 2, both with
5 shapes and free, key or beat sync (beat: locked to the host transport, all voices in phase, one
cycle per division from 8 bars to 1/32), and a 3-slot mod matrix (LFO 1/2, envelopes, velocity, key, mod
wheel, aftertouch, per-note random → 15 destinations).

Voices: poly / mono / legato with glide, unison up to 4 voices per note with detune and stereo
spread, and a tempo-synced arpeggiator (up, down, up-down, random, as played; 1–4 octaves,
swing, gate, hold). While the host transport runs (Move's sequencer, or the DAW playing), arp
steps sit on the beat grid; when it stops, the arp free-runs at the tempo. The Move runs 12
voices, the plugin 16.

Effects: stereo chorus and a tempo-synced ping-pong delay with a darkening, saturating feedback path.

Fun controls:
- **Infect** blends the sound toward a *strain*: any factory preset, or a sound of your own that you
  captured (Strain Source: Captured). At 0 you are back to your own sound, because the saved values
  never change, only what is played. **Capture** makes the current sound the strain; it stays when
  you load another preset, so you can capture one sound, load another and morph between them. In
  the plugin, the strain menu also takes any of your presets. The captured strain is saved with the
  sound.
- **Mutate** randomizes the patch by *Mutation Depth*, leaving volume, voice mode, arp and effects alone
  and keeping the result audible. On the Move it is a Schwung trigger; in the plugin, the "Mutate!" button.

Envelopes, LFOs, the matrix, pitch and filter coefficients run at control rate (every 16 samples)
with linear interpolation in between. On the Move (Cortex-A72) a voice costs about 19 µs per
128-sample block with both filters, all matrix slots and both effects in use.

## User interface

One web UI (`plugin/ui/`, "Specimen Sheet" design) serves both targets:

- **Plugin:** shown in a JUCE `WebBrowserComponent`; the files are compiled into the plugin.
  The window resizes from 1000 to 2400 px wide. It includes a live output scope and voice count.
- **Move:** installed as `web_ui.html` + `ui/`, it appears in Schwung's Remote UI
  (`http://move.local:7700/remote-ui`) as a scrolling editor for the slot Pathogen is loaded in.
  The Move's own screen uses the knob pages defined in `move/pathogen_move.cpp`.

Open `plugin/ui/index.html` in a browser to work on the UI without a host (it uses a mock).
`plugin/ui/parameters.json` is generated: run `scripts/gen-ui-data.sh` after changing
parameters, options or presets. To check the UI inside the plugin, run the standalone app with
`PATHOGEN_UI_SELFTEST=1`; it exercises the bridge and logs the results to the terminal.

## Presets

### Factory presets

56 presets live in `core/src/Presets.cpp`, each listing only the parameters that differ from
the defaults: basses, keys, plucks, leads, pads, drums (play them on any key; pitch follows it)
and effects. New presets go at the end of the list, as Infect Strain stores a preset's position. On the Move they appear in the Schwung preset browser on the main page; in a DAW
they are the plugin's programs. `pathogen-bench --presets tour.wav` plays every preset and prints
its level, which is handy for keeping volumes balanced.

### Your own presets

- **Plugin:** the preset menu has Save, Save as, Delete and Show folder. Presets are files in
  `~/Library/Audio/Presets/Dino Paskvan/Pathogen` (macOS) or `Documents\Pathogen\Presets`
  (Windows), one `.json` file per sound.
- **Move:** Schwung saves your sounds on the **My Presets** page after the last knob page.
- **Moving sounds between them:** both use the same file format, Schwung's
  (`{"name", "module": "pathogen", "version": 1, "state": {...}}`). To take a plugin preset to
  the Move, upload its file to `/data/UserData/schwung/presets/pathogen/` with Schwung Manager's
  file page; it then shows up under My Presets. To bring a Move preset to the plugin, download it
  from that folder and drop it into the plugin's preset folder.

## Build

```sh
# Desktop (fetches JUCE 9.0.7 on first configure)
cmake -S . -B build/plugin -G Ninja && cmake --build build/plugin
#   -> build/plugin/plugin/Pathogen_artefacts/Release/{AU,VST3,Standalone}

# Core tools only (fast)
cmake -S . -B build/native -G Ninja -DPATHOGEN_BUILD_PLUGIN=OFF && cmake --build build/native
./build/native/pathogen-bench                      # CPU benchmark
./build/native/pathogen-bench --wav demo.wav       # render a demo
./build/native/pathogen-bench --fun fun.wav        # Infect sweep + a chain of mutations
./build/native/move-harness build/native/move-native/dsp.so   # test the Move module API
./build/native/engine-tests        # unison, arp (incl. transport sync), routing, presets, fuzz
./scripts/gen-ui-data.sh           # regenerate plugin/ui/parameters.json

# Move (aarch64, via Docker or Podman)
./scripts/build-move.sh            # -> dist/pathogen/, dist/pathogen-module.tar.gz
./scripts/install-move.sh          # MOVE_HOST=... to override move.local
./scripts/bench-move.sh            # run the benchmark on the device

# macOS installer from a plugin build (unsigned unless MAC_SIGN=1)
./scripts/package-mac.sh build/plugin/plugin/Pathogen_artefacts/Release
```

Windows builds need the `Microsoft.Web.WebView2` NuGet package (for the plugin's web UI); point
`-DJUCE_WEBVIEW2_PACKAGE_LOCATION=` at the folder holding it, as the CI does.

## Manual

The owner's manual lives in `manual/` (HTML and CSS). `scripts/build-manual.sh` prints it to
`dist/Pathogen-<version>-Manual.pdf` with headless Chrome; `--capture` first retakes its pictures
of the UI. Update it when controls or presets change: its parameter reference and Move page table
come from `plugin/ui/parameters.js`, the rest is written by hand.

## Install

Installers for macOS (AU, VST3, Standalone; signed and notarized) and Windows (VST3,
Standalone) are on the [releases page](https://github.com/dpskvn/pathogen/releases). On the Move,
install Pathogen with Schwung Manager, or download `pathogen-module.tar.gz` from a release and use
**Install Custom Module**. Needs Schwung 0.11.5 or later.

## Releases and CI

Every push is built and tested on Linux, macOS and Windows. `scripts/release.sh X.Y.Z` bumps
`VERSION` (the single version source), tags and pushes; the tag's build signs and notarizes the
macOS installer and publishes the release. Details in [CLAUDE.md](CLAUDE.md).

## License

- **MIT** ([LICENSE](LICENSE)): the synth core (`core/`), the Move module (`move/`), the web UI
  (`plugin/ui/`, also shipped in the Move module), tools and scripts.
- **AGPL-3.0-only** ([plugin/LICENSE](plugin/LICENSE)): the AU/VST3/Standalone plugin wrapper
  (`plugin/` except `plugin/ui/`), because it links JUCE, used here under its AGPLv3 option.
  Plugin binaries built from this repo are therefore AGPLv3 as a whole.
- Fonts in `plugin/ui/fonts/` are under the SIL Open Font License (the `OFL-*.txt` files).
- `move/schwung_api.h` re-declares the plugin ABI of
  [Schwung](https://github.com/charlesvestal/schwung) (MIT, © Charles Vestal).

Each source file carries an `SPDX-License-Identifier` line.
