// SPDX-License-Identifier: MIT
/* Raw integer -> musical units, from the `display` formulas in parameters.json.
   Keyed by parameter key (the `display` strings are prose, not machine-readable). */
(function () {
  const pct = (x, d = 0) => x.toFixed(d) + " %";
  const sgn = (x, d = 0) => (x > 0 ? "+" : x < 0 ? "−" : "") + Math.abs(x).toFixed(d);
  const hz = f => (f >= 1000 ? (f / 1000).toFixed(f >= 10000 ? 1 : 2) + " kHz" : f >= 100 ? f.toFixed(0) + " Hz" : f.toFixed(1) + " Hz");
  const sec = s => (s < 0.01 ? (s * 1000).toFixed(1) + " ms" : s < 1 ? (s * 1000).toFixed(0) + " ms" : s.toFixed(s < 10 ? 2 : 1) + " s");
  const u = v => v / 127;

  const F = {
    cutoffHz: v => 440 * Math.pow(2, (3 + v * 132 / 127 - 69) / 12),
    envSec: v => 0.0005 * Math.pow(20000, v / 127),
    lfoHz: v => 0.02 * Math.pow(2000, v / 127),
    chorusHz: v => 0.05 * Math.pow(100, v / 127),
    delayHz: v => 500 * Math.pow(36, v / 127),
    glideSec: v => 0.003 * Math.pow(1000, v / 127),
  };

  const SHAPE = ["Sine", "Tri", "Saw", "Pulse"];
  // With a spectral wave (osc*_wave > 0) the left half morphs from that wave to saw.
  function shape(v, wave) {
    let names = SHAPE, seg;
    if (wave > 0 && v < 64) {
      const P = window.PATHOGEN_PARAMS.parameters.find(p => p.key === "osc1_wave");
      names = [P.long_options[wave], "Saw"]; seg = [0, 1, v / 64];
    } else seg = v <= 32 ? [0, 1, v / 32] : v <= 64 ? [1, 2, (v - 32) / 32] : [2, 3, (v - 64) / 63];
    const t = seg[2];
    if (t < 0.03) return names[seg[0]];
    if (t > 0.97) return names[seg[1]];
    return names[seg[0]] + "→" + names[seg[1]] + " " + Math.round(t * 100) + "%";
  }
  let ctx = () => 0; // reads another parameter (app.js sets it): the shape label depends on the wave
  const lr = (v, a, b) => (v === 0 ? "Even" : (v < 0 ? a : b) + " " + Math.round(Math.abs(v) / (v < 0 ? 64 : 63) * 100) + "%");

  const table = {
    osc1_shape: v => shape(v, ctx("osc1_wave")), osc2_shape: v => shape(v, ctx("osc2_wave")),
    osc1_pw: v => pct(50 + 48 * u(v), 1), osc2_pw: v => pct(50 + 48 * u(v), 1),
    osc1_semi: v => sgn(v) + " st", osc2_semi: v => sgn(v) + " st",
    osc2_detune: v => (100 * u(v) * u(v)).toFixed(1) + " ct",
    osc2_fm: v => "idx " + (3 * u(v) * u(v)).toFixed(2),
    osc_balance: v => lr(v, "Osc1", "Osc2"),
    sub_level: v => pct(u(v) * 100), noise_level: v => pct(u(v) * 100), drive: v => pct(u(v) * 100),
    cutoff: v => hz(F.cutoffHz(v)), resonance: v => pct(u(v) * 100),
    filter_env: v => sgn(v / 64 * 72, 1) + " st", key_track: v => sgn(v / 64 * 100) + " %", vel_filter: v => sgn(v / 64 * 36, 1) + " st",
    cutoff2: v => sgn(v * 0.75, 1) + " st", resonance2: v => pct(u(v) * 100), filter_bal: v => lr(v, "F1", "F2"),
    fenv_attack: v => sec(F.envSec(v)), fenv_decay: v => sec(F.envSec(v)), fenv_sustain: v => pct(u(v) * 100), fenv_release: v => sec(F.envSec(v)),
    aenv_attack: v => sec(F.envSec(v)), aenv_decay: v => sec(F.envSec(v)), aenv_sustain: v => pct(u(v) * 100), aenv_release: v => sec(F.envSec(v)),
    vel_amp: v => pct(u(v) * 100),
    lfo_rate: v => hz(F.lfoHz(v)), lfo2_rate: v => hz(F.lfoHz(v)),
    lfo_pitch: v => (12 * u(v) * u(v)).toFixed(2) + " st", lfo_cutoff: v => sgn(v / 64 * 48, 1) + " st", lfo_pw: v => pct(45 * u(v), 1),
    mod1_amt: v => sgn(v / 64 * 100) + " %", mod2_amt: v => sgn(v / 64 * 100) + " %", mod3_amt: v => sgn(v / 64 * 100) + " %",
    arp_oct: v => v + (v === 1 ? " oct" : " oct"), arp_gate: v => pct(5 + 95 * u(v)), arp_swing: v => pct(50 + 25 * u(v)),
    chorus_mix: v => pct(u(v) * 100), chorus_rate: v => F.chorusHz(v).toFixed(2) + " Hz", chorus_depth: v => pct(u(v) * 100),
    delay_mix: v => pct(u(v) * 100), delay_fb: v => pct(95 * u(v)), delay_tone: v => hz(F.delayHz(v)),
    infect: v => pct(u(v) * 100), mutate_depth: v => pct(u(v) * 100),
    unison: v => v + (v === 1 ? " voice" : " voices"),
    uni_detune: v => (60 * u(v) * u(v)).toFixed(0) + " ct",
    glide: v => (v === 0 ? "Off" : sec(F.glideSec(v))),
    bend_range: v => "±" + v + " st", pan_spread: v => pct(u(v) * 100),
    volume: v => (v === 0 ? "−∞ dB" : (20 * Math.log10(0.5 * u(v) * u(v))).toFixed(1) + " dB"),
    preset: v => String(v + 1).padStart(2, "0"),
  };

  window.PathogenFmt = {
    F,
    setContext(get) { ctx = get; },
    format(p, v) {
      if (p.type === "enum") {
        const o = p.long_options || p.options;
        return o[v] !== undefined ? o[v] : String(v);
      }
      const f = table[p.key];
      return f ? f(v) : String(v) + (p.unit ? " " + p.unit : "");
    },
  };
})();
