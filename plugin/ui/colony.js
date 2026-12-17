// SPDX-License-Identifier: MIT
/* PATHOGEN UI: the Infect dish. Your sound grows as a colony of soft-bodied cells; the strain
   enters from the rim as mycelium threads and turns the cells it reaches.
   - Species: the choice-type settings (sync, filter types and routing, LFO shapes, mod routings,
     voice mode, unison, arp mode) are hashed into a seed. It fixes the layout, the clustering,
     the cells' flow and where a strain enters. It only changes when one of those settings does.
   - Traits: knob values shape the cells continuously, so turning a knob reshapes the organism
     instead of swapping it for another (see traits()).
   - Infection: Infect is the share of cells the threads have reached. Infected cells are drawn
     from the blended values you hear (choices switch at 50 %, as in the engine), in spore colour,
     with a hollow nucleus and threads over them so they read without colour.
   Everything is drawn into one canvas; the layout and the thread network are cached and rebuilt
   only when the species, the clustering or the strain changes. */
(function () {
  "use strict";
  const { byKey } = window.PathogenMeta;
  const PARAMS = Object.keys(byKey).map(k => byKey[k]);
  const TAU = Math.PI * 2;
  const clamp = (x, a = 0, b = 1) => (x < a ? a : x > b ? b : x);
  const lerp = (a, b, t) => a + (b - a) * t;

  /* ---------------------------------------------------------------- values */
  function U(v, k) {
    const p = byKey[k], x = v[k];
    if (p.type === "enum") return x / Math.max(1, p.options.length - 1);
    return (x - p.min) / (p.max - p.min);
  }
  const M = (v, k) => Math.abs(v[k]) / 64;                    // bipolar magnitude
  // What you hear: Infect blends the `morphs` parameters linearly; choices switch at 50 %.
  function blend(h, s, I) {
    const o = Object.assign({}, h);
    for (const p of PARAMS) if (p.morphs && s[p.key] !== undefined)
      o[p.key] = p.type === "enum" ? (I >= .5 ? s[p.key] : h[p.key]) : h[p.key] + (s[p.key] - h[p.key]) * I;
    return o;
  }

  /* ---------------------------------------------------------------- genome */
  const SPECIES_KEYS = ["osc2_sync", "sub_shape", "filter_mode", "filter_route", "filter2_mode", "lfo_shape", "lfo2_shape",
    "mod1_src", "mod1_dst", "mod2_src", "mod2_dst", "mod3_src", "mod3_dst", "voice_mode", "unison", "arp_mode"].filter(k => byKey[k]);
  function fnv(nums) {
    let h = 2166136261 >>> 0;
    for (const x of nums) { h ^= (x + 7) & 255; h = Math.imul(h, 16777619) >>> 0; h ^= ((x + 7) >> 8) & 255; h = Math.imul(h, 16777619) >>> 0; }
    return h;
  }
  // Keys added after the colony shipped count only when set, so existing patches keep their colony.
  const LATE_KEYS = ["osc1_wave", "osc2_wave"];
  const late = v => LATE_KEYS.flatMap((k, i) => (v[k] ? [64 * (i + 1) + Math.round(v[k])] : []));
  const species = v => fnv(SPECIES_KEYS.map(k => Math.round(v[k] || 0)).concat(late(v)));
  const fullHash = v => fnv(PARAMS.filter(p => v[p.key] !== undefined && !(LATE_KEYS.includes(p.key) && !v[p.key]))
    .map(p => Math.round(v[p.key] * 16)));
  const textHash = s => fnv(Array.from(String(s), ch => ch.charCodeAt(0)));
  function rng(seed) { let s = (seed >>> 0) || 1; return () => { s ^= s << 13; s >>>= 0; s ^= s >>> 17; s ^= s << 5; s >>>= 0; return s / 4294967296; }; }

  // Oscillator morph Sine (0) -> Tri (32) -> Saw (64) -> Pulse (127): which harmonics bend the membrane.
  function shapeHarm(v) {
    const t = v / 127 * 3, w = [0, 0, 0, 0], i = Math.min(2, Math.floor(t)), f = t - i; w[i] = 1 - f; w[i + 1] = f;
    return { tri: w[1], saw: w[2], pulse: w[3] };
  }
  function traits(v) {
    const u = k => U(v, k), m = k => M(v, k), uni = (v.unison - 1) / 3;
    const s1 = shapeHarm(v.osc1_shape), s2 = shapeHarm(v.osc2_shape), b = .5 + .5 * (v.osc_balance / 64);
    const mix = k => lerp(s1[k], s2[k], b);
    return {
      density: .08 + .92 * u("cutoff"),                                          // bright: many small cells
      spikes: clamp(u("resonance") * 1.15 - .2 + (v.filter_route ? .35 * u("resonance2") : 0)),   // cilia
      tri: mix("tri"), saw: mix("saw"), pulse: mix("pulse"),                     // membrane shape
      pw: (u("osc1_pw") + u("osc2_pw")) / 2,
      rough: clamp(.9 * u("noise_level") + .8 * u("drive") * u("drive") + .5 * u("osc2_fm")),     // ragged edges
      stretch: clamp(.7 * u("osc2_detune") + .7 * uni * u("uni_detune")),        // elongation
      cluster: uni,                                                              // clumps
      soft: clamp((1.2 * u("aenv_attack") + .8 * u("aenv_release") + .4 * u("fenv_attack")) / 1.6),   // blurry membranes
      rate: u("lfo_rate"),                                                       // breathing speed
      depth: clamp(m("lfo_cutoff") + 2 * u("lfo_pitch") + u("lfo_pw") + .3 * (m("mod1_amt") + m("mod2_amt") + m("mod3_amt"))),
      halo: clamp(u("chorus_mix") + .8 * u("delay_mix")),
      grain: clamp(.8 * u("sub_level") + .7 * u("osc2_fm") + .3 * u("noise_level")),   // organelles
      nucleus: clamp(.35 + .65 * m("filter_env")),
      strands: clamp(1.4 * u("glide") + u("delay_fb") * u("delay_mix")),         // threads between cells
    };
  }

  /* ---------------------------------------------------------------- layout */
  const CANDIDATES = 200;
  function bestCandidates(seed, n) {           // Mitchell's best candidate: every prefix is evenly spread
    const r = rng(seed), pts = [];
    for (let i = 0; i < n; i++) {
      let best = null, bd = -1;
      for (let j = 0, tries = Math.min(24, 3 + i); j < tries; j++) {
        const a = r() * TAU, d = Math.sqrt(r()) * .42, x = .5 + Math.cos(a) * d, y = .5 + Math.sin(a) * d;
        let md = 9; for (const p of pts) { const q = (p.x - x) ** 2 + (p.y - y) ** 2; if (q < md) md = q; }
        if (md > bd) { bd = md; best = { x, y }; }
      }
      Object.assign(best, { size: .7 + .6 * r(), ph: r() * TAU, ph2: r() * TAU, ph3: r() * TAU, jit: r() - .5, nuc: r() * TAU, g: r() });
      pts.push(best);
    }
    return pts;
  }
  function entry(seed) { const a = rng(seed ^ 0x2545f491)() * TAU; return { a, x: .5 + Math.cos(a) * .46, y: .5 + Math.sin(a) * .46 }; }
  // Mycelium: a tree of segments, each with the step it grows in (its birth).
  function grow(seed, tr) {
    const r = rng(seed ^ 0x9e3779b9), e = entry(seed), step = .011;
    const curl = .22 + .7 * tr.rough + .3 * tr.stretch, branch = .035 + .1 * tr.density, crowd = 2 + Math.round(3 * tr.soft);
    const G = 36, occ = new Uint8Array(G * G), segs = [], ends = [];
    let tips = []; const n0 = 2 + Math.floor(r() * 3);
    for (let i = 0; i < n0; i++) tips.push({ x: e.x, y: e.y, h: e.a + Math.PI + (r() - .5) * 1.3, w: 1 });
    let s;
    for (s = 1; s <= 220 && tips.length && segs.length < 2600; s++) {
      const nt = [];
      for (const t of tips) {
        const h = t.h + (r() - .5) * curl, nx = t.x + Math.cos(h) * step, ny = t.y + Math.sin(h) * step;
        const gi = Math.min(G - 1, nx * G | 0) + Math.min(G - 1, ny * G | 0) * G;
        if (Math.hypot(nx - .5, ny - .5) > .47 || (occ[gi] >= crowd && s > 6)) { ends.push({ x: t.x, y: t.y, b: s - 1, w: t.w }); continue; }
        occ[gi]++; segs.push({ x0: t.x, y0: t.y, x1: nx, y1: ny, b: s, w: t.w });
        nt.push({ x: nx, y: ny, h, w: Math.max(.35, t.w * .995) });
        if (r() < branch && nt.length < 70) nt.push({ x: nx, y: ny, h: h + (r() < .5 ? 1 : -1) * (.45 + r() * .7), w: t.w * .7 });
      }
      tips = nt;
    }
    tips.forEach(t => ends.push({ x: t.x, y: t.y, b: s - 1, w: t.w }));
    return { segs, ends, S: s - 1, step };
  }

  /* ---------------------------------------------------------------- drawing */
  function palette() {
    const cs = getComputedStyle(document.documentElement), v = (n, d) => cs.getPropertyValue(n).trim() || d;
    return { host: v("--host", "#175e32"), hostDim: v("--host-dim", "#5da57a"), spore: v("--spore", "#6b2fa0"),
      dish0: v("--dish-0", "#f4eed7"), dish1: v("--dish-1", "#e1d8b6"), lineHi: v("--line-hi", "#45422f"), cream: v("--on-spore", "#f7f2de") };
  }

  function create(cv) {
    const c = cv.getContext("2d");
    const st = { hs: null, sk: null, layoutKey: null, pts: null, cells: null, myc: null };
    let ht, stt, bt, I = 0, n = 0, R = 0, sorted = null, sortedKey = "";

    // host, strain: {key: value}; strain may be null (the Move does not report a captured
    // sound): then `strainName` seeds the threads and the infected cells keep your traits.
    // cellScale < 1 draws fewer, larger cells (small dishes).
    function update(host, strain, infect, strainName, cellScale = 1) {
      const hs = species(host);
      if (hs !== st.hs) {
        st.hs = hs; st.pts = bestCandidates(hs, CANDIDATES); const r = rng(hs ^ 0x51ed270b);
        st.flow = r() * TAU;
        st.centres = Array.from({ length: 2 + Math.floor(r() * 4) }, () => { const a = r() * TAU, d = .1 + r() * .25; return { x: .5 + Math.cos(a) * d, y: .5 + Math.sin(a) * d }; });
        st.layoutKey = null;
      }
      const s = strain ? Object.assign({}, host, strain) : host;
      ht = traits(host); stt = traits(s); I = clamp(infect); bt = strain ? traits(blend(host, s, I)) : ht;
      const sk = strain ? fullHash(s) : textHash(strainName || "strain");
      if (sk !== st.sk) { st.sk = sk; st.myc = grow(strain ? species(s) : sk, stt); st.layoutKey = null; }
      const cl = ht.cluster * .5, key = cl.toFixed(3);
      if (key !== st.layoutKey) {                 // positions, when the front reaches each cell, nearest older neighbour
        st.layoutKey = key;
        const { segs, step } = st.myc;
        st.cells = st.pts.map(p => {
          let best = st.centres[0], bd = 9;
          for (const q of st.centres) { const d = (q.x - p.x) ** 2 + (q.y - p.y) ** 2; if (d < bd) { bd = d; best = q; } }
          const x = lerp(p.x, best.x, cl), y = lerp(p.y, best.y, cl);
          let bb = 1e9; for (const g of segs) { const d = Math.hypot(g.x1 - x, g.y1 - y), b = g.b + d / step; if (b < bb) bb = b; }
          return Object.assign({}, p, { x, y, ang: st.flow + Math.sin(x * 5 + y * 3) * .9 + p.jit * .5, inf: bb });
        });
        st.cells.forEach((k, i) => { let bj = -1, bd = 9; for (let j = 0; j < i; j++) { const o = st.cells[j], d = (o.x - k.x) ** 2 + (o.y - k.y) ** 2; if (d < bd) { bd = d; bj = j; } } k.nn = bj; });
      }
      n = Math.min(CANDIDATES, 26 + ht.density * 160 * cellScale); R = .42 * Math.sqrt(.6 / n);
    }

    // t: seconds; live: animate (breathing, cilia, spore heads)
    function draw(t, live) {
      if (!st.cells) return;
      const W = cv.width, C = palette(), N = Math.ceil(n), cells = st.cells.slice(0, N), Rp = R * W;
      const skey = N + ":" + st.hs + ":" + st.layoutKey + ":" + st.sk;
      if (skey !== sortedKey) { sortedKey = skey; sorted = cells.map(k => k.inf).sort((a, b) => a - b); }
      // Infect = the share of cells reached
      const front = I <= 0 ? -1 : I >= 1 ? 1e9 : sorted[Math.min(sorted.length - 1, Math.floor(I * sorted.length))] - .01;
      c.clearRect(0, 0, W, W); c.save(); c.beginPath(); c.arc(W / 2, W / 2, W / 2 - 3, 0, TAU); c.clip();
      const g = c.createRadialGradient(W * .4, W * .38, 10, W / 2, W / 2, W / 2); g.addColorStop(0, C.dish0); g.addColorStop(1, C.dish1);
      c.fillStyle = g; c.fillRect(0, 0, W, W);
      const sa = Math.max(ht.strands, I > 0 ? bt.strands : 0);
      if (sa > .02) {
        c.lineWidth = W / 300; c.strokeStyle = C.host; c.globalAlpha = sa * .45; c.beginPath();
        cells.forEach(k => { if (k.nn < 0) return; const o = cells[k.nn], mx = (k.x + o.x) / 2 + (k.y - o.y) * .25, my = (k.y + o.y) / 2 - (k.x - o.x) * .25;
          c.moveTo(k.x * W, k.y * W); c.quadraticCurveTo(mx * W, my * W, o.x * W, o.y * W); });
        c.stroke(); c.globalAlpha = 1;
      }
      const frac = n - Math.floor(n);
      cells.forEach((k, i) => {
        const sick = I > 0 && k.inf <= front;
        c.globalAlpha = i === N - 1 && frac > 0 ? frac : 1;   // the newest cell fades in as cutoff rises
        cell(k.x * W, k.y * W, Rp * k.size, sick ? bt : ht, k, t, sick, live, C);
      });
      c.globalAlpha = 1;
      if (I > 0) mycelium(W, I >= 1 ? 1e9 : front + 1.5, t, live, C);
      c.restore();
      c.lineWidth = 5; c.strokeStyle = C.lineHi; c.beginPath(); c.arc(W / 2, W / 2, W / 2 - 3, 0, TAU); c.stroke();
      c.lineWidth = 3; c.strokeStyle = "rgba(255,255,255,.18)"; c.beginPath(); c.arc(W / 2, W / 2, W / 2 - 14, 3.5, 4.5); c.stroke();
    }

    function cell(x, y, R, tr, k, t, sick, live, C) {
      const L = live ? 1 : 0, P = 30, pts = [];
      const breathe = 1 + L * (tr.depth * .09 * Math.sin(t * (.6 + tr.rate * 6) + k.ph) + .02 * Math.sin(t * .7 + k.ph2));
      const a2 = tr.saw * .13 + tr.pw * .08, a3 = tr.tri * .12, a4 = tr.pulse * .12, ro = tr.rough;
      const el = 1 + tr.stretch * .9, ca = Math.cos(k.ang), sn = Math.sin(k.ang), drift = L * t * .15;
      for (let i = 0; i < P; i++) {
        const th = i / P * TAU;
        const rr = R * breathe * (1 + .18 * tr.saw * Math.cos(th + k.ph) + a2 * Math.sin(2 * th + k.ph) + a3 * Math.sin(3 * th + k.ph2 + drift) + a4 * Math.cos(4 * th + k.ph3)
          + ro * .11 * Math.sin(9 * th + k.ph * 3 + drift * 2) + ro * .07 * Math.sin(13 * th + k.ph2 * 5));
        const lx = Math.cos(th) * rr * el, ly = Math.sin(th) * rr / el;
        pts.push([x + lx * ca - ly * sn, y + lx * sn + ly * ca]);
      }
      const edge = sick ? C.spore : C.host, fill = sick ? C.spore : C.hostDim, ga = c.globalAlpha;
      if (tr.halo > .02) { c.globalAlpha = ga * tr.halo * .35; c.lineWidth = 1.5; c.strokeStyle = edge; c.beginPath(); c.ellipse(x, y, R * 1.35 * el, R * 1.35 / el, k.ang, 0, TAU); c.stroke(); }
      const nc = Math.round(tr.spikes * 18);
      if (nc) {
        c.globalAlpha = ga * .8; c.lineWidth = 1.1; c.strokeStyle = edge; c.beginPath();
        for (let j = 0; j < nc; j++) {
          const p = pts[Math.floor(j / nc * P)], dx = p[0] - x, dy = p[1] - y, l = Math.hypot(dx, dy) || 1;
          const len = R * (.18 + .55 * tr.spikes) * (1 + L * .2 * Math.sin(t * 3 + j + k.ph)), wv = Math.sin(j * 1.7 + k.ph) * .4;
          c.moveTo(p[0], p[1]); c.quadraticCurveTo(p[0] + dx / l * len * .5 - dy / l * len * wv, p[1] + dy / l * len * .5 + dx / l * len * wv, p[0] + dx / l * len, p[1] + dy / l * len);
        }
        c.stroke();
      }
      c.beginPath();
      c.moveTo((pts[P - 1][0] + pts[0][0]) / 2, (pts[P - 1][1] + pts[0][1]) / 2);
      for (let i = 0; i < P; i++) { const p = pts[i], q = pts[(i + 1) % P]; c.quadraticCurveTo(p[0], p[1], (p[0] + q[0]) / 2, (p[1] + q[1]) / 2); }
      c.closePath();
      c.globalAlpha = ga * (sick ? .42 : .3); c.fillStyle = fill; c.fill();
      c.globalAlpha = ga * (.18 + .1 * tr.soft); c.lineWidth = 2 + 7 * tr.soft; c.strokeStyle = edge; c.stroke();
      c.globalAlpha = ga * .95; c.lineWidth = Math.max(.8, 1.9 - 1.1 * tr.soft); c.stroke();
      const ng = tr.grain * 9; c.fillStyle = edge;
      for (let j = 0; j < Math.ceil(ng); j++) {
        const a = k.ph + j * 2.39996, d = R * (.35 + .3 * ((j * .618 + k.g) % 1));
        c.globalAlpha = ga * .7 * clamp(ng - j); c.beginPath(); c.arc(x + Math.cos(a) * d, y + Math.sin(a) * d, Math.max(1, R * .07), 0, TAU); c.fill();
      }
      // nucleus: solid in your cells, a ring with a pale core in infected ones
      const nx = x + Math.cos(k.nuc) * R * .22, ny = y + Math.sin(k.nuc) * R * .22, nr = R * .38 * tr.nucleus;
      c.globalAlpha = ga * .9; c.beginPath(); c.arc(nx, ny, nr, 0, TAU);
      if (sick) { c.fillStyle = C.cream; c.fill(); c.lineWidth = Math.max(1.2, nr * .35); c.strokeStyle = C.spore; c.stroke(); }
      else { c.fillStyle = C.host; c.fill(); }
      c.globalAlpha = ga;
    }

    function mycelium(W, front, t, live, C) {
      const { segs, ends } = st.myc, buckets = [[], [], []];
      for (const s of segs) if (s.b <= front) buckets[s.w > .8 ? 2 : s.w > .5 ? 1 : 0].push(s);
      const base = W / 360 * (.55 + .8 * stt.soft + .5 * stt.grain);
      c.lineCap = "round"; c.strokeStyle = C.spore;
      buckets.forEach((bk, i) => {
        if (!bk.length) return; c.beginPath();
        for (const s of bk) { c.moveTo(s.x0 * W, s.y0 * W); c.lineTo(s.x1 * W, s.y1 * W); }
        c.globalAlpha = .14; c.lineWidth = base * (1.2 + i) * 2.2; c.stroke();
        c.globalAlpha = .7; c.lineWidth = base * (.6 + i * .45); c.stroke();
      });
      c.lineCap = "butt"; c.fillStyle = C.spore; c.globalAlpha = .9;
      for (const s of segs) if (s.b <= front && s.b > front - 2.5) { c.beginPath(); c.arc(s.x1 * W, s.y1 * W, base * 1.8, 0, TAU); c.fill(); }
      const sr = W / 360 * (2 + 4 * stt.spikes);         // spore heads on finished tips (resonance)
      c.globalAlpha = .95; c.lineWidth = 1.4;
      for (const e of ends) if (e.b <= front - 3) {
        const p = 1 + (live ? .12 * Math.sin(t * 2 + e.x * 40) : 0);
        c.beginPath(); c.arc(e.x * W, e.y * W, sr * p * (.6 + .5 * e.w), 0, TAU); c.fillStyle = C.cream; c.fill(); c.stroke();
      }
      c.globalAlpha = 1;
    }

    return { update, draw };
  }

  window.PathogenColony = { create, species, traits, blend };
})();
