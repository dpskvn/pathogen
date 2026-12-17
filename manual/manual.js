// SPDX-License-Identifier: MIT
// Fills the manual's generated tables (Move knob pages, parameter reference) from plugin/ui/parameters.js,
// so they always match the parameter table in core/include/pathogen/Params.h.
(function () {
    const P = window.PATHOGEN_PARAMS;
    const byKey = Object.fromEntries(P.parameters.map(p => [p.key, p]));

    // What each value means, for players (the generated "display" strings are formulas).
    const MEANS = {
        osc1_shape: "0 sine, 32 triangle, 64 saw, 127 pulse, morphing in between",
        osc1_pw: "Pulse width, 50 % (square) to 98 %",
        osc1_semi: "Semitones",
        osc1_wave: "Classic: the sine-to-pulse morph. Any other: a spectral wave, which Shape 0–64 morphs into saw",
        osc2_shape: "0 sine, 32 triangle, 64 saw, 127 pulse, morphing in between",
        osc2_pw: "Pulse width, 50 % (square) to 98 %",
        osc2_semi: "Semitones",
        osc2_wave: "Classic: the sine-to-pulse morph. Any other: a spectral wave, which Shape 0–64 morphs into saw",
        osc2_detune: "0 to 100 cents sharp (curved: fine at the bottom)",
        osc2_fm: "Osc 1 modulates osc 2’s frequency (FM index 0 to 3)",
        osc2_sync: "Hard-syncs osc 2 to osc 1",
        osc_balance: "−64 osc 1 only, 0 both, +63 osc 2 only",
        sub_level: "Sub oscillator, one octave below osc 1",
        sub_shape: "Square or triangle",
        noise_level: "White noise",
        drive: "Soft saturation before the filters",
        cutoff: "About 10 Hz to 20 kHz (64 ≈ 450 Hz, 96 ≈ 3 kHz)",
        resonance: "Up to self-oscillating ring",
        filter_mode: "24 dB lowpass, 12 dB lowpass, bandpass, highpass",
        filter_env: "Up to ±6 octaves of filter envelope",
        key_track: "−100 % to +100 % (32 = 50 %)",
        vel_filter: "Up to ±3 octaves from velocity",
        filter_route: "Off, serial, parallel, split (osc 1 → F1, osc 2 → F2)",
        cutoff2: "Filter 2’s cutoff relative to filter 1, ±4 octaves",
        resonance2: "Filter 2’s resonance",
        filter2_mode: "Lowpass, highpass, bandpass, notch (12 dB)",
        filter_bal: "Filter 1 ↔ filter 2, in Par and Split",
        fenv_attack: "0.5 ms to 10 s (64 ≈ 75 ms, 100 ≈ 1.2 s)",
        fenv_decay: "0.5 ms to 10 s",
        fenv_sustain: "Level while the note is held",
        fenv_release: "0.5 ms to 10 s, after the note ends",
        aenv_attack: "0.5 ms to 10 s (64 ≈ 75 ms, 100 ≈ 1.2 s)",
        aenv_decay: "0.5 ms to 10 s",
        aenv_sustain: "Level while the note is held",
        aenv_release: "0.5 ms to 10 s, after the note ends",
        vel_amp: "How much velocity sets the level",
        lfo_rate: "0.02 to 40 Hz (Free and Key sync)",
        lfo_shape: "Sine, triangle, saw, square, sample and hold",
        lfo_sync: "Free running, restart per note, or locked to the beat",
        lfo_div: "Cycle length in Beat sync",
        lfo_pitch: "Vibrato, up to ±12 semitones (curved)",
        lfo_cutoff: "Up to ±4 octaves",
        lfo_pw: "Pulse width modulation, up to 45 %",
        lfo2_rate: "0.02 to 40 Hz (Free and Key sync)",
        lfo2_shape: "Sine, triangle, saw, square, sample and hold",
        lfo2_sync: "Free running, restart per note, or locked to the beat",
        lfo2_div: "Cycle length in Beat sync",
        mod1_src: "See the mod matrix chapter", mod2_src: "See the mod matrix chapter", mod3_src: "See the mod matrix chapter",
        mod1_dst: "See the mod matrix chapter", mod2_dst: "See the mod matrix chapter", mod3_dst: "See the mod matrix chapter",
        mod1_amt: "Bipolar: negative inverts the source", mod2_amt: "Bipolar: negative inverts the source",
        mod3_amt: "Bipolar: negative inverts the source",
        arp_mode: "Off, up, down, up and down, random, as played",
        arp_rate: "Step length",
        arp_oct: "Octave range",
        arp_gate: "Note length, 5 to 100 % of a step",
        arp_swing: "50 % (straight) to 75 % (heavy shuffle)",
        arp_hold: "Latches the chord",
        chorus_mix: "0 is off",
        chorus_rate: "0.05 to 5 Hz",
        chorus_depth: "Sweep depth",
        delay_mix: "0 is off",
        delay_time: "Synced to the tempo",
        delay_fb: "Repeats, up to 95 % feedback",
        delay_tone: "Darkens the repeats (low-pass from 18 kHz down to 500 Hz)",
        infect_target: "The factory preset to blend toward",
        strain_source: "The strain bank, or a captured sound",
        infect: "0 your sound, 127 the strain",
        mutate_depth: "How far Mutate moves the sound",
        capture: "Trigger: makes the current sound the strain",
        mutate: "Trigger: nudges the sound at random",
        voice_mode: "Polyphonic, mono, legato",
        unison: "Voices per note",
        uni_detune: "Up to 0.6 semitones of spread",
        glide: "0 off, then 3 ms to 3 s",
        bend_range: "Semitones",
        pan_spread: "Stereo spread of notes and unison voices",
        volume: "Overall level (127 = −6 dB, 100 ≈ −10 dB)",
    };
    const SECTIONS = ["Osc 1", "Osc 2", "Mixer", "Filter", "Filter 2", "Filter Env", "Amp Env", "LFO 1", "LFO 2",
        "Mod Matrix", "Arpeggiator", "Effects", "Infection", "Global"];
    const esc = s => String(s).replace(/&/g, "&amp;").replace(/</g, "&lt;");
    const minus = n => (n < 0 ? "−" + -n : String(n));
    const chip = p => `<span class="chip">${esc(p.short_name || p.name)}</span>`;

    function range(p) {
        if (p.options) {
            const o = p.options;
            if (p.key === "infect_target") return `${o.length} presets`;
            return o.length > 6 ? `${esc(o[0])} … ${esc(o[o.length - 1])} <span class="alt">(${o.length})</span>` : o.map(esc).join(" · ");
        }
        return `${minus(p.min)} … ${minus(p.max)}`;
    }
    function def(p) {
        if (p.default === undefined || p.default === null) return "–";
        return p.options ? esc(p.options[p.default]) : minus(p.default);
    }

    // Parameter reference, one table per section.
    const out = document.getElementById("param-tables");
    for (const sec of SECTIONS) {
        const rows = P.parameters.filter(p => p.section === sec && p.key !== "preset");
        if (!rows.length) continue;
        const h = document.createElement("h4");
        h.textContent = sec;
        out.appendChild(h);
        const t = document.createElement("table");
        t.innerHTML = `<thead><tr><th>Control</th><th>Range</th><th>Default</th><th>Meaning</th></tr></thead><tbody>` +
            rows.map(p => `<tr><td class="k">${esc(p.name)} ${chip(p)}</td><td class="d">${range(p)}</td><td class="d">${def(p)}</td><td>${esc(MEANS[p.key] || "")}</td></tr>`).join("") +
            "</tbody>";
        out.appendChild(t);
    }

    // Move knob pages.
    const tb = document.getElementById("move-pages");
    tb.innerHTML = P.move_pages.map(pg => {
        const knobs = pg.knobs.filter(Boolean).map(k => chip(byKey[k])).join(" ");
        return `<tr><td class="k">${esc(pg.name === "Pathogen" ? "Pathogen (first page)" : pg.name)}</td><td>${knobs}</td></tr>`;
    }).join("");

    const missing = P.parameters.filter(p => p.key !== "preset" && !MEANS[p.key]).map(p => p.key);
    if (missing.length) console.error("manual: no description for " + missing.join(", "));
    document.documentElement.dataset.ready = "1";
})();
