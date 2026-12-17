# Spectral waves (design sketch)

Status: proposal, nothing implemented. Branch `spectral-waves`.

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
| 13–16 | Sparse | `Spr1..4` | `n ≡ 1 (mod m)`, `1/√n`, m = 3, 4, 5, 7 (glassy, bell-like) |
| 17–20 | Comb | `Cmb1..4` | saw with every k-th harmonic removed, k = 3, 4, 5; plus k = 3 offset by 1 |
| 21–24 | Peak | `Pk1..4` | `1/n` plus a single boosted harmonic (×8) at n = 4, 8, 16, 32 |
| 25–28 | Buzz | `Buz1..4` | `1/n^q`, q = 0.75, 0.5, 0.25, 0 (band-limited pulse train) |
| 29–32 | Spore | `Spo1..4` | `1/n` envelope × seeded random gains in [0.2, 1.8], fixed seeds 1..4 |

Spore uses the engine's own `Noise` generator with a fixed seed, so it is deterministic on every
platform (no `std::` distributions, whose output differs between standard libraries).

Every wave is normalized once to the RMS of the saw (1/√3), then clipped in gain so its peak
stays ≤ 1.5, so the Shape morph and wave changes stay level-matched.

## Tables (generated, not shipped)

Built once per process in a static `SpectralBank`, from `Engine::prepare()` behind
`std::call_once` (prepare runs on the loader thread, never the audio callback). Nothing is
generated in the audio path and nothing is allocated after `prepare()`.

Mip levels per wave: level `L` holds harmonics `1..H_L`, `H_L = 512 >> L`, L = 0..9.
Table length `N_L = max(64, 4·H_L)`: 2048, 1024, 512, 256, 128, 64, 64, 64, 64, 64, each with
one guard sample (`t[N] = t[0]`) for interpolation without a mask.

- Memory: ≈ 4.3 k floats ≈ 17 KB per wave, ≈ 550 KB for the bank, shared by all instances.
  Only two levels of one or two waves are hot per voice.
- Generation: lengths are powers of two and harmonics integers, so
  `sin(2πn·i/N) = sinTab[(n·i) & (N−1)]` from one 2048-point table: about 45 M multiply-adds
  for the whole bank, tens of ms on the Move, once. No FFT code needed.

### Choosing the level (control rate)

Per voice, in `control()`, from the oscillator's phase increment `inc` (pitch modulation
included, so it works at any sample rate):

```
x = log2(2 · 512 · inc)          // level whose top harmonic sits exactly at Nyquist
L = clamp(ceil(x), 0, 9)
w = clamp(x − (L − 1), 0, 1)     // 0 at the bottom of the octave, 1 at the top
out = (1 − w) · T_L(p) + w · T_{L+1}(p)
```

Both levels are alias-free over the whole octave (their top harmonics stay below Nyquist), and
`w` makes the output continuous across octave boundaries: at `x → L`, `w → 1` gives `T_{L+1}`,
which is what the next octave starts with. The top harmonic glides between fs/4 and fs/2.
When `w` is within 1/64 of 0 or 1 the voice reads one level only (decided at control rate).

Per-sample FM (`osc2_fm`) changes `inc` inside the block; the level follows the unmodulated
`inc`, the same compromise the polyBLEP path makes today.

## Hot path changes (`core/src/Voice.cpp`)

`OscShape` gains `seg = 3` (spectral → saw) and a pointer to the voice's current level pair:

```cpp
struct SpecRead {            // set in control(), read in render()
    const float* a; const float* b;  // levels L and L+1 (b == nullptr: single read)
    float sizeA, sizeB;              // N_L, N_{L+1} as floats
    float w;                         // crossfade weight of b
};

inline float specRead(float p, const SpecRead& r) {
    float fa = p * r.sizeA; int ia = (int)fa; fa -= ia;
    float v = r.a[ia] + fa * (r.a[ia + 1] - r.a[ia]);
    if (r.b) { /* same for b */ v += r.w * (vb - v); }
    return v;
}
// oscBl, seg 3:  s.wA * specRead(p, spec) + s.wB * sawBl(p, dt)
```

- Cost in the worst case: 4 loads, 3 lerps and a saw, against today's segment 0 (sine + BLAMP
  triangle), which is similar. Classic patches take the existing switch arms and pay one
  more never-taken case.
- Hard sync: `oscNaive` for seg 3 uses `specRead` of the current levels;
  `naturalWrapStep` is `wB · −2` (the spectral part is periodic, only the saw steps).
- Sub oscillator, noise, filters: untouched.

## Everything else that changes

| Where | Change |
|---|---|
| `Params.h` / `Params.cpp` | two keys, `kOptSpecWave` + long names |
| `Engine.cpp` | `s.wave1/2`, bank init in `prepare()` |
| `move/pathogen_move.cpp` | `Osc1Wave` in osc1 slot 4, `Osc2Wave` in osc2 slot 7 (root page unchanged) |
| `move/help.json` | one entry per osc page (≤ 20 chars a line, ASCII) |
| `Mutate.cpp` | Choice params already mutate; check the rate so waves don't jump on every mild Mutate |
| `plugin/ui` | `SEL("osc1_wave")` on the osc panels; `fmt.js` shape label becomes `Vox2→Saw 40%` when a wave is set; `viz.js` draws the wave |
| `tools/ui_data.cpp` | exports a 128-point preview of each wave into `parameters.json`, so the web UI draws the engine's real waves without a JS port of the generator |
| `colony.js` | add `osc1_wave`/`osc2_wave` to `SPECIES_KEYS` |
| `Presets.cpp` | 4 new factory presets appended (48 → 52) that show the bank off |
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
