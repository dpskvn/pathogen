# Pathogen

A virtual analog synth inspired by late-90s German VA flagships (not an emulation),
with one C++ core shared by:

- **Ableton Move** — a [Schwung](https://github.com/charlesvestal/schwung) sound generator module (`move/`)
- **AU / VST3 / Standalone** — a JUCE plugin (`plugin/`)

## Layout

```
core/      platform-independent engine: no allocation, locks or I/O after prepare()
  include/pathogen/Params.h   the parameter table: single source of truth for both targets
move/      Schwung plugin API v2 adapter, module.json, help.json
plugin/    JUCE wrapper (parameters generated from Params.h)
tools/     pathogen-bench (CPU benchmark + demo WAV), move-harness (host simulator)
scripts/   aarch64 cross build (Docker/Podman), install + benchmark on the Move
```

## Engine (v0.4)

Per voice: 2 oscillators with a continuous shape morph (sine → triangle → saw → pulse,
polyBLEP/BLAMP band-limited), PWM, osc 2 detune / semitone / FM from osc 1 / band-limited
hard sync, sub oscillator (square/triangle), noise and saturation.

Two filters: filter 1 is a TPT state-variable filter (LP24 / LP12 / BP / HP); filter 2 is a 12 dB SVF
(LP / HP / BP / notch) whose cutoff follows filter 1 plus an offset. Routing: off, serial,
parallel or split (osc 1 → filter 1, osc 2 → filter 2), with a balance control.

Modulation: filter and amp ADSR, LFO 1 (fixed routes to pitch, cutoff, PW) and LFO 2, both with
5 shapes and free/key sync, and a 3-slot mod matrix (LFO 1/2, envelopes, velocity, key, mod
wheel, aftertouch, per-note random → 15 destinations).

Voices: poly / mono / legato with glide, unison up to 4 voices per note with detune and stereo
spread, and a tempo-synced arpeggiator (up, down, up-down, random, as played; 1–4 octaves,
swing, gate, hold). The Move runs 12 voices, the plugin 16.

Effects: stereo chorus and a tempo-synced ping-pong delay with a darkening, saturating feedback path.

Fun controls:
- **Infect** blends the sound toward any factory preset (the *strain*); at 0 you are back to your own
  sound, because the saved values never change, only what is played.
- **Mutate** randomizes the patch by *Mutation Depth*, leaving volume, voice mode, arp and effects alone
  and keeping the result audible. On the Move it is a Schwung trigger; in the plugin, the "Mutate!" button.

Envelopes, LFOs, the matrix, pitch and filter coefficients run at control rate (every 16 samples)
with linear interpolation in between. On the Move (Cortex-A72) a voice costs about 19 µs per
128-sample block with both filters, all matrix slots and both effects in use.

## Factory presets

21 presets live in `core/src/Presets.cpp`, each listing only the parameters that differ from
the defaults. On the Move they appear in the Schwung preset browser on the main page; in a DAW
they are the plugin's programs. `pathogen-bench --presets tour.wav` plays every preset and prints
its level, which is handy for keeping volumes balanced.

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
./build/native/engine-tests        # unison, arp, routing, presets, randomized fuzz

# Move (aarch64, via Docker or Podman)
./scripts/build-move.sh            # -> dist/pathogen/, dist/pathogen-module.tar.gz
./scripts/install-move.sh          # MOVE_HOST=... to override move.local
./scripts/bench-move.sh            # run the benchmark on the device
```
