// SPDX-License-Identifier: MIT
/* PATHOGEN UI — builds every control from parameters.json via the bridge.
   Layout is data (LAYOUT below); control behaviour is generic, so a new parameter only
   needs a line in LAYOUT (unplaced parameters are appended to a "More" panel, never dropped). */
(function () {
  "use strict";
  const bridge = window.pickBridge(); window.bridge = bridge;
  const { byKey, isEnum, minOf, maxOf, defOf, clamp } = window.PathogenMeta;
  const fmt = window.PathogenFmt.format, V = window.PathogenViz;
  const $ = (s, r = document) => r.querySelector(s);
  const NS = "http://www.w3.org/2000/svg";
  function h(tag, cls, html) { const e = document.createElement(tag); if (cls) e.className = cls; if (html != null) e.innerHTML = html; return e; }
  const get = k => bridge.get(k);
  const widgets = {};            // key -> [() => void]
  const vizzes = [];             // {el, deps:Set, draw}
  const placed = new Set();
  const reduceMotion = matchMedia("(prefers-reduced-motion: reduce)").matches;
  let scale = 1, layoutMode = "plugin";
  let cells = null, colCv = null, cx2 = null;

  /* ---------------------------------------------------------------- layout data */
  const K = (key, size) => ({ t: "knob", key, size });
  const SEG = (key, o) => Object.assign({ t: "seg", key }, o);
  const TOG = key => ({ t: "tog", key });
  const SEL = (key, o) => Object.assign({ t: "sel", key }, o);
  const VIZ = (kind, arg, over) => ({ t: "viz", kind, arg, over });
  const ROW = (...items) => ({ t: "row", items });
  const GROUP = (label, ...items) => ({ t: "group", label, items });
  const LAYOUT = [
    { id: "osc1", title: "Oscillator 1", items: [VIZ("osc", "osc1"), ROW(K("osc1_shape", "shape"), K("osc1_pw", "md"), K("osc1_semi", "md"))] },
    { id: "osc2", title: "Oscillator 2", items: [VIZ("osc", "osc2", TOG("osc2_sync")), ROW(K("osc2_shape", "shape"), K("osc2_pw", "md"), K("osc2_semi", "md"), K("osc2_detune", "md"), K("osc2_fm", "md"))] },
    { id: "mixer", title: "Mixer", items: [SEG("sub_shape", { cap: "Sub wave" }), ROW(K("osc_balance", "lg"), K("sub_level", "md"), K("noise_level", "md"), K("drive", "md"))] },
    { id: "filter1", title: "Filter 1", items: [VIZ("filter", null, SEG("filter_mode", { overlay: true })), ROW(K("cutoff", "hero"), K("resonance", "hero"), K("filter_env", "hero"), K("key_track", "sm"), K("vel_filter", "sm"))] },
    { id: "filter2", title: "Filter 2", items: [ROW(SEG("filter_route", { cap: "Routing" }), VIZ("route")), ROW(K("cutoff2", "md"), K("resonance2", "md"), K("filter_bal", "md"), SEG("filter2_mode", { cap: "Mode", grid: true }))] },
    { id: "fenv", title: "Filter Envelope", items: [VIZ("env", "fenv"), ROW(K("fenv_attack", "sm"), K("fenv_decay", "sm"), K("fenv_sustain", "sm"), K("fenv_release", "sm"))] },
    { id: "aenv", title: "Amp Envelope", items: [VIZ("env", "aenv"), ROW(K("aenv_attack", "sm"), K("aenv_decay", "sm"), K("aenv_sustain", "sm"), K("aenv_release", "sm"), K("vel_amp", "sm"))] },
    { id: "lfo1", title: "LFO 1", items: [ROW(SEG("lfo_shape", { glyph: true, cap: "Wave" }), SEG("lfo_sync", { cap: "Sync" })), ROW(K("lfo_rate", "md"), SEL("lfo_div", { cap: "Division" }), K("lfo_pitch", "sm"), K("lfo_cutoff", "sm"), K("lfo_pw", "sm"))] },
    { id: "lfo2", title: "LFO 2", items: [SEG("lfo2_shape", { glyph: true, cap: "Wave" }), ROW(K("lfo2_rate", "md"), { t: "col", items: [SEG("lfo2_sync", { cap: "Sync" }), SEL("lfo2_div", { cap: "Division" })] })] },
    { id: "matrix", title: "Mod Matrix", items: [{ t: "matrix" }] },
    { id: "arp", title: "Arpeggiator", items: [ROW({ t: "col", items: [SEG("arp_mode", { cap: "Mode" }), SEG("arp_rate", { cap: "Rate" })] }, { t: "col", items: [ROW(K("arp_oct", "sm"), K("arp_gate", "sm"), K("arp_swing", "sm")), TOG("arp_hold")] })] },
    { id: "fx", title: "Effects", items: [ROW(GROUP("Chorus", K("chorus_mix", "sm"), K("chorus_rate", "sm"), K("chorus_depth", "sm")), GROUP("Delay", K("delay_mix", "sm"), SEL("delay_time", { cap: "Time" }), K("delay_fb", "sm"), K("delay_tone", "sm")))] },
    { id: "global", title: "Global", items: [ROW(SEG("voice_mode", { cap: "Voices" }), K("unison", "sm"), K("uni_detune", "sm"), K("glide", "sm"), K("bend_range", "sm"), K("pan_spread", "sm"), K("volume", "lg"))] },
  ];

  /* ---------------------------------------------------------------- helpers: values */
  // Infect blends only parameters flagged `morphs` (generated from the engine).
  function infectAmt() { return get("infect") / 127; }
  // Strain Source "Captured" plays the captured sound; without one the engine falls back to
  // the bank. The Move does not report its captured sound, so it shows no rings for it.
  function capturedActive() { return get("strain_source") === 1 && (!!bridge.captured || bridge.kind === "schwung"); }
  function strainValues() {
    if (capturedActive()) return bridge.captured ? bridge.captured.values : null;
    return bridge.getStrain ? bridge.getStrain(get("infect_target")) : null;
  }
  function strainName() {
    if (capturedActive()) return bridge.captured && bridge.captured.name ? bridge.captured.name : "captured sound";
    return byKey.infect_target.options[get("infect_target")];
  }
  const pad2 = n => String(n).padStart(2, "0");
  const capturedLabel = () => (bridge.captured && bridge.captured.name ? "Capt  " + bridge.captured.name : "Captured sound");
  function heard(key) {                                      // value actually sounding, or null
    const I = infectAmt(); if (I <= 0 || !byKey[key] || !byKey[key].morphs) return null;
    const s = strainValues(); if (!s || s[key] === undefined) return null;
    const v = get(key), p = byKey[key];
    return isEnum(p) ? (I >= .5 ? s[key] : v) : v + (s[key] - v) * I;
  }
  const MODDST = window.PATHOGEN_PARAMS.mod_destinations;   // destination option -> keys it moves
  function modulatedKeys() {
    const s = new Set();
    for (let i = 1; i <= 3; i++) if (get("mod" + i + "_src") && get("mod" + i + "_dst") && get("mod" + i + "_amt"))
      (MODDST[byKey["mod" + i + "_dst"].options[get("mod" + i + "_dst")]] || []).forEach(k => s.add(k));
    if (get("lfo_cutoff")) s.add("cutoff");
    if (get("lfo_pw")) { s.add("osc1_pw"); s.add("osc2_pw"); }
    return s;
  }
  function reg(key, fn) { (widgets[key] = widgets[key] || []).push(fn); placed.add(key); }

  /* ---------------------------------------------------------------- edit path */
  function setValue(key, v) {
    const p = byKey[key]; v = clamp(v, p);
    if (v === get(key)) return;
    bridge.set(key, v);
    if (bridge.values[key] !== v) bridge.values[key] = v;
    refresh(key);
  }
  function stepValue(key, d) { setValue(key, get(key) + d); }

  /* ---------------------------------------------------------------- readout (header LCD) */
  let hoverKey = null, idleTimer = 0;
  function readout(key) {
    const p = byKey[key]; if (!p) return;
    hoverKey = key;
    if (key === "mutate") { $("#ro-sec").textContent = "Infection · Mutate"; $("#ro-val").textContent = "Evolve patch"; $("#ro-heard").textContent = "depth " + fmt(byKey.mutate_depth, get("mutate_depth")); $("#readout").classList.remove("idle"); return; }
    const v = get(key), hv = heard(key);
    $("#ro-sec").textContent = (p.section || "") + " · " + p.name;
    $("#ro-val").textContent = fmt(p, v);
    $("#ro-heard").textContent = hv != null && Math.abs(hv - v) > .4 ? "▸ heard " + fmt(p, isEnum(p) ? hv : Math.round(hv)) : "";
    $("#readout").classList.remove("idle"); clearTimeout(idleTimer);
  }
  function readoutIdle(now) {
    hoverKey = null; clearTimeout(idleTimer);
    const run = () => {
      const p = byKey.infect_target, user = bridge.userPreset;
      $("#ro-sec").textContent = user ? "My preset" : "Strain " + pad2(get("preset") + 1) + " of " + (byKey.preset.max + 1);
      $("#ro-val").textContent = user || p.options[get("preset")];
      $("#ro-heard").textContent = get("infect") ? "Infected " + Math.round(infectAmt() * 100) + " % by " + strainName() : "";
      $("#readout").classList.add("idle");
    };
    if (now) run(); else idleTimer = setTimeout(run, 700);
  }
  document.addEventListener("pointerover", e => { const c = e.target.closest && e.target.closest("[data-key]"); if (c) readout(c.dataset.key); });
  document.addEventListener("pointerout", e => { const c = e.target.closest && e.target.closest("[data-key]"); if (c && !document.querySelector(".drag")) readoutIdle(); });
  document.addEventListener("focusin", e => { const c = e.target.closest && e.target.closest("[data-key]"); if (c) readout(c.dataset.key); });

  /* ---------------------------------------------------------------- knob */
  const ang = f => -135 + 270 * f;
  const pt = (a, r) => { const t = a * Math.PI / 180; return [50 + r * Math.sin(t), 50 - r * Math.cos(t)]; };
  function arc(a0, a1, r) {
    if (Math.abs(a1 - a0) < .01) return "";
    const [x0, y0] = pt(a0, r), [x1, y1] = pt(a1, r);
    return `M${x0.toFixed(2)} ${y0.toFixed(2)}A${r} ${r} 0 ${Math.abs(a1 - a0) > 180 ? 1 : 0} ${a1 > a0 ? 1 : 0} ${x1.toFixed(2)} ${y1.toFixed(2)}`;
  }
  function makeKnob(key, size) {
    const p = byKey[key], lo = minOf(p), hi = maxOf(p), bip = lo < 0, range = hi - lo;
    const w = h("div", "ctl knob k-" + size + (bip ? " bipolar" : "")); w.dataset.key = key;
    const body = h("div", "knob-body"); body.tabIndex = 0; body.setAttribute("role", "slider");
    body.setAttribute("aria-label", p.name); body.setAttribute("aria-valuemin", lo); body.setAttribute("aria-valuemax", hi);
    body.innerHTML = `<svg viewBox="0 0 100 100" aria-hidden="true">
      <circle class="rim" cx="50" cy="50" r="48"/><circle class="plate" cx="50" cy="50" r="33"/>
      <path class="trk" d="${arc(-135, 135, 40)}"/><path class="bleed"/><path class="fil"/>
      ${bip ? '<path class="det" d="M50 0V7"/>' : ""}
      <g class="ptr"><line x1="50" y1="30" x2="50" y2="14"/></g>
      <circle class="spore" r="5.5"/><path class="modm" d="M88 6l7 7-7 7-7-7z"/></svg>`;
    const lbl = h("div", "lbl", `<span class="nm"></span><span class="vl"></span>`);
    $(".nm", lbl).textContent = p.short_name || p.name; w.append(body, lbl);
    const fil = $(".fil", body), bleed = $(".bleed", body), ptr = $(".ptr", body), sp = $(".spore", body), vl = $(".vl", lbl);
    const zero = bip ? ang((0 - lo) / range) : -135;
    reg(key, () => {
      const v = get(key), a = ang((v - lo) / range);
      fil.setAttribute("d", arc(zero, a, 40)); ptr.setAttribute("transform", `rotate(${a} 50 50)`);
      vl.textContent = fmt(p, v);
      const hv = heard(key), inf = hv != null && Math.abs(hv - v) / range > .008;
      w.classList.toggle("infected", inf);
      if (inf) { const ah = ang((hv - lo) / range); bleed.setAttribute("d", arc(a, ah, 40)); const [x, y] = pt(ah, 40); sp.setAttribute("cx", x); sp.setAttribute("cy", y); }
      const m = modulatedKeys().has(key); w.classList.toggle("is-mod", m);
      body.setAttribute("aria-valuenow", v);
      body.setAttribute("aria-valuetext", fmt(p, v) + (inf ? ", heard " + fmt(p, Math.round(hv)) : "") + (m ? ", modulated" : ""));
    });
    // pointer: vertical drag, shift = fine
    let drag = null;
    body.addEventListener("pointerdown", e => {
      if (e.button !== 0) return; body.setPointerCapture(e.pointerId); body.focus({ preventScroll: true });
      drag = { y: e.clientY, acc: get(key) }; w.classList.add("drag"); readout(key); e.preventDefault();
      bridge.begin(key);   // one host undo step / automation gesture per drag
    });
    body.addEventListener("pointermove", e => {
      if (!drag) return;
      const travel = Math.max(60, Math.min(170, range * 8)) * (e.shiftKey ? 6 : 1);
      drag.acc += (drag.y - e.clientY) / scale * range / travel; drag.y = e.clientY;
      setValue(key, Math.round(Math.max(lo, Math.min(hi, drag.acc)))); drag.acc = Math.max(lo, Math.min(hi, drag.acc));
    });
    const end = () => { if (drag) bridge.end(key); drag = null; w.classList.remove("drag"); };
    body.addEventListener("pointerup", end); body.addEventListener("pointercancel", end);
    body.addEventListener("dblclick", () => setValue(key, defOf(p)));
    body.addEventListener("wheel", e => { e.preventDefault(); const s = range >= 64 && !e.shiftKey ? 2 : 1; stepValue(key, e.deltaY < 0 ? s : -s); }, { passive: false });
    body.addEventListener("keydown", e => {
      const big = Math.max(1, Math.round(range / 10)); let d = 0;
      if (e.key === "ArrowUp" || e.key === "ArrowRight") d = e.shiftKey ? big : 1;
      else if (e.key === "ArrowDown" || e.key === "ArrowLeft") d = e.shiftKey ? -big : -1;
      else if (e.key === "PageUp") d = big; else if (e.key === "PageDown") d = -big;
      else if (e.key === "Home") return (e.preventDefault(), setValue(key, lo));
      else if (e.key === "End") return (e.preventDefault(), setValue(key, hi));
      else if (e.key === "Delete" || e.key === "Backspace") return (e.preventDefault(), setValue(key, defOf(p)));
      if (d) { e.preventDefault(); stepValue(key, d); }
    });
    return w;
  }

  /* ---------------------------------------------------------------- segmented / toggle / select */
  const GLYPH = {
    Sin: "M1 7C4 -1 8 -1 11 7S18 15 21 7", Tri: "M1 7L6 1L16 13L21 7", Saw: "M1 12L11 2V12L21 2",
    Sqr: "M1 12V2H11V12H21V2", "S&H": "M1 9H5V3H9V11H13V5H17V8H21",
  };
  function makeSeg(key, o) {
    const p = byKey[key]; const w = h("div", "ctl seg" + (o.grid ? " grid" : "") + (o.glyph ? " glyph" : "") + (o.overlay ? " overlay" : "")); w.dataset.key = key;
    if (o.cap) w.append(h("div", "cap", o.cap));
    const g = h("div", "seg-g"); g.setAttribute("role", "radiogroup"); g.setAttribute("aria-label", p.name);
    const btns = p.options.map((name, i) => {
      const b = h("button", "seg-b"); b.type = "button"; b.setAttribute("role", "radio");
      if (o.glyph && GLYPH[name]) { b.innerHTML = `<svg viewBox="0 0 22 14" aria-hidden="true"><path d="${GLYPH[name]}"/></svg><span class="sr">${name}</span>`; b.title = name; }
      else b.textContent = name;
      b.addEventListener("click", () => setValue(key, i)); g.append(b); return b;
    });
    w.append(g);
    w.addEventListener("wheel", e => { e.preventDefault(); stepValue(key, e.deltaY < 0 ? 1 : -1); }, { passive: false });
    g.addEventListener("keydown", e => {
      const d = e.key === "ArrowRight" || e.key === "ArrowDown" ? 1 : e.key === "ArrowLeft" || e.key === "ArrowUp" ? -1 : 0;
      if (d) { e.preventDefault(); stepValue(key, d); const nb = btns[get(key)]; nb && nb.focus(); }
    });
    reg(key, () => {
      const v = get(key), hv = heard(key);
      btns.forEach((b, i) => { b.setAttribute("aria-checked", i === v); b.tabIndex = i === v ? 0 : -1; b.classList.toggle("on", i === v); b.classList.toggle("heard", hv != null && hv !== v && i === hv); });
      w.classList.toggle("infected", hv != null && hv !== v);
    });
    return w;
  }
  function makeTog(key) {
    const p = byKey[key], w = h("div", "ctl tog"); w.dataset.key = key;
    const b = h("button", "tog-b"); b.type = "button"; b.setAttribute("role", "switch"); b.setAttribute("aria-label", p.name);
    b.innerHTML = `<span class="led" aria-hidden="true"></span><span class="tn"></span><span class="ts"></span>`;
    $(".tn", b).textContent = p.short_name || p.name;
    b.addEventListener("click", () => setValue(key, get(key) ? 0 : 1));
    w.append(b);
    reg(key, () => { const on = get(key) === 1; b.setAttribute("aria-checked", on); b.classList.toggle("on", on); $(".ts", b).textContent = p.options[get(key)]; });
    return w;
  }
  function makeSel(key, o) {
    o = o || {}; const p = byKey[key]; const w = h("div", "ctl sel" + (o.wide ? " wide" : "")); w.dataset.key = key;
    if (o.cap) w.append(h("div", "cap", o.cap));
    const b = h("button", "sel-b"); b.type = "button"; b.setAttribute("aria-haspopup", "listbox"); b.setAttribute("aria-label", p.name);
    b.innerHTML = `<span class="sv"></span><span class="chev" aria-hidden="true">▾</span>`; w.append(b);
    b.addEventListener("click", () => openMenu(b, p.long_options || p.options, get(key), i => setValue(key, i), p.options.length > 10 ? 2 : 1));
    b.addEventListener("wheel", e => { e.preventDefault(); stepValue(key, e.deltaY < 0 ? 1 : -1); }, { passive: false });
    b.addEventListener("keydown", e => { if (e.key === "ArrowUp" || e.key === "ArrowDown") { e.preventDefault(); stepValue(key, e.key === "ArrowDown" ? 1 : -1); } });
    reg(key, () => { const v = get(key); $(".sv", b).textContent = p.options[v]; w.classList.toggle("off", p.options[v] === "Off"); });
    return w;
  }

  /* ---------------------------------------------------------------- popup menu */
  let menuEl = null;
  function closeMenu() { if (menuEl) { const a = menuEl._anchor; menuEl.remove(); menuEl = null; a && a.focus({ preventScroll: true }); } }
  function openMenu(anchor, items, cur, pick, cols, label) {
    closeMenu();
    const m = h("div", "menu"); m.setAttribute("role", "listbox"); m._anchor = anchor;
    m.style.gridTemplateColumns = `repeat(${cols || 1}, auto)`; m.style.gridAutoFlow = "column"; m.style.gridTemplateRows = `repeat(${Math.ceil(items.length / (cols || 1))}, auto)`;
    items.forEach((t, i) => {
      const b = h("button", "menu-i" + (i === cur ? " on" : "")); b.type = "button"; b.setAttribute("role", "option"); b.setAttribute("aria-selected", i === cur);
      b.textContent = (label ? String(i + 1).padStart(2, "0") + "  " : "") + t;
      b.addEventListener("click", () => { pick(i); closeMenu(); }); m.append(b);
    });
    placeMenu(m, anchor);
    (m.querySelector(".on") || m.firstChild).focus({ preventScroll: true });
    m.addEventListener("keydown", e => {
      const all = [...m.querySelectorAll(".menu-i")], i = all.indexOf(document.activeElement), rows = Math.ceil(items.length / (cols || 1));
      if (e.key === "Escape") { e.preventDefault(); closeMenu(); }
      else if (e.key === "ArrowDown") { e.preventDefault(); all[Math.min(all.length - 1, i + 1)].focus(); }
      else if (e.key === "ArrowUp") { e.preventDefault(); all[Math.max(0, i - 1)].focus(); }
      else if (e.key === "ArrowRight") { e.preventDefault(); (all[i + rows] || all[i]).focus(); }
      else if (e.key === "ArrowLeft") { e.preventDefault(); (all[i - rows] || all[i]).focus(); }
    });
    menuEl = m;
  }
  document.addEventListener("pointerdown", e => { if (menuEl && !menuEl.contains(e.target) && !menuEl._anchor.contains(e.target)) closeMenu(); }, true);
  function placeMenu(m, anchor) {
    const st = $("#stage"), ar = anchor.getBoundingClientRect(), sr = st.getBoundingClientRect();
    st.append(m);
    let x = (ar.left - sr.left) / scale, y = (ar.bottom - sr.top) / scale + 2;
    const mw = m.offsetWidth, mh = m.offsetHeight, SW = layoutMode === "plugin" ? 1200 : st.clientWidth, SH = layoutMode === "plugin" ? 720 : st.scrollHeight;
    if (x + mw > SW - 6) x = SW - 6 - mw;
    if (y + mh > SH - 6) y = (ar.top - sr.top) / scale - mh - 2;
    m.style.left = Math.max(4, x) + "px"; m.style.top = Math.max(4, y) + "px";
    menuEl = m;
  }
  // A menu in groups: [{title, cols, items: [{label, on, pick}], empty}], then a row of actions
  // [{label, pick, disabled}]. Up/Down walk every entry; Left/Right jump a column in a group.
  function openGroups(anchor, groups, actions) {
    closeMenu();
    const m = h("div", "menu menu-g"); m.setAttribute("role", "listbox"); m._anchor = anchor;
    groups.forEach(g => {
      if (!g.items.length && !g.empty) return;
      if (g.title) m.append(h("div", "menu-h", g.title));
      if (!g.items.length) { m.append(h("div", "menu-empty", g.empty)); return; }
      const cols = g.cols || 1, rows = Math.ceil(g.items.length / cols), grid = h("div", "menu-grid");
      grid.style.gridTemplateColumns = `repeat(${cols}, auto)`; grid.style.gridTemplateRows = `repeat(${rows}, auto)`;
      g.items.forEach(it => {
        const b = h("button", "menu-i" + (it.on ? " on" : "")); b.type = "button"; b.setAttribute("role", "option"); b.setAttribute("aria-selected", !!it.on);
        b.textContent = it.label; b._rows = rows;
        b.addEventListener("click", () => { closeMenu(); it.pick(); }); grid.append(b);
      });
      m.append(grid);
    });
    if (actions && actions.length) {
      const row = h("div", "menu-acts");
      actions.forEach(a => { const b = h("button", "menu-a"); b.type = "button"; b.textContent = a.label; b.disabled = !!a.disabled; b.addEventListener("click", () => { closeMenu(); a.pick(); }); row.append(b); });
      m.append(row);
    }
    placeMenu(m, anchor);
    (m.querySelector(".menu-i.on") || m.querySelector("button:not(:disabled)")).focus({ preventScroll: true });
    m.addEventListener("keydown", e => {
      const all = [...m.querySelectorAll("button:not(:disabled)")], i = all.indexOf(document.activeElement), cur = all[i];
      const sib = cur && cur.classList.contains("menu-i") ? [...cur.parentNode.children] : null, j = sib ? sib.indexOf(cur) : -1;
      if (e.key === "Escape") { e.preventDefault(); closeMenu(); }
      else if (e.key === "ArrowDown") { e.preventDefault(); all[Math.min(all.length - 1, i + 1)].focus(); }
      else if (e.key === "ArrowUp") { e.preventDefault(); all[Math.max(0, i - 1)].focus(); }
      else if (e.key === "ArrowRight" && sib) { e.preventDefault(); (sib[j + cur._rows] || cur).focus(); }
      else if (e.key === "ArrowLeft" && sib) { e.preventDefault(); (sib[j - cur._rows] || cur).focus(); }
    });
  }
  // A small dialog anchored like a menu: a message, an optional name field and two buttons.
  // ok(value, dialog) returns a Promise; resolving true closes it.
  function openDialog(anchor, { title, value, okLabel, ok }) {
    closeMenu();
    const m = h("div", "menu dlg"); m.setAttribute("role", "dialog"); m.setAttribute("aria-label", title); m._anchor = anchor;
    m.append(h("div", "menu-h", ""));
    $(".menu-h", m).textContent = title;
    let input = null;
    if (value !== undefined) { input = h("input", "dlg-in"); input.type = "text"; input.maxLength = 64; input.spellcheck = false; input.value = value; input.setAttribute("aria-label", title); m.append(input); }
    const msg = h("div", "dlg-msg"); msg.setAttribute("role", "status"); m.append(msg);
    const row = h("div", "menu-acts"), cancel = h("button", "menu-a", "Cancel"), go = h("button", "menu-a pri");
    cancel.type = go.type = "button"; go.textContent = okLabel; row.append(cancel, go); m.append(row);
    const dlg = { msg: t => { msg.textContent = t; }, label: t => { go.textContent = t; } };
    const submit = () => ok(input ? input.value : null, dlg).then(done => { if (done) closeMenu(); });
    cancel.onclick = closeMenu; go.onclick = submit;
    m.addEventListener("keydown", e => {
      if (e.key === "Escape") { e.preventDefault(); closeMenu(); }
      else if (e.key === "Enter" && e.target === input) { e.preventDefault(); submit(); }
    });
    if (input) input.addEventListener("input", () => { dlg.msg(""); dlg.label(okLabel); m._replace = false; });
    placeMenu(m, anchor);
    (input || go).focus({ preventScroll: true });
    if (input) input.select();
    return m;
  }
  // A short message in the header display, then back to the preset name.
  function notice(sec, val) {
    hoverKey = null; clearTimeout(idleTimer);
    $("#ro-sec").textContent = sec; $("#ro-val").textContent = val; $("#ro-heard").textContent = "";
    $("#readout").classList.remove("idle"); idleTimer = setTimeout(() => readoutIdle(true), 1800);
  }

  /* ---------------------------------------------------------------- viz */
  function makeViz(item) {
    const w = h("div", "viz viz-" + item.kind); const inner = h("div", "viz-in"); w.append(inner);
    const deps = new Set(); let draw;
    const wrap = fn => { draw = () => { inner.innerHTML = fn((k) => { deps.add(k); return get(k); }); }; };
    if (item.kind === "osc") { wrap(g => V.osc(g, item.arg)); deps.add(item.arg + "_shape"); deps.add(item.arg + "_pw"); }
    else if (item.kind === "env") { wrap(g => V.env(g, item.arg)); ["attack", "decay", "sustain", "release"].forEach(s => deps.add(item.arg + "_" + s)); }
    else if (item.kind === "filter") { wrap(g => V.filter(g)); ["cutoff", "resonance", "filter_mode", "filter_env", "filter_route", "cutoff2", "resonance2", "filter2_mode", "filter_bal"].forEach(k => deps.add(k)); w.setAttribute("title", "Combined filter response (log frequency, 20 Hz–20 kHz)"); }
    else if (item.kind === "route") { wrap(g => V.route(g)); deps.add("filter_route"); }
    if (item.over) w.append(item.over.t === "tog" ? makeTog(item.over.key) : makeSeg(item.over.key, item.over));
    draw(); vizzes.push({ deps, draw, dirty: false });
    return w;
  }

  /* ---------------------------------------------------------------- build layout */
  function build(it) {
    switch (it.t) {
      case "knob": return makeKnob(it.key, it.size);
      case "seg": return makeSeg(it.key, it);
      case "tog": return makeTog(it.key);
      case "sel": return makeSel(it.key, it);
      case "viz": return makeViz(it);
      case "note": return h("div", "note", it.text);
      case "row": { const r = h("div", "row"); it.items.forEach(i => r.append(build(i))); return r; }
      case "col": { const r = h("div", "col"); it.items.forEach(i => r.append(build(i))); return r; }
      case "group": { const g = h("div", "group"); g.append(h("div", "glabel", it.label)); const r = h("div", "row"); it.items.forEach(i => r.append(build(i))); g.append(r); return g; }
      case "matrix": {
        const m = h("div", "matrix"); m.append(h("div", "mh", "<span>Source</span><span>Destination</span><span>Amount</span>"));
        for (let i = 1; i <= 3; i++) { const r = h("div", "mrow"); r.append(h("span", "mn", String(i)), makeSel("mod" + i + "_src"), makeSel("mod" + i + "_dst"), makeKnob("mod" + i + "_amt", "sm")); m.append(r); }
        return m;
      }
    }
  }
  function section(def) {
    const s = h("section", "sec s-" + def.id); s.setAttribute("aria-labelledby", "t-" + def.id);
    const t = h("h2", "sec-title", def.title); t.id = "t-" + def.id; s.append(t);
    const b = h("div", "sec-body"); def.items.forEach(i => b.append(build(i))); s.append(b); return s;
  }
  const S = {}; LAYOUT.forEach(d => { S[d.id] = section(d); });

  /* Infection panel (signature) */
  function infection() {
    const s = h("section", "sec s-infection"); s.setAttribute("aria-labelledby", "t-infection");
    const t = h("h2", "sec-title", "Infection"); t.id = "t-infection"; s.append(t);
    const b = h("div", "sec-body");
    const top = h("div", "strain-row"); top.append(h("span", "cap", "Strain"));
    const prev = h("button", "step", "◀"), next = h("button", "step", "▶");
    prev.type = next.type = "button"; prev.setAttribute("aria-label", "Previous strain"); next.setAttribute("aria-label", "Next strain");
    const n = byKey.infect_target.options.length;
    // The arrows step through the bank (leaving a captured strain for the bank).
    const stepStrain = d => { const t = (get("infect_target") + n + d) % n; if (get("strain_source")) setValue("strain_source", 0); setValue("infect_target", t); };
    prev.onclick = () => stepStrain(-1);
    next.onclick = () => stepStrain(1);
    const sel = h("div", "ctl sel wide strain"); sel.dataset.key = "infect_target";
    const sb = h("button", "sel-b"); sb.type = "button"; sb.setAttribute("aria-label", "Infect strain"); sb.innerHTML = `<span class="sv"></span><span class="chev" aria-hidden="true">▾</span>`; sel.append(sb);
    sb.onclick = () => openStrainMenu(sb);
    const showStrain = () => {
      const capt = capturedActive();
      $(".sv", sb).textContent = capt ? capturedLabel() : pad2(get("infect_target") + 1) + "  " + byKey.infect_target.options[get("infect_target")];
      sel.classList.toggle("captured", capt);
    };
    reg("infect_target", showStrain); reg("strain_source", showStrain);
    placed.add("capture");                                    // in the strain menu
    top.append(prev, sel, next);
    const mid = h("div", "inf-mid");
    const dish = h("div", "dish"); const cv = h("canvas"); cv.width = 360; cv.height = 360; cv.setAttribute("aria-hidden", "true"); dish.append(cv);
    const right = h("div", "inf-right");
    const ik = makeKnob("infect", "infect"); ik.querySelector(".nm").textContent = "Infect";
    const mrow = h("div", "mut-row");
    const mb = h("button", "mutate"); mb.type = "button"; mb.setAttribute("aria-label", "Mutate: randomly evolve the patch");
    mb.innerHTML = `<svg viewBox="0 0 40 40" aria-hidden="true"><circle cx="20" cy="20" r="3.5"/><path d="M20 16.5C14 14 13 6 20 4c7 2 6 10 0 12.5zM23 22.5c5-4 13-1 14 6-5 5-12 2-14-6zM17 22.5c-5-4-13-1-14 6 5 5 12 2 14-6z"/></svg><span class="mt">Mutate</span><span class="mc" aria-live="polite"></span>`;
    mrow.append(mb, makeKnob("mutate_depth", "sm"));
    const note = h("div", "note", "Your saved values never move.<br>Rings mark what you hear.");
    right.append(ik, mrow, note);
    mid.append(dish, right); b.append(top, mid); s.append(b);
    placed.add("mutate");
    // momentary button: press = trigger
    let down = false;
    const press = () => { if (down) return; down = true; mb.classList.add("down"); startMutate();
      bridge.trigger("mutate").then(keys => { if (keys) { mutKeys = new Set(keys); keys.forEach(flash); } }); };
    const release = () => { down = false; mb.classList.remove("down"); };
    mb.addEventListener("pointerdown", e => { if (e.button === 0) { press(); e.preventDefault(); mb.focus(); } });
    window.addEventListener("pointerup", release); mb.addEventListener("pointercancel", release);
    mb.addEventListener("keydown", e => { if ((e.key === " " || e.key === "Enter") && !e.repeat) { e.preventDefault(); press(); } });
    mb.addEventListener("keyup", e => { if (e.key === " " || e.key === "Enter") release(); });
    mb.dataset.key = "mutate";
    colony(cv);
    return s;
  }
  S.infection = infection();

  /* Strain menu: the bank, the captured sound, and (plugin) your own presets */
  function openStrainMenu(anchor) {
    const list = bridge.presets ? bridge.presets.list() : Promise.resolve({ names: [] });
    list.then(r => {
      const capt = capturedActive(), opts = byKey.infect_target.options;
      const bank = opts.map((o, i) => ({ label: pad2(i + 1) + "  " + o, on: !capt && i === get("infect_target"),
        pick: () => { if (get("strain_source")) setValue("strain_source", 0); setValue("infect_target", i); } }));
      const captured = [];
      if (bridge.captured || bridge.kind === "schwung")
        captured.push({ label: capturedLabel(), on: capt, pick: () => setValue("strain_source", 1) });
      captured.push({ label: "Capture this sound", pick: () => bridge.trigger("capture").then(() => { notice("Strain", "Captured"); }) });
      const mine = (r.names || []).map(nm => ({ label: nm, pick: () => bridge.presets.asStrain(nm) }));
      openGroups(anchor, [
        { title: "Strain bank", cols: bank.length > 30 ? 4 : 3, items: bank },
        { title: "Your sound", items: captured },
        { title: "My presets", cols: mine.length > 12 ? 2 : 1, items: mine },
      ]);
    });
  }

  /* Header. The logo is the app icon's "small" drawing (plugin/icons/svg/windows-small.svg,
     the size class for 17-40 px), copied unchanged apart from its size attributes. */
  function header() {
    const hd = h("header", "top");
    hd.innerHTML = `<div class="logo"><svg viewBox="0 0 1024 1024" aria-hidden="true"><g transform="translate(512 512) scale(1.02) translate(-512 -512)"><path d="M512.0 262.0L512.0 122.0" fill="none" stroke="#e8582a" stroke-width="88" stroke-linecap="round" stroke-linejoin="round" /><circle cx="512.0" cy="107.0" r="74.0" fill="#e8582a" /><path d="M728.5 387.0L849.7 317.0" fill="none" stroke="#e8582a" stroke-width="88" stroke-linecap="round" stroke-linejoin="round" /><circle cx="862.7" cy="309.5" r="74.0" fill="#e8582a" /><path d="M728.5 637.0L849.7 707.0" fill="none" stroke="#e8582a" stroke-width="88" stroke-linecap="round" stroke-linejoin="round" /><circle cx="862.7" cy="714.5" r="74.0" fill="#e8582a" /><path d="M512.0 762.0L512.0 902.0" fill="none" stroke="#e8582a" stroke-width="88" stroke-linecap="round" stroke-linejoin="round" /><circle cx="512.0" cy="917.0" r="74.0" fill="#e8582a" /><path d="M295.5 637.0L174.3 707.0" fill="none" stroke="#e8582a" stroke-width="88" stroke-linecap="round" stroke-linejoin="round" /><circle cx="161.3" cy="714.5" r="74.0" fill="#e8582a" /><path d="M295.5 387.0L174.3 317.0" fill="none" stroke="#e8582a" stroke-width="88" stroke-linecap="round" stroke-linejoin="round" /><circle cx="161.3" cy="309.5" r="74.0" fill="#e8582a" /><circle cx="512.0" cy="512.0" r="290.0" fill="#e8582a" /><circle cx="512.0" cy="512.0" r="232" fill="#efe7d0" /><path d="M381.2 642.8A185 185 0 0 1 642.8 381.2" fill="none" stroke="#1b1c17" stroke-width="76" stroke-linecap="round" stroke-linejoin="round" /><path d="M512.0 512.0L618.1 405.9" fill="none" stroke="#1b1c17" stroke-width="80" stroke-linecap="round" stroke-linejoin="round" /></g></svg>
      <div><div class="wm">PATHOGEN</div><div class="tag">analog contagion</div></div></div>
      <div class="pbrowse" data-key="preset"><span class="cap">Strain bank</span><button class="step" id="p-prev" type="button" aria-label="Previous preset">◀</button><button class="pname" id="p-name" type="button" aria-haspopup="listbox" aria-label="Preset"><span class="pn"></span><span class="chev" aria-hidden="true">▾</span></button><button class="step" id="p-next" type="button" aria-label="Next preset">▶</button></div>
      <div class="lcd idle" id="readout" role="status" aria-live="off"><div class="ro-l"><div id="ro-sec"></div><div id="ro-heard"></div></div><div id="ro-val"></div></div>
      <div class="scope" role="img" aria-label="Output scope"><canvas></canvas><div class="vc"><b>0</b><span>/ 16</span><i>voices</i></div></div>`;
    return hd;
  }
  const hd = header();

  /* ---------------------------------------------------------------- live scope + voice count */
  (function scope() {
    const box = $(".scope", hd), cv = $("canvas", box), vb = $(".vc b", box), vm = $(".vc span", box);
    const g = cv.getContext("2d");
    let frame = null, drawn = true, lastVoices = -1;
    bridge.onScope(f => {
      frame = f; drawn = false;
      // The count is cheap text, so it updates even while the page is not being painted.
      if (f.v !== lastVoices) {
        lastVoices = f.v;
        vb.textContent = f.v; vm.textContent = "/ " + f.max;
        box.setAttribute("aria-label", "Output scope, " + f.v + " of " + f.max + " voices sounding");
        box.classList.toggle("live", f.v > 0);
      }
    });
    const css = name => getComputedStyle(document.documentElement).getPropertyValue(name).trim();
    function draw() {
      if (!drawn && frame) {
        drawn = true;
        const r = cv.getBoundingClientRect(), dpr = (window.devicePixelRatio || 1);
        const W = Math.max(1, Math.round(r.width * dpr)), H = Math.max(1, Math.round(r.height * dpr));
        if (cv.width !== W || cv.height !== H) { cv.width = W; cv.height = H; }
        g.clearRect(0, 0, W, H);
        g.strokeStyle = css("--d-grid"); g.lineWidth = dpr;
        g.beginPath(); g.moveTo(0, H / 2); g.lineTo(W, H / 2); g.stroke();
        const w = frame.w || [];
        g.strokeStyle = css("--d-host"); g.lineWidth = 1.4 * dpr; g.lineJoin = "round";
        g.beginPath();
        w.forEach((y, i) => { const px = i / (w.length - 1) * W, py = H / 2 - Math.max(-1, Math.min(1, y)) * (H / 2 - dpr); i ? g.lineTo(px, py) : g.moveTo(px, py); });
        g.stroke();
      }
      requestAnimationFrame(draw);
    }
    requestAnimationFrame(draw);
  })();
  /* Preset browser: the factory bank, then your own presets (plugin and mock) */
  const nPresets = byKey.preset.max + 1;
  let userNames = [];
  const listUser = () => (bridge.presets ? bridge.presets.list().then(r => { userNames = r.names || []; return userNames; }) : Promise.resolve([]));
  function loadFactory(i) {                                  // also reloads the current one after edits
    if (i === get("preset") && !bridge.userPreset) return;
    bridge.set("preset", i); bridge.values.preset = i; refresh("preset");
  }
  function loadUser(name) { return bridge.presets.load(name).then(ok => { if (!ok) { notice("Could not load", name); listUser(); } }); }
  function stepPreset(d) {
    listUser().then(names => {
      const total = nPresets + names.length, ui = names.indexOf(bridge.userPreset);
      const at = bridge.userPreset && ui >= 0 ? nPresets + ui : get("preset"), to = (at + total + d) % total;
      if (to < nPresets) loadFactory(to); else loadUser(names[to - nPresets]);
    });
  }
  function saveAs(anchor) {
    let replace = false;
    openDialog(anchor, { title: "Save preset as", value: bridge.userPreset || "", okLabel: "Save", ok: (name, dlg) => {
      return bridge.presets.save(name, replace).then(r => {
        if (r && r.exists) { replace = true; dlg.msg("“" + r.name + "” exists. Replace it?"); dlg.label("Replace"); return false; }
        if (!r || r.error) { dlg.msg((r && r.error) || "Could not save."); return false; }
        notice("Saved", r.name); listUser(); return true;
      });
    } });
    // Typing a different name asks again before replacing.
    const inp = $(".dlg .dlg-in"); if (inp) inp.addEventListener("input", () => { replace = false; });
  }
  function save(anchor) {
    if (!bridge.userPreset) { saveAs(anchor); return; }
    bridge.presets.save(bridge.userPreset, true).then(r => notice(r && r.ok ? "Saved" : "Could not save", (r && r.name) || bridge.userPreset));
  }
  function remove(anchor) {
    const name = bridge.userPreset;
    openDialog(anchor, { title: "Delete “" + name + "”?", okLabel: "Delete", ok: () =>
      bridge.presets.remove(name).then(ok => { notice(ok ? "Deleted" : "Could not delete", name); listUser(); return true; }) });
  }
  function openPresetMenu(anchor) {
    listUser().then(names => {
      const user = bridge.userPreset;
      const groups = [{ title: "Factory", cols: nPresets > 30 ? 4 : 3, items: byKey.infect_target.options.map((o, i) => ({ label: pad2(i + 1) + "  " + o, on: !user && i === get("preset"), pick: () => loadFactory(i) })) }];
      if (!bridge.presets) { openGroups(anchor, groups); return; }
      groups.push({ title: "My presets", cols: names.length > 12 ? 3 : names.length > 6 ? 2 : 1, empty: "None yet: Save keeps this sound here.",
        items: names.map(nm => ({ label: nm, on: nm === user, pick: () => loadUser(nm) })) });
      openGroups(anchor, groups, [
        { label: user ? "Save" : "Save…", pick: () => save(anchor) },
        { label: "Save as…", pick: () => saveAs(anchor), disabled: !user },
        { label: "Delete", pick: () => remove(anchor), disabled: !user },
        { label: "Show folder", pick: () => bridge.presets.showFolder() },
      ]);
    });
  }
  $("#p-prev", hd).onclick = () => stepPreset(-1);
  $("#p-next", hd).onclick = () => stepPreset(1);
  $("#p-name", hd).onclick = e => openPresetMenu(e.currentTarget);
  function showPreset() {
    const user = bridge.userPreset;
    $(".pn", hd).textContent = user ? "My  " + user : pad2(get("preset") + 1) + "  " + byKey.infect_target.options[get("preset")];
    $("#p-name", hd).classList.toggle("user", !!user);
  }
  reg("preset", showPreset);
  bridge.onMeta(what => {
    if (what === "userPreset") { showPreset(); listUser(); }
    (widgets.strain_source || []).forEach(f => f());
    refreshAllKnobs(); drawColony(); if (!hoverKey) readoutIdle(true);
  });

  /* Assemble the page */
  const stage = $("#stage"); stage.innerHTML = "";
  const panel = h("main", "panel");
  const mk = (cls, ...c) => { const d = h("div", cls); d.append(...c); return d; };
  panel.append(
    mk("prow r1", S.osc1, S.osc2, S.mixer, S.filter1),
    mk("mid", mk("left", mk("prow r2", S.filter2, S.fenv, S.aenv), mk("prow r3", S.lfo1, S.lfo2, S.matrix)), S.infection),
    mk("prow r4", S.arp, S.fx, S.global));
  stage.append(h("div", "mold"), hd, panel);

  /* anything the layout forgot goes to a "More" panel rather than being unreachable */
  const missing = bridge.params.filter(p => !placed.has(p.key));
  if (missing.length) {
    console.warn("[pathogen-ui] parameters not placed in LAYOUT:", missing.map(p => p.key));
    const more = section({ id: "more", title: "More", items: [ROW(...missing.map(p => (p.type === "enum" ? (p.options.length <= 6 ? SEG(p.key, { cap: p.short_name }) : SEL(p.key, { cap: p.short_name })) : K(p.key, "sm"))))] });
    panel.append(more);
  }

  /* ---------------------------------------------------------------- refresh */
  let vizQueued = false;
  function queueViz() { if (vizQueued) return; vizQueued = true; requestAnimationFrame(() => { vizQueued = false; vizzes.forEach(z => { if (z.dirty) { z.dirty = false; z.draw(); } }); }); }
  function refresh(key) {
    (widgets[key] || []).forEach(f => f());
    vizzes.forEach(z => { if (z.deps.has(key)) z.dirty = true; }); queueViz();
    if (key === "filter_route" || key === "lfo_sync" || key === "lfo2_sync") applyDisabled();
    if (/^(mod\d_(src|dst|amt)|lfo_cutoff|lfo_pw)$/.test(key)) refreshAllKnobs();
    if (key === "infect" || key === "infect_target" || key === "strain_source") { refreshAllKnobs(); stage.style.setProperty("--infect", infectAmt().toFixed(3)); drawColony(); }
    if (key === hoverKey) readout(key); else if (!hoverKey) readoutIdle();
  }
  function applyDisabled() {                                // Filter 2 controls do nothing when routing is Off; balance only matters for Par/Split
    const r = get("filter_route");
    const set = (k, off) => document.querySelectorAll(`.ctl[data-key="${k}"]`).forEach(e => { e.classList.toggle("disabled", off); e.querySelectorAll("button,[tabindex]").forEach(b => (b.tabIndex = off ? -1 : b.tabIndex)); });
    ["cutoff2", "resonance2", "filter2_mode"].forEach(k => set(k, r === 0)); set("filter_bal", r < 2);
    // Beat sync: the Division sets the rate, so the Rate knob does nothing (and vice versa).
    [["lfo_sync", "lfo_rate", "lfo_div"], ["lfo2_sync", "lfo2_rate", "lfo2_div"]].forEach(([s, rate, div]) => {
      const beat = get(s) === 2; set(rate, beat); set(div, !beat);
    });
  }
  function refreshAllKnobs() { Object.keys(widgets).forEach(k => { if ((byKey[k] && byKey[k].morphs) || /mod\d_amt|lfo/.test(k)) widgets[k].forEach(f => f()); }); if (hoverKey) readout(hoverKey); }
  function refreshAll() { Object.keys(widgets).forEach(k => widgets[k].forEach(f => f())); vizzes.forEach(z => z.draw()); stage.style.setProperty("--infect", infectAmt().toFixed(3)); drawColony(); applyDisabled(); readoutIdle(true); }

  /* ---------------------------------------------------------------- mutate: "what changed" */
  let mutUntil = 0, mutKeys = new Set(), mutTimer = 0;
  // Hosts that report what Mutate changed get an exact flash (see press above); otherwise
  // whatever changes within 0.9 s of the press is taken to be the mutation.
  function startMutate() { mutUntil = bridge.reportsMutations ? 0 : performance.now() + 900; mutKeys = new Set(); stage.classList.add("mutating"); clearTimeout(mutTimer); mutTimer = setTimeout(endMutate, 1000); }
  function endMutate() {
    stage.classList.remove("mutating");
    const mc = $(".mutate .mc"); if (mc) mc.textContent = mutKeys.size ? mutKeys.size + " changed" : "no change";
    setTimeout(() => { const c = $(".mutate .mc"); if (c) c.textContent = ""; }, 4000);
  }
  function flash(key) {
    document.querySelectorAll(`[data-key="${key}"]`).forEach(e => { e.classList.remove("flash"); void e.offsetWidth; e.classList.add("flash"); setTimeout(() => e.classList.remove("flash"), 950); });
  }
  bridge.onChange((key, v, origin) => {
    if (origin !== "ui") {
      if (key === "preset" || key === "infect_target") { /* fallthrough */ }
      if (performance.now() < mutUntil && key !== "mutate") { mutKeys.add(key); flash(key); }
    }
    if (origin === "preset") { widgets[key] && widgets[key].forEach(f => f()); vizzes.forEach(z => { if (z.deps.has(key)) z.dirty = true; }); queueViz(); return; }
    refresh(key);
  });
  if (bridge.ready) bridge.ready.then(refreshAll);
  bridge.onChange((k, v, o) => { if (o === "ui" && k === "preset") setTimeout(refreshAll, 0); });

  /* ---------------------------------------------------------------- colony (Infect visual) */
  const css = n => getComputedStyle(document.documentElement).getPropertyValue(n).trim();
  function colony(cv) {
    colCv = cv; cx2 = cv.getContext("2d");
    const r = (() => { let s = 7; return () => (s = (s * 16807) % 2147483647) / 2147483647; })();
    cells = [];
    for (let i = 0; i < 150; i++) {
      const a = i * 2.39996, d = Math.sqrt((i + .5) / 150) * 0.86;
      cells.push({ x: .5 + Math.cos(a) * d * .5 + (r() - .5) * .03, y: .5 + Math.sin(a) * d * .5 + (r() - .5) * .03, r: .018 + r() * .02, ph: r() * 6.28, jit: r() });
    }
  }
  function drawColony(t) {
    if (!cx2) return; const W = colCv.width, c = cx2;
    const host = css("--host"), spore = css("--spore"), I = infectAmt(), seed = get("infect_target");
    const ox = .5 + .5 * Math.cos(seed * 2.4), oy = .5 + .5 * Math.sin(seed * 2.4);        // where the strain enters the dish
    let maxd = 0; cells.forEach(k => { k.d = Math.hypot(k.x - ox, k.y - oy); maxd = Math.max(maxd, k.d); });
    c.clearRect(0, 0, W, W);
    c.save(); c.beginPath(); c.arc(W / 2, W / 2, W / 2 - 3, 0, 6.2832); c.clip();
    const g = c.createRadialGradient(W * .4, W * .38, 10, W / 2, W / 2, W / 2); g.addColorStop(0, css("--dish-0")); g.addColorStop(1, css("--dish-1")); c.fillStyle = g; c.fillRect(0, 0, W, W);
    const front = I * (maxd + .12);
    cells.forEach(k => {
      const sick = k.d + k.jit * .1 < front, wob = reduceMotion ? 0 : Math.sin((t || 0) / 700 + k.ph) * .004;
      const x = (k.x + wob) * W, y = (k.y + wob) * W, rr = k.r * W * (sick ? 1.08 : 1);
      c.beginPath(); c.arc(x, y, rr, 0, 6.2832);
      c.fillStyle = sick ? spore + "cc" : host + "55"; c.fill();
      c.lineWidth = 2; c.strokeStyle = sick ? spore : host; c.stroke();
      c.beginPath(); c.arc(x, y, rr * (sick ? .22 : .35), 0, 6.2832); c.fillStyle = sick ? "#fff" : host; c.globalAlpha = .75; c.fill(); c.globalAlpha = 1;
      if (sick) { c.beginPath(); c.moveTo(x - rr * .9, y - rr * .9); c.lineTo(x + rr * .9, y + rr * .9); c.moveTo(x + rr * .9, y - rr * .9); c.lineTo(x - rr * .9, y + rr * .9); c.lineWidth = 1.5; c.strokeStyle = "#1a0620"; c.stroke(); }   // infected cells are also marked by a cross, not colour alone
    });
    c.restore();
    c.lineWidth = 5; c.strokeStyle = css("--line-hi"); c.beginPath(); c.arc(W / 2, W / 2, W / 2 - 3, 0, 6.2832); c.stroke();
    c.lineWidth = 3; c.strokeStyle = "rgba(255,255,255,.18)"; c.beginPath(); c.arc(W / 2, W / 2, W / 2 - 14, 3.5, 4.5); c.stroke();
  }
  if (!reduceMotion) { const loop = t => { if (document.visibilityState === "visible" && (infectAmt() > 0 || !loop.s)) { loop.s = 1; drawColony(t); } setTimeout(() => requestAnimationFrame(loop), 90); }; requestAnimationFrame(loop); }

  /* ---------------------------------------------------------------- layout mode + scaling */
  function fit() {
    const q = new URLSearchParams(location.search).get("layout");
    layoutMode = q === "stacked" || q === "plugin" ? q : (bridge.kind === "schwung" || innerWidth < 760) ? "stacked" : "plugin";
    document.body.classList.toggle("stacked", layoutMode === "stacked");
    if (layoutMode === "stacked") { scale = 1; stage.style.transform = ""; return; }
    scale = Math.min(innerWidth / 1200, innerHeight / 720);
    stage.style.transform = `translate(${(innerWidth - 1200 * scale) / 2}px,${(innerHeight - 720 * scale) / 2}px) scale(${scale})`;
  }
  addEventListener("resize", () => { closeMenu(); fit(); });
  fit(); refreshAll();
  window.PathogenUI = { refreshAll, setValue, placed, missing: missing.map(p => p.key) };
})();
