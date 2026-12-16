// SPDX-License-Identifier: MIT
/* Parameter bridge.  The UI only ever talks to `window.bridge`:

     bridge.params                      -> parameter list (from parameters.json)
     bridge.get(key)                    -> current integer (enums: 0-based option index)
     bridge.set(key, intValue)          -> user edit (UI -> host)
     bridge.begin(key) / bridge.end(key) -> wrap a drag, so the host sees one gesture
     bridge.onChange((key, value, origin) => ...)   host/automation/preset change (host -> UI)
     bridge.trigger("mutate")           -> momentary action; returns a Promise of the keys it
                                           changed where the host can tell (bridge.reportsMutations)
     bridge.getStrain(index)            -> {key: int} values of factory strain `index`
     bridge.onScope(({w, v, max}) => ...) -> live output: w = 256 samples (-1..1), v = voices
                                           sounding, max = polyphony (plugin only; a demo wave
                                           in the mock; never on the Move)
     bridge.ready                       -> Promise, resolved once the host has sent its values
     bridge.kind                        -> "mock" | "juce" | "schwung"

   Three implementations; pickBridge() chooses at load time.  Strain values are
   static factory data, generated into parameters.json from the engine. */
(function () {
  const P = window.PATHOGEN_PARAMS;
  const params = P.parameters;
  const byKey = Object.fromEntries(params.map(p => [p.key, p]));
  const isEnum = p => p.type === "enum";
  const minOf = p => (isEnum(p) ? 0 : p.min);
  const maxOf = p => (isEnum(p) ? p.options.length - 1 : p.max);
  const defOf = p => (p.default !== undefined ? p.default : minOf(p));
  const clamp = (v, p) => Math.max(minOf(p), Math.min(maxOf(p), Math.round(v)));
  const strain = idx => (P.strains[idx] ? P.strains[idx].values : null);

  function base(kind) {
    const values = {};
    params.forEach(p => { values[p.key] = defOf(p); });
    const listeners = [];
    return {
      kind, params, byKey, values, listeners, reportsMutations: false,
      ready: Promise.resolve(),
      get: k => values[k],
      getStrain: strain,
      begin() {}, end() {},
      onScope() {},
      onChange(cb) { listeners.push(cb); },
      emit(k, v, origin) { values[k] = v; listeners.forEach(cb => cb(k, v, origin)); },
    };
  }

  /* ===================== mock bridge (standalone browser) ===================== */
  function makeMock() {
    const b = base("mock");
    const rng = seed => { let s = seed >>> 0 || 1; return () => { s ^= s << 13; s >>>= 0; s ^= s >>> 17; s ^= s << 5; s >>>= 0; return s / 4294967296; }; };
    b.loadPreset = function (idx) {
      const s = strain(idx); if (!s) return;
      Object.keys(s).forEach(k => { if (k !== "preset" && byKey[k]) b.emit(k, s[k], "preset"); });
    };
    b.set = function (key, v) {
      const p = byKey[key]; if (!p) return;
      v = clamp(v, p);
      if (v === b.values[key]) return;
      b.values[key] = v;
      if (key === "preset") b.loadPreset(v);
      b.listeners.forEach(cb => cb(key, v, "ui"));
    };
    // A rough stand-in for the engine's mutation (core/src/Mutate.cpp), for previews only.
    b.reportsMutations = true;
    b.trigger = function (name) {
      if (name !== "mutate") return Promise.resolve(null);
      const depth = b.values.mutate_depth / 127;
      const r = rng(Date.now());
      const changed = [];
      params.forEach(p => {
        if (!p.morphs || /^(volume|glide|chorus_|delay_|arp_)/.test(p.key)) return;
        if (r() > 0.18 + 0.5 * depth) return;
        const lo = minOf(p), hi = maxOf(p);
        const v = clamp(isEnum(p) ? Math.floor(r() * (hi + 1)) : b.values[p.key] + (r() * 2 - 1) * (hi - lo) * 0.3 * depth, p);
        if (v !== b.values[p.key]) { b.emit(p.key, v, "mutate"); changed.push(p.key); }
      });
      return Promise.resolve(changed);
    };
    // Demo scope for designing without a host: a wave shaped by osc 1, drifting slightly.
    b.onScope = cb => {
      let t = 0;
      setInterval(() => {
        t += 1;
        const shape = b.values.osc1_shape / 127, w = [];
        for (let i = 0; i < 256; i++) {
          const ph = (i / 256 * 2.5 + t * 0.002) % 1;
          const sine = Math.sin(2 * Math.PI * ph), saw = 2 * ph - 1, pulse = ph < 0.5 ? 1 : -1;
          const x = shape < 0.5 ? sine + (saw - sine) * shape * 2 : saw + (pulse - saw) * (shape - 0.5) * 2;
          w.push(0.6 * x);
        }
        cb({ w, v: 3, max: 16 });
      }, 66);
    };
    b.loadPreset(0);
    return b;
  }

  /* ===================== JUCE adapter (plugin WebBrowserComponent) =====================
     window.Juce is JUCE's frontend module (@juce-framework/webview), imported by index.html.
     C++ side (plugin/PluginEditor.cpp): one WebSliderRelay per integer parameter and one
     WebComboBoxRelay per enum, named by key; native functions "mutate" and "setPreset";
     event "preset" when the program changes. */
  function makeJuce() {
    const b = base("juce");
    const J = window.Juce;
    const states = {};
    params.forEach(p => {
      if (p.key === "mutate" || p.key === "preset") return;
      const st = isEnum(p) ? J.getComboBoxState(p.key) : J.getSliderState(p.key);
      states[p.key] = st;
      const read = () => (isEnum(p) ? st.getChoiceIndex() : Math.round(st.getScaledValue()));
      const onValue = () => { const v = clamp(read(), p); if (v !== b.values[p.key]) b.emit(p.key, v, "host"); };
      st.valueChangedEvent.addListener(onValue);
      if (isEnum(p)) st.propertiesChangedEvent.addListener(onValue);   // choices arrive with properties
    });
    const gesture = new Set();
    b.begin = key => { const st = states[key]; if (st && st.sliderDragStarted && !gesture.has(key)) { gesture.add(key); st.sliderDragStarted(); } };
    b.end = key => { const st = states[key]; if (st && gesture.delete(key)) st.sliderDragEnded(); };
    b.set = (key, v) => {
      const p = byKey[key]; v = clamp(v, p); b.values[key] = v;
      if (key === "preset") { setPreset(v); return; }
      const st = states[key]; if (!st) return;
      if (isEnum(p)) { st.setChoiceIndex(v); return; }
      const one = !gesture.has(key);                    // a click or wheel step outside a drag
      if (one) st.sliderDragStarted();
      st.setNormalisedValue((v - minOf(p)) / (maxOf(p) - minOf(p)));
      if (one) st.sliderDragEnded();
    };
    const mutate = J.getNativeFunction("mutate");
    const setPreset = J.getNativeFunction("setPreset");
    b.reportsMutations = true;
    b.trigger = name => (name === "mutate" ? mutate().then(keys => (Array.isArray(keys) ? keys : null)) : Promise.resolve(null));
    window.__JUCE__.backend.addEventListener("preset", idx => b.emit("preset", Number(idx), "host"));
    b.onScope = cb => window.__JUCE__.backend.addEventListener("scope", frame => cb(frame));
    const getPreset = J.getNativeFunction("getPreset");
    b.ready = getPreset().then(idx => b.emit("preset", Number(idx), "host"));
    return b;
  }

  /* ===================== Schwung adapter (Move remote UI, web_ui.html) =====================
     schwungRemote (Schwung's /static/schwung-remote-api.js) delivers {"synth:key": "value"}
     objects; values are strings. */
  function makeSchwung() {
    const b = base("schwung");
    const R = window.schwungRemote;
    const prefix = (R.component || "synth") + ":";
    const parse = (p, raw) => {
      const n = Number(raw);
      if (raw !== "" && Number.isFinite(n)) return clamp(n, p);
      if (!isEnum(p)) return null;
      const s = String(raw).toLowerCase();                       // an enum reported by name
      const find = list => (list ? list.findIndex(o => o.toLowerCase() === s) : -1);
      const i = find(p.options) >= 0 ? find(p.options) : find(p.long_options);
      return i >= 0 ? i : null;
    };
    let seeded;
    b.ready = new Promise(res => { seeded = res; });
    R.onParamChange(update => {
      Object.keys(update || {}).forEach(k => {
        if (!k.startsWith(prefix)) return;
        const key = k.slice(prefix.length), p = byKey[key];
        if (!p || key === "mutate") return;
        const v = parse(p, update[k]);
        if (v !== null && v !== b.values[key]) b.emit(key, v, "host");
      });
      seeded();
    });
    // Preset loads and mutations rewrite many values inside the module, but Schwung only
    // announces the key that was written: ask it to resend everything.
    let refetch = 0;
    const refetchSoon = () => { clearTimeout(refetch); refetch = setTimeout(() => R.resubscribe && R.resubscribe(), 120); };
    b.set = (key, v) => {
      const p = byKey[key]; if (!p) return;
      v = clamp(v, p); b.values[key] = v;
      R.setParam(prefix + key, String(v));
      if (key === "preset") refetchSoon();
    };
    // Schwung cannot report what changed: the page flashes what arrives just after the press.
    b.trigger = name => {
      if (name === "mutate") { R.setParam(prefix + "mutate", "Go!"); refetchSoon(); }
      return Promise.resolve(null);
    };
    return b;
  }

  window.pickBridge = function () {
    if (window.schwungRemote) return makeSchwung();
    if (window.Juce && window.__JUCE__) return makeJuce();
    return makeMock();
  };
  window.PathogenMeta = { byKey, isEnum, minOf, maxOf, defOf, clamp };
})();
