#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Builds the web UI's parameter data (plugin/ui/parameters.json and .js) from
the Move module's own chain_params and ui_hierarchy (dumped by move-harness) and
engine facts printed by ui-data, plus display formulas for each parameter.

Run scripts/gen-ui-data.sh rather than this directly.
"""
import json
import sys

# How a raw value maps to what a musician wants to read. Formulas mirror
# core/src/Engine.cpp, Voice.cpp and Envelope.h.
TIME = "seconds = 0.0005 * 20000^(v/127)  (0.5 ms .. 10 s)"
DISPLAY = {
    "osc1_shape": "morph: 0 sine, 32 triangle, 64 saw, 127 pulse (blends in between)",
    "osc2_shape": "morph: 0 sine, 32 triangle, 64 saw, 127 pulse (blends in between)",
    "osc1_pw": "pulse width % = 50 + 48 * v/127", "osc2_pw": "pulse width % = 50 + 48 * v/127",
    "osc1_semi": "semitones", "osc2_semi": "semitones",
    "osc2_detune": "cents = 100 * (v/127)^2",
    "osc2_fm": "FM index = 3 * (v/127)^2 (osc 1 modulates osc 2)",
    "osc_balance": "-64 = osc 1 only, 0 = equal, +63 = osc 2 only",
    "sub_level": "%", "noise_level": "%", "drive": "%",
    "cutoff": "Hz = 440 * 2^((3 + v*132/127 - 69)/12)  (~10 Hz .. ~20 kHz)",
    "resonance": "%", "resonance2": "%",
    "filter_env": "semitones = v/64 * 72 (bipolar)",
    "key_track": "% = v/64 * 100 (bipolar)",
    "vel_filter": "semitones = v/64 * 36 (bipolar)",
    "cutoff2": "semitones offset from filter 1 = v * 0.75",
    "filter_bal": "-64 = filter 1 only, +63 = filter 2 only (Par / Split routing)",
    "fenv_attack": TIME, "fenv_decay": TIME, "fenv_release": TIME,
    "aenv_attack": TIME, "aenv_decay": TIME, "aenv_release": TIME,
    "fenv_sustain": "%", "aenv_sustain": "%", "vel_amp": "%",
    "lfo_rate": "Hz = 0.02 * 2000^(v/127)  (0.02 .. 40 Hz)",
    "lfo2_rate": "Hz = 0.02 * 2000^(v/127)  (0.02 .. 40 Hz)",
    "lfo_pitch": "semitones = 12 * (v/127)^2",
    "lfo_cutoff": "semitones = v/64 * 48 (bipolar)",
    "lfo_pw": "pulse width % = 45 * v/127",
    "mod1_amt": "% (bipolar)", "mod2_amt": "% (bipolar)", "mod3_amt": "% (bipolar)",
    "arp_gate": "% of step = 5 + 95 * v/127", "arp_swing": "% = 50 + 25 * v/127",
    "arp_oct": "octaves",
    "chorus_mix": "%", "chorus_depth": "%",
    "chorus_rate": "Hz = 0.05 * 100^(v/127)  (0.05 .. 5 Hz)",
    "delay_mix": "%", "delay_fb": "% = 95 * v/127",
    "delay_tone": "Hz = 500 * 36^(v/127) (low-pass on the repeats)",
    "infect": "% blend from your sound (0) to the strain (127): a factory preset or a captured sound",
    "mutate_depth": "%",
    "unison": "voices per note", "uni_detune": "semitones spread = 0.6 * (v/127)^2",
    "glide": "0 = off, else seconds = 0.003 * 1000^(v/127)",
    "bend_range": "semitones", "pan_spread": "%",
    "volume": "dB = 20*log10(0.5 * (v/127)^2) relative to full scale",
}


# What each mod-matrix destination moves, as parameter keys (core/src/Voice.cpp).
# Amp and Pan act on each voice, not on the Volume / Pan Spread knobs.
MOD_DESTINATIONS = {
    "Off": [], "Ptch": ["osc1_semi", "osc2_semi"], "Osc2": ["osc2_semi"],
    "Shp1": ["osc1_shape"], "Shp2": ["osc2_shape"], "PW": ["osc1_pw", "osc2_pw"],
    "FM": ["osc2_fm"], "Bal": ["osc_balance"], "Cut": ["cutoff"],
    "Res": ["resonance", "resonance2"], "Cut2": ["cutoff2"], "Drv": ["drive"],
    "Nois": ["noise_level"], "Amp": [], "Pan": [], "LRt1": ["lfo_rate"],
}


def main(src, engine_json, out_dir):
    engine = json.load(open(engine_json))
    params = json.load(open(f"{src}/chain_params.json"))
    hier = json.load(open(f"{src}/ui_hierarchy.json"))["levels"]
    page_of = {}
    pages = []
    for level_id, level in hier.items():
        keys = [k for k in level.get("knobs", []) if k]
        pages.append({"id": level_id, "name": level["name"], "knobs": level.get("knobs", [])})
        if level_id == "root":
            continue  # the main page repeats knobs; their section is the page they belong to
        for k in keys:
            page_of.setdefault(k, level["name"])
    spec = []
    for p in params:
        entry = {k: p[k] for k in ("key", "name", "short_name", "type", "min", "max", "default", "options",
                                   "unit", "access") if k in p}
        if p["key"] == "preset":
            entry["note"] = "factory preset index; names via preset_name"
        entry["section"] = page_of.get(p["key"], "Presets" if p["key"] == "preset" else None)
        if p["key"] in hier["root"]["knobs"]:
            entry["on_main_page"] = True
        if p["key"] in DISPLAY:
            entry["display"] = DISPLAY[p["key"]]
        if p["key"] in engine["long_options"]:
            entry["long_options"] = engine["long_options"][p["key"]]
        if p["key"] == "preset":
            entry["options"] = [s["name"] for s in engine["strains"]]
        entry["morphs"] = engine["morphs"].get(p["key"], False)
        spec.append(entry)
    doc = {
        "about": "Pathogen parameters, generated from the Move module (tools/gen_ui_spec.py). "
                 "Values are integers on the wire; enums are 0-based option indices.",
        "move_pages": pages,
        "parameters": spec,
        "mod_destinations": MOD_DESTINATIONS,
        "strains": engine["strains"],
        "spectral_waves": engine["spectral"],  # 128 points per wave, one cycle (osc*_wave 1..)
    }
    dst_opts = next(p["options"] for p in spec if p["key"] == "mod1_dst")
    assert sorted(dst_opts) == sorted(MOD_DESTINATIONS), "mod destinations changed: update MOD_DESTINATIONS"
    text = json.dumps(doc, indent=1, ensure_ascii=False)
    with open(f"{out_dir}/parameters.json", "w") as f:
        f.write(text + "\n")
    # Same data as a script, so the page also works when opened from file://.
    with open(f"{out_dir}/parameters.js", "w") as f:
        f.write("// Generated by tools/gen_ui_spec.py: do not edit.\nwindow.PATHOGEN_PARAMS = " + text + ";\n")
    print(f"{out_dir}/parameters.json: {len(spec)} parameters, {len(pages)} pages, {len(doc['strains'])} strains")


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2], sys.argv[3])
