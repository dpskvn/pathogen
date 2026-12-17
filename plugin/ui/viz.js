// SPDX-License-Identifier: MIT
/* Visualisations, all computed from parameter values alone.
   Each returns an SVG string; app.js re-renders when a dependency key changes. */
(function () {
  const F = () => window.PathogenFmt.F;
  const lerp = (a, b, t) => a + (b - a) * t;

  /* ---------- oscillator shape ---------- */
  // spec: a spectral wave's points over one cycle (engine phase), scaled to a peak
  // of 1 so spiky waves fill the scope; null for the classic morph.
  function wave(p, v, duty, spec) {
    const sine = Math.sin(2 * Math.PI * p);
    const tri = p < .25 ? 4 * p : p < .75 ? 2 - 4 * p : 4 * p - 4;
    const saw = 2 * ((p + .5) % 1) - 1;
    const pul = p < duty ? 1 : -1;
    if (spec && v < 64) {                    // this saw is the engine's shifted by half a cycle
      const n = spec.length, x = ((p + .5) % 1) * n, i = Math.floor(x);
      return lerp(lerp(spec[i], spec[(i + 1) % n], x - i), saw, v / 64);
    }
    if (v <= 32) return lerp(sine, tri, v / 32);
    if (v <= 64) return lerp(tri, saw, (v - 32) / 32);
    return lerp(saw, pul, (v - 64) / 63);
  }
  function osc(g, pre) {
    const v = g(pre + "_shape"), duty = (50 + 48 * g(pre + "_pw") / 127) / 100, w = g(pre + "_wave");
    let spec = w > 0 ? window.PATHOGEN_PARAMS.spectral_waves[w - 1] : null;
    if (spec) { const pk = Math.max(...spec.map(Math.abs)) || 1; spec = spec.map(y => y / pk); }
    const W = 200, H = 44, N = 200, pts = [];
    for (let i = 0; i <= N; i++) {
      const ph = (i / N * 2) % 1;           // two cycles
      const y = wave(i === N ? 0.9999 : ph, v, duty, spec);
      pts.push((i / N * W).toFixed(1) + "," + (H / 2 - y * (H / 2 - 4)).toFixed(1));
    }
    return `<svg viewBox="0 0 ${W} ${H}" preserveAspectRatio="none" aria-hidden="true">
      <line class="v-grid" x1="0" x2="${W}" y1="${H / 2}" y2="${H / 2}"/>
      <polyline class="v-line" points="${pts.join(" ")}"/></svg>`;
  }

  /* ---------- ADSR (exponential segments, log-ish stage widths) ---------- */
  function env(g, pre) {
    const A = F().envSec(g(pre + "_attack")), D = F().envSec(g(pre + "_decay")), R = F().envSec(g(pre + "_release"));
    const S = g(pre + "_sustain") / 127;
    const m = t => .1 + .9 * Math.log10(t / .0005) / Math.log10(20000);
    const wa = m(A), wd = m(D), wr = m(R), ws = .45, tot = wa + wd + ws + wr;
    const W = 200, H = 44, top = 5, bot = H - 3;
    const X = u => u / tot * W, Y = l => bot - l * (bot - top);
    const e = u => (1 - Math.exp(-4 * u)) / (1 - Math.exp(-4));
    const seg = (x0, x1, l0, l1, n, rise) => {
      const o = [];
      for (let i = 1; i <= n; i++) { const u = i / n, k = rise ? e(u) : 1 - e(u); o.push([x0 + (x1 - x0) * u, rise ? lerp(l0, l1, k) : lerp(l1, l0, k)]); }
      return o;
    };
    let x = 0; const pts = [[0, 0]];
    pts.push(...seg(x, x += X(wa), 0, 1, 14, true));
    pts.push(...seg(x, x += X(wd), 1, S, 14, false));
    pts.push([x += X(ws), S]);
    pts.push(...seg(x, x += X(wr), S, 0, 14, false));
    const d = pts.map(p => p[0].toFixed(1) + "," + Y(p[1]).toFixed(1)).join(" ");
    const xs = [X(wa), X(wa + wd), X(wa + wd + ws)];
    return `<svg viewBox="0 0 ${W} ${H}" preserveAspectRatio="none" aria-hidden="true">
      ${xs.map(v => `<line class="v-grid" x1="${v.toFixed(1)}" x2="${v.toFixed(1)}" y1="0" y2="${H}"/>`).join("")}
      <polygon class="v-fill" points="0,${bot} ${d}"/><polyline class="v-line" points="${d}"/></svg>`;
  }

  /* ---------- filter response ---------- */
  const cabs = (re, im) => Math.hypot(re, im);
  function two(x, q, kind) {                // |H| of a 2-pole section, x = f/fc
    const re = 1 - x * x, im = x / q, den = cabs(re, im);
    if (kind === "lp") return 1 / den;
    if (kind === "hp") return x * x / den;
    if (kind === "bp") return (x / q) / den;
    return Math.abs(re) / den;               // notch
  }
  const qOf = r => .6 + r / 127 * 9;
  function f1(x, mode, r) {
    const q = qOf(r);
    if (mode === 0) return two(x, .55, "lp") * two(x, q, "lp");
    if (mode === 1) return two(x, q, "lp");
    if (mode === 2) return two(x, q, "bp");
    return two(x, q, "hp");
  }
  function f2(x, mode, r) { return two(x, qOf(r), ["lp", "hp", "bp", "nt"][mode]); }
  function filter(g) {
    const fc1 = F().cutoffHz(g("cutoff")), fc2 = fc1 * Math.pow(2, g("cutoff2") * .75 / 12);
    const mode = g("filter_mode"), r1 = g("resonance"), route = g("filter_route"), m2 = g("filter2_mode"), r2 = g("resonance2");
    const bal = (g("filter_bal") + 64) / 127;
    const W = 400, H = 70, N = 120, lo = Math.log10(20), hi = Math.log10(20000);
    const X = f => (Math.log10(f) - lo) / (hi - lo) * W;
    const Y = a => { const db = Math.max(-36, Math.min(18, 20 * Math.log10(a + 1e-6))); return H - 4 - (db + 36) / 54 * (H - 10); };
    const A = [], B = [], C = [];
    for (let i = 0; i <= N; i++) {
      const f = Math.pow(10, lo + (hi - lo) * i / N);
      const a1 = f1(f / fc1, mode, r1), a2 = f2(f / fc2, m2, r2);
      A.push(X(f).toFixed(1) + "," + Y(a1).toFixed(1));
      B.push(X(f).toFixed(1) + "," + Y(a2).toFixed(1));
      const comb = route === 1 ? a1 * a2 : route === 2 ? (1 - bal) * a1 + bal * a2 : a1;
      C.push(X(f).toFixed(1) + "," + Y(comb).toFixed(1));
    }
    const peak = Math.min(20000, fc1 * Math.pow(2, g("filter_env") / 64 * 72 / 12)), px = X(Math.max(20, peak)), cx = X(fc1);
    const grid = [100, 1000, 10000].map(f => `<line class="v-grid" x1="${X(f).toFixed(1)}" x2="${X(f).toFixed(1)}" y1="0" y2="${H}"/>`).join("");
    let body;
    if (route === 0) body = `<polygon class="v-fill" points="0,${H} ${A.join(" ")} ${W},${H}"/><polyline class="v-line" points="${A.join(" ")}"/>`;
    else if (route === 3) body = `<polyline class="v-line" points="${A.join(" ")}"/><polyline class="v-line2" points="${B.join(" ")}"/>`;
    else body = `<polyline class="v-line3" points="${A.join(" ")}"/><polygon class="v-fill" points="0,${H} ${C.join(" ")} ${W},${H}"/><polyline class="v-line" points="${C.join(" ")}"/>`;
    // envelope sweep: bracket from cutoff to cutoff + env amount (arrow shows direction, so it works without colour)
    const dir = peak >= fc1 ? 1 : -1;
    return `<svg viewBox="0 0 ${W} ${H}" preserveAspectRatio="none" aria-hidden="true">${grid}${body}
      <line class="v-cut" x1="${cx.toFixed(1)}" x2="${cx.toFixed(1)}" y1="0" y2="${H}"/>
      <line class="v-sweep" x1="${cx.toFixed(1)}" x2="${px.toFixed(1)}" y1="7" y2="7"/>
      <path class="v-sweep-h" d="M${px.toFixed(1)} 7 l${-5 * dir} -3 v6 z"/></svg>`;
  }

  /* ---------- filter routing diagram ---------- */
  function route(g) {
    const r = g("filter_route");
    const box = (x, y, t, off) => `<g class="${off ? "v-off" : ""}"><rect class="v-box" x="${x}" y="${y}" width="22" height="14" rx="3"/><text x="${x + 11}" y="${y + 10.5}" text-anchor="middle">${t}</text></g>`;
    const ln = (a, b, c, d, off) => `<line class="v-wire ${off ? "v-off" : ""}" x1="${a}" y1="${b}" x2="${c}" y2="${d}"/>`;
    let s = "";
    if (r === 0) s = ln(2, 20, 28, 20) + box(28, 13, "F1") + ln(50, 20, 106, 20) + box(52, 13, "F2", true) ;
    else if (r === 1) s = ln(2, 20, 20, 20) + box(20, 13, "F1") + ln(42, 20, 58, 20) + box(58, 13, "F2") + ln(80, 20, 106, 20);
    else if (r === 2) s = ln(2, 20, 16, 20) + ln(16, 9, 16, 31) + ln(16, 9, 30, 9) + ln(16, 31, 30, 31) + box(30, 2, "F1") + box(30, 24, "F2") + ln(52, 9, 70, 9) + ln(52, 31, 70, 31) + ln(70, 9, 70, 31) + ln(70, 20, 106, 20);
    else s = ln(2, 9, 30, 9) + ln(2, 31, 30, 31) + box(30, 2, "F1") + box(30, 24, "F2") + ln(52, 9, 106, 9) + ln(52, 31, 106, 31) + `<text x="106" y="7" text-anchor="end" class="v-tag">L</text><text x="106" y="29" text-anchor="end" class="v-tag">R</text>`;
    if (r === 0) s = s.replace(ln(50, 20, 106, 20), ln(50, 20, 106, 20));
    return `<svg viewBox="0 0 110 40" aria-hidden="true">${s}</svg>`;
  }

  window.PathogenViz = { osc, env, filter, route };
})();
