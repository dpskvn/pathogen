# Spectral waves (design sketch)

Status: shipped in 1.0 (engine, Move pages and help, web UI, eight factory presets, README and
manual). From 1.0 on the bank is released: its waves never change, new ones are appended.
Where the implementation departed from the first sketch, this document says what it does, and
"Prototype results" at the end has the measurements.

## Goal

The Virus A's oscillator has a Wave selector: turning Shape left of saw blends toward one of a
bank of single-cycle spectral waves. Pathogen has the same knob idea (`osc*_shape`:
sine → tri → saw → pulse) but no wave bank. This adds one, in Pathogen's own voice:

- our own spectra, generated from formulas in this document, not copied tables;
- grouped in families with Pathogen names, so neighbouring waves are related;
- free when unused: a patch with the default wave sounds and costs exactly what it does today.

## Parameters

Two new Choice parameters (new keys only; nothing renamed or reordered):

| Key | Name | Short | Range | Default |
|---|---|---|---|---|
| `osc1_wave` | Osc 1 Wave | `Spec` | 0..32 | 0 |
| `osc2_wave` | Osc 2 Wave | `Spec` | 0..32 | 0 |

Option 0 is **Classic**: today's behaviour, bit for bit. Options 1..32 are the spectral waves
(`kOptSpecWave`, short labels such as `Vox2`, long names such as `Formant 2`).

With a spectral wave selected the Shape knob means:

| Shape | Classic (wave 0) | Spectral (wave 1..32) |
|---|---|---|
| 0 → 64 | sine → tri → saw | spectral wave → saw |
| 64 → 127 | saw → pulse | saw → pulse (unchanged) |

So 64 (the default) is always a plain saw, and the left half of the knob is where the bank
lives, as on the Virus. `kDstShape1/2` modulation sweeps it unchanged.

Waves are stored as option indices, so the rule for options applies to the bank itself: **a wave's
formula never changes once released**, new waves are appended at the end (range grows).

Switching the wave is immediate (Choice). If the step clicks on held notes, crossfade old → new
table over one control block in the voice; decide after listening.

## The bank (32 waves, 8 families of 4)

Every wave is a sum of harmonics `a_n · (−sin 2πnp)`, the same phase as Pathogen's saw
(`2p − 1 = −(2/π) Σ sin(2πnp)/n`), so the spectral → saw crossfade never cancels the
fundamental. `a_1 > 0` for every wave.

| # | Family | Labels | Spectrum `a_n` |
|---|---|---|---|
| 1–4 | Hollow | `Hol1..4` | odd `n` only, `1/n^q`, q = 1, 1.5, 2, 3 |
| 5–8 | Formant | `Vox1..4` | `(1/n)·(1 + 6·exp(−((n−k)/1.5)²))`, k = 3, 5, 8, 13 |
| 9–12 | Organ | `Org1..4` | drawbar sets on n ∈ {1,2,3,4,6,8,10,12,16}, four registrations |
| 13–16 | Sparse | `Spr1..4` | `n ≡ 1 (mod m)`, `1/n`, m = 3, 4, 5, 7 (glassy, bell-like) |
| 17–20 | Comb | `Cmb1..4` | saw with every k-th harmonic removed, k = 3, 4, 5; plus k = 3 offset by 1 |
| 21–24 | Peak | `Pk1..4` | `1/n` plus a single boosted harmonic (×8) at n = 4, 8, 16, 32 |
| 25–28 | Buzz | `Buz1..4` | `1/n^q`, q = 0.9, 0.8, 0.7, 0.6 (brighter than a saw) |
| 29–32 | Spore | `Spo1..4` | `1/n` envelope × seeded random gains in [0.2, 1.8], fixed seeds 1..4 |

Spore uses an integer hash of (seed, n), so it is deterministic on every platform (no `std::`
distributions, whose output differs between standard libraries).

Every wave is normalized once to the RMS of the saw (1/√3), then its gain is reduced if its
peak would pass 2.0 (the engine's output is tanh-limited), so the Shape morph and wave changes
stay level-matched. Sparse used `1/√n` and Buzz went down to `q = 0` in the first sketch: those
were 10–20 dB quieter than the rest once the peak limit applied, so they were tamed.

## Tables (generated, not shipped)

Built once per process in a static `SpectralBank`, from `Engine::prepare()` behind
`std::call_once` (prepare runs on the loader thread, never the audio callback). Nothing is
generated in the audio path and nothing is allocated after `prepare()`.

Mip levels per wave: level `L` holds harmonics `1..H_L`, `H_L = 512 >> L`, L = 0..9.
Table length `N_L = max(64, 8·H_L)`: 4096, 2048, …, 64, with guard samples (`t[−1]`,
`t[N]`, `t[N+1]`) so 4-point Hermite interpolation never wraps. 8 samples per top harmonic
and Hermite (not 4 and linear, as first sketched) are what the aliasing test asked for: linear
interpolation's images were as loud as the polyBLEP saw's aliasing.

- Memory: ≈ 33 KB per wave, ≈ 1 MB of static storage for the bank, shared by all instances.
  Only two levels of one or two waves are hot per voice.
- Generation: lengths are powers of two and harmonics integers, so
  `sin(2πn·i/N) = sinTab[(n·i·stride) & (N−1)]` from one 4096-point table. 11 ms on an
  Apple-silicon Mac, once per process. No FFT code needed.

### Choosing the level (control rate)

Per voice, in `control()`, from the oscillator's phase increment `inc` (pitch modulation
included, so it works at any sample rate):

```
x = log2(2 · 512 · inc / 1.2)    // level whose top harmonic sits at 0.6 fs
L = clamp(ceil(x), 0, 9)
w = clamp((x − L + 1/3) · 3, 0, 1)  // 0 for most of the octave, 1 at its top
out = (1 − w) · T_L(p) + w · T_{L+1}(p)
```

Both levels keep their top harmonics below 0.6 fs, so anything that folds back lands above
0.4 fs (17.6 kHz at 44.1 kHz), and `w` makes the output continuous across octave boundaries:
at `x → L`, `w → 1` gives `T_{L+1}`, which is what the next octave starts with.
When `w` is within 1/64 of 0 or 1 the voice reads one level only (decided at control rate).
The crossfade covers only the top third of each octave, so two thirds of all pitches read a
single level. Fading over the whole octave (the first sketch) aliased 3.4 dB less on average
(Buzz 4, notes 40–110, below 10 kHz: −67.6 vs −64.2 dB; worst −56.3 vs −54.2, against
−45.2 for the classic saw) but cost 11 µs more per voice on the Move instead of 8.

Per-sample FM (`osc2_fm`) changes `inc` inside the block; the level follows the unmodulated
`inc`, the same compromise the polyBLEP path makes today.

## Hot path changes (`core/src/Voice.cpp`)

`OscShape` gains `seg = 3` (spectral → saw) and a pointer to the voice's current level pair:

`OscShape` carries `ta`, `tb` (null for a single read), their sizes and `w`, set by
`setShape()` in `control()`; `specRead()` is two Hermite reads and a crossfade, and
`oscBl` seg 3 is `wA · specRead(p) + wB · sawBl(p, dt)`.

- Cost in the worst case: 8 loads, two cubic interpolations and a saw per oscillator.
  Classic patches take the existing switch arms and render bit-identically.
- Hard sync: `oscNaive` for seg 3 uses `specRead` of the current levels;
  `naturalWrapStep` is `wB · −2` (the spectral part is periodic, only the saw steps).
- Sub oscillator, noise, filters: untouched.

## Everything else that changes

| Where | Change |
|---|---|
| `Params.h` / `Params.cpp` | two keys, `kOptSpecWave` + long names |
| `Engine.cpp` | `s.wave1/2`, bank init in `prepare()` |
| `move/pathogen_move.cpp` | `Osc1Wave` in osc1 slot 4, `Osc2Wave` in osc2 slot 7 (root page unchanged) |
| `scripts/build-move.sh`, `CMakeLists.txt` | `core/src/Spectral.cpp` |
| `move/help.json` | one entry per osc page (≤ 20 chars a line, ASCII) |
| `Mutate.cpp` | Choice params already mutate; check the rate so waves don't jump on every mild Mutate |
| `plugin/ui` | `SEL("osc1_wave")` on the osc panels; `fmt.js` shape label becomes `Vox2→Saw 40%` when a wave is set; `viz.js` draws the wave |
| `tools/ui_data.cpp` | exports a 128-point preview of each wave into `parameters.json`, so the web UI draws the engine's real waves without a JS port of the generator |
| `colony.js` | the wave keys count toward the colony only when set, so existing patches keep their colony |
| `Presets.cpp` | 8 new factory presets appended (48 → 56), one per family |
| README, manual | oscillator section, wave table |

## Tests and benchmark

- **Compatibility**: with wave 0, render every factory preset and compare with `main`
  sample for sample (engine_tests).
- **Aliasing**: wave `Buz4` (the brightest) at notes up to C8 with `inc` swept; energy at
  non-harmonic bins below −80 dB relative to the fundamental.
- **Continuity**: slow pitch glide across every level boundary; no step in the output
  greater than the signal's own slope allows.
- **Level**: RMS of every wave within ±1 dB of the saw.
- **Determinism**: a checksum of the generated bank, pinned in the tests, so a changed formula
  fails CI (that is the "never change a released wave" rule, enforced).
- **move-harness**: new keys show up in chain_params; tripwire passes with waves driven.
- **Benchmark**: `heavyPatch` in `tools/bench.cpp` gets both oscillators on a spectral wave at
  Shape 32 (two-level read + saw), sync and FM on. Compare `pathogen-bench` and
  `scripts/bench-move.sh` with `main`; target: no more than a few percent on the Move worst case.

## Later, not in the first cut

- **Wave scan**: a continuous mod destination (appended to `ModDst`) that crossfades between
  neighbouring waves. The family ordering is there so that scanning sounds related.
- More families appended after 32 (the range just grows).

## Prototype results

Measured on the branch (engine-tests prints the aliasing lines on every run).

- **Classic is untouched**: all 48 earlier factory presets and the demo render bit-identically to 0.8.
- **Aliasing below 10 kHz** (osc 1 alone, filter open, Blackman-Harris FFT, power more than
  6 bins from any harmonic, relative to the total):

  | Note | Classic saw (polyBLEP) | Hollow 1 | Buzz 4 (brightest) |
  |---|---|---|---|
  | 48 | −65.9 dB | −82.7 dB | −62.5 dB |
  | 72 | −57.3 dB | −77.6 dB | −65.3 dB |
  | 96 | −51.7 dB | −70.3 dB | −66.7 dB |
  | 115 | −47.9 dB | −87.9 dB | −79.9 dB |

- **Level**: every wave's RMS is within 0.5 dB of the saw unless the peak limit took over;
  through a filter at ~7 kHz, Buzz 3 and 4 still play 6–10 dB quieter than the rest.
- **CPU, per voice** (`pathogen-bench`, worst case: both oscillators on a wave at Shape
  32/40 with sync and FM; `--classic` is the old worst case). Move (Cortex-A72), two runs at
  8, 12 and 16 voices each:

  | | Classic | Spectral, whole-octave fade | Spectral, top-third fade (now) |
  |---|---|---|---|
  | per voice | 22.0–23.6 µs | 32.6–35.2 µs (+50 %) | 30.4–32.0 µs (+38 %) |
  | mean share of Schwung's slack, 12 voices | 11.6 % | 17.5 % | 15.5 % |

  On an Apple-silicon Mac: 2.1 µs classic, 2.6 µs spectral.
- **Realtime**: `move-harness` with the tripwire passes on aarch64 Linux (podman).
- **Plugin**: AU and Standalone build; the UI self-test passes.
