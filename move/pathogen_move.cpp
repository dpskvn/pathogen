// SPDX-License-Identifier: MIT
// Pathogen — Schwung (Ableton Move) sound generator module.
//
// Thin adapter between the Schwung plugin API v2 and pathogen::Engine.
// Every entry point here may run on the SPI audio callback, so nothing below
// allocates (except create/destroy), locks, logs or touches files.
#include <math.h>
#include <stdarg.h>
#include <new>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "pathogen/DspUtil.h"
#include "pathogen/Engine.h"
#include "pathogen/Patch.h"
#include "pathogen/Presets.h"
#include "schwung_api.h"

using namespace pathogen;

namespace {

constexpr int kMovePolyphony = 12;

struct Instance {
    Engine engine;
    int preset; // factory preset the current sound was loaded from
    float L[MOVE_FRAMES_PER_BLOCK];
    float R[MOVE_FRAMES_PER_BLOCK];
};

const host_api_v1_t* g_host = nullptr;

// ---------------------------------------------------------------------------
// Knob pages for the Move (128x64 display, 8 knobs per page).

constexpr int kNone = -1;
// Triggers, which are not engine parameters: "mutate", and "capture" (the
// current sound becomes the captured strain). Both fire on their "Go!" option.
constexpr int kMutateKnob = -2;
constexpr int kCaptureKnob = -3;
const char* const kTriggerOptions[] = {"-", "Go!"};

const char* knobKey(int k) {
    if (k == kMutateKnob) return "mutate";
    if (k == kCaptureKnob) return "capture";
    return kParamInfo[k].key;
}

bool isTriggerKey(const char* key) { return strcmp(key, "mutate") == 0 || strcmp(key, "capture") == 0; }

bool triggerFires(const char* val) { return strcasecmp(val, kTriggerOptions[1]) == 0 || strcmp(val, "1") == 0; }

// One knob slot. Slots a page leaves out are empty (kNone): a plain int array
// would zero-fill them, and 0 is a real parameter (Osc 1 Shape).
struct Slot {
    int id = kNone;
    constexpr Slot() = default;
    constexpr Slot(int i) : id(i) {} // NOLINT: implicit, so the table below reads as a list of ids
    constexpr operator int() const { return id; }
};

struct Level {
    const char* id;
    const char* name;
    Slot knobs[16]; // entries 8..15 are a second knob page
};

const Level kLevels[] = {
    {"root", "Pathogen", {Cutoff, Resonance, FilterEnvAmt, Drive, Osc1Shape, Osc2Shape, Osc2Detune, Osc2Fm}},
    {"osc1", "Osc 1", {Osc1Shape, Osc1Pw, Osc1Semi, Osc1Wave, kNone, kNone, kNone, kNone}},
    {"osc2", "Osc 2", {Osc2Shape, Osc2Pw, Osc2Semi, Osc2Detune, Osc2Fm, Osc2Sync, Osc2Wave, kNone}},
    {"mixer", "Mixer", {OscBalance, SubLevel, SubShape, NoiseLevel, Drive, kNone, kNone, kNone}},
    {"filter", "Filter", {Cutoff, Resonance, FilterMode, FilterEnvAmt, KeyTrack, VelFilter, kNone, kNone}},
    {"fenv", "Filter Env", {FEnvAttack, FEnvDecay, FEnvSustain, FEnvRelease, kNone, kNone, kNone, kNone}},
    {"aenv", "Amp Env", {AEnvAttack, AEnvDecay, AEnvSustain, AEnvRelease, VelAmp, kNone, kNone, kNone}},
    {"filter2", "Filter 2", {FilterRoute, Cutoff2, Resonance2, Filter2Mode, FilterBalance, kNone, kNone, kNone}},
    {"lfo", "LFO 1", {LfoRate, LfoShape, LfoSync, LfoDiv, LfoPitch, LfoCutoff, LfoPw, kNone}},
    {"lfo2", "LFO 2", {Lfo2Rate, Lfo2Shape, Lfo2Sync, Lfo2Div, kNone, kNone, kNone, kNone}},
    {"matrix", "Mod Matrix",
     {Mod1Src, Mod1Dst, Mod1Amt, kNone, Mod2Src, Mod2Dst, Mod2Amt, kNone, Mod3Src, Mod3Dst, Mod3Amt, kNone, kNone,
      kNone, kNone, kNone}},
    {"arp", "Arpeggiator", {ArpMode, ArpRate, ArpOctaves, ArpHold, ArpGate, ArpSwing, kNone, kNone}},
    {"fx", "Effects", {ChorusMix, ChorusRate, ChorusDepth, kNone, DelayMix, DelayTime, DelayFeedback, DelayTone}},
    {"infect", "Infection", {InfectTarget, Infect, StrainSource, kCaptureKnob, MutateDepth, kMutateKnob, kNone, kNone}},
    {"global", "Global", {VoiceMode, Unison, UnisonDetune, Glide, BendRange, PanSpread, Volume, kNone}},
};
constexpr int kNumLevels = (int)(sizeof(kLevels) / sizeof(kLevels[0]));

// Small bounded string builder over a caller-provided buffer.
struct Out {
    char* buf;
    int cap;
    int len = 0;
    bool overflow = false;

    void put(const char* fmt, ...) __attribute__((format(printf, 2, 3))) {
        if (overflow) return;
        va_list ap;
        va_start(ap, fmt);
        const int w = vsnprintf(buf + len, (size_t)(cap - len), fmt, ap);
        va_end(ap);
        if (w < 0 || w >= cap - len) overflow = true;
        else len += w;
    }
    int result() const { return overflow ? -1 : len; }
};

int writeChainParams(char* buf, int cap) {
    Out o{buf, cap};
    o.put("[{\"key\":\"preset\",\"name\":\"Preset\",\"type\":\"int\",\"min\":0,\"max\":%d,\"step\":1}",
          kNumPresets - 1);
    for (int i = 0; i < kNumParams; ++i) {
        const ParamInfo& p = kParamInfo[i];
        o.put(",{\"key\":\"%s\",\"name\":\"%s\",\"short_name\":\"%s\"", p.key, p.name, p.shortName);
        if (p.kind == ParamKind::Choice) {
            o.put(",\"type\":\"enum\",\"options\":[");
            for (int k = 0; k <= p.max - p.min; ++k) o.put("%s\"%s\"", k ? "," : "", p.options[k]);
            o.put("],\"default\":%d}", p.def);
        } else {
            o.put(",\"type\":\"int\",\"min\":%d,\"max\":%d,\"step\":1,\"default\":%d", p.min, p.max, p.def);
            if (p.unit) o.put(",\"unit\":\"%s\"", p.unit);
            o.put("}");
        }
    }
    // Triggers (a click fires them, never turned by a knob).
    o.put(",{\"key\":\"mutate\",\"name\":\"Mutate\",\"short_name\":\"Mutate\",\"type\":\"enum\","
          "\"options\":[\"%s\",\"%s\"],\"access\":\"write\"}",
          kTriggerOptions[0], kTriggerOptions[1]);
    o.put(",{\"key\":\"capture\",\"name\":\"Capture Strain\",\"short_name\":\"Capture\",\"type\":\"enum\","
          "\"options\":[\"%s\",\"%s\"],\"access\":\"write\"}",
          kTriggerOptions[0], kTriggerOptions[1]);
    o.put("]");
    return o.result();
}

int writeUiHierarchy(char* buf, int cap) {
    Out o{buf, cap};
    o.put("{\"modes\":null,\"levels\":{");
    for (int l = 0; l < kNumLevels; ++l) {
        const Level& lv = kLevels[l];
        o.put("%s\"%s\":{\"name\":\"%s\",", l ? "," : "", lv.id, lv.name);
        if (l == 0) // root is also the factory preset browser
            o.put("\"list_param\":\"preset\",\"count_param\":\"preset_count\",\"name_param\":\"preset_name\",");
        o.put("\"knobs\":[");
        int last = 15;
        while (last >= 0 && lv.knobs[last] == kNone) --last; // trailing nulls are dropped
        for (int k = 0; k <= last; ++k) {
            if (lv.knobs[k] == kNone) o.put("%snull", k ? "," : "");
            else o.put("%s\"%s\"", k ? "," : "", knobKey(lv.knobs[k]));
        }
        o.put("],\"params\":[");
        bool first = true;
        for (int k = 0; k <= last; ++k) {
            if (lv.knobs[k] == kNone) continue;
            o.put("%s\"%s\"", first ? "" : ",", knobKey(lv.knobs[k]));
            first = false;
        }
        if (l == 0) // the root page links to every other page
            for (int c = 1; c < kNumLevels; ++c)
                o.put(",{\"level\":\"%s\",\"label\":\"%s\"}", kLevels[c].id, kLevels[c].name);
        o.put("]}");
    }
    o.put("}}");
    return o.result();
}

// Accepts a number (index or value) or, for enums, an option name.
bool parseValue(int id, const char* val, int* out) {
    const ParamInfo& p = kParamInfo[id];
    if (p.kind == ParamKind::Choice) {
        for (int k = 0; k <= p.max - p.min; ++k)
            if (strcasecmp(val, p.options[k]) == 0) {
                *out = p.min + k;
                return true;
            }
    }
    char* end = nullptr;
    const double d = strtod(val, &end);
    if (end == val) return false;
    *out = (int)lround(d);
    return true;
}

int fmtInt(char* buf, int bufLen, int v) {
    const int w = snprintf(buf, (size_t)bufLen, "%d", v);
    return w < bufLen ? w : -1;
}

// ---------------------------------------------------------------------------
// Plugin API v2

void* createInstance(const char* moduleDir, const char* jsonDefaults) {
    (void)moduleDir;
    void* mem = calloc(1, sizeof(Instance));
    if (!mem) return nullptr;
    Instance* inst = new (mem) Instance();
    inst->engine.prepare((float)MOVE_SAMPLE_RATE);
    inst->engine.setPolyphony(kMovePolyphony);
    inst->preset = 0;
    applyPreset(inst->engine, 0);
    if (jsonDefaults && jsonDefaults[0] == '{') readPatchJson(inst->engine, jsonDefaults);
    return inst;
}

void destroyInstance(void* instance) {
    if (!instance) return;
    Instance* inst = static_cast<Instance*>(instance);
    inst->~Instance();
    free(inst);
}

void onMidi(void* instance, const uint8_t* msg, int len, int source) {
    Instance* inst = static_cast<Instance*>(instance);
    if (!inst || len < 1 || source == MOVE_MIDI_SOURCE_FX_BROADCAST || source == MOVE_MIDI_SOURCE_TOUCH) return;
    const uint8_t status = msg[0] & 0xF0;
    const uint8_t d1 = len > 1 ? msg[1] : 0;
    const uint8_t d2 = len > 2 ? msg[2] : 0;
    Engine& e = inst->engine;
    switch (status) {
    case 0x90: e.noteOn(d1, d2); break;
    case 0x80: e.noteOff(d1); break;
    case 0xE0: e.pitchBend(((d2 << 7) | d1) - 8192); break;
    case 0xA0: e.polyPressure(d1, d2); break;
    case 0xD0: e.channelPressure(d1); break;
    case 0xB0:
        if (d1 == 1) e.modWheel(d2);
        else if (d1 == 64) e.sustainPedal(d2 >= 64);
        else if (d1 == 120) e.allSoundOff();
        else if (d1 == 123) e.allNotesOff();
        break;
    default: break;
    }
}

void setParam(void* instance, const char* key, const char* val) {
    Instance* inst = static_cast<Instance*>(instance);
    if (!inst || !key || !val) return;
    if (strcmp(key, "state") == 0) {
        readPatchJson(inst->engine, val);
        int p;
        inst->preset = (jsonFindInt(val, "preset", &p) && p >= 0 && p < kNumPresets) ? p : 0;
        return;
    }
    if (strcmp(key, "preset") == 0 || strcmp(key, "preset_name") == 0) {
        // Accept an index or a preset name on either key.
        int idx = findPreset(val);
        if (idx < 0) {
            char* end = nullptr;
            const long n = strtol(val, &end, 10);
            if (end != val) idx = (int)n;
        }
        if (idx >= 0 && idx < kNumPresets) {
            inst->preset = idx;
            applyPreset(inst->engine, idx);
        }
        return;
    }
    if (strcmp(key, "mutate") == 0) {
        // Fires on the "Go!" option (by name or index); "-" / "0" do nothing.
        if (triggerFires(val)) inst->engine.mutate();
        return;
    }
    if (strcmp(key, "capture") == 0) {
        // The current sound becomes the strain, and Infect morphs toward it.
        if (triggerFires(val)) {
            inst->engine.captureStrain();
            inst->engine.setParam(StrainSource, 1);
        }
        return;
    }
    if (strcmp(key, "all_notes_off") == 0) {
        inst->engine.allNotesOff();
        return;
    }
    const int id = findParam(key);
    int v;
    if (id >= 0 && parseValue(id, val, &v)) inst->engine.setParam(id, v);
}

int getParam(void* instance, const char* key, char* buf, int bufLen) {
    Instance* inst = static_cast<Instance*>(instance);
    if (!inst || !key || !buf || bufLen <= 0) return -1;
    if (strcmp(key, "state") == 0) {
        // Patch JSON plus the preset it came from, so the browser shows the right name.
        const int n = writePatchJson(inst->engine, buf, bufLen);
        if (n < 1) return n;
        const int w = snprintf(buf + n - 1, (size_t)(bufLen - n + 1), ",\"preset\":%d}", inst->preset);
        return (w > 0 && w < bufLen - n + 1) ? n - 1 + w : -1;
    }
    if (strcmp(key, "preset") == 0) return fmtInt(buf, bufLen, inst->preset);
    if (strcmp(key, "preset_count") == 0) return fmtInt(buf, bufLen, kNumPresets);
    if (strcmp(key, "preset_name") == 0) {
        const int w = snprintf(buf, (size_t)bufLen, "%s", kPresets[inst->preset].name);
        return w < bufLen ? w : -1;
    }
    if (strcmp(key, "chain_params") == 0) return writeChainParams(buf, bufLen);
    if (strcmp(key, "ui_hierarchy") == 0) return writeUiHierarchy(buf, bufLen);
    if (isTriggerKey(key)) {
        const int w = snprintf(buf, (size_t)bufLen, "%s", kTriggerOptions[0]);
        return w < bufLen ? w : -1;
    }
    if (strcmp(key, "name") == 0) {
        const int w = snprintf(buf, (size_t)bufLen, "Pathogen");
        return w < bufLen ? w : -1;
    }
    const int id = findParam(key);
    if (id < 0) return -1;
    return fmtInt(buf, bufLen, inst->engine.getParam(id));
}

int getError(void*, char*, int) { return 0; }

void renderBlock(void* instance, int16_t* out, int frames) {
    Instance* inst = static_cast<Instance*>(instance);
    if (!inst) {
        memset(out, 0, sizeof(int16_t) * 2 * (size_t)frames);
        return;
    }
    ScopedFlushDenormals ftz;
    if (g_host && g_host->get_bpm) inst->engine.setTempo(g_host->get_bpm());
    // Beat position (negative when no transport runs); NULL on older hosts.
    inst->engine.setTransport(g_host && g_host->get_beat_position ? g_host->get_beat_position() : -1.0);
    int done = 0;
    while (done < frames) {
        const int n = (frames - done) < MOVE_FRAMES_PER_BLOCK ? (frames - done) : MOVE_FRAMES_PER_BLOCK;
        inst->engine.process(inst->L, inst->R, n);
        int16_t* o = out + 2 * done;
        for (int i = 0; i < n; ++i) {
            // Engine output is already soft-clipped to [-1, 1].
            o[2 * i] = (int16_t)lrintf(inst->L[i] * 32767.f);
            o[2 * i + 1] = (int16_t)lrintf(inst->R[i] * 32767.f);
        }
        done += n;
    }
}

plugin_api_v2_t g_api;

} // namespace

extern "C" __attribute__((visibility("default"))) plugin_api_v2_t* move_plugin_init_v2(const host_api_v1_t* host) {
    g_host = host;
    memset(&g_api, 0, sizeof(g_api));
    g_api.api_version = MOVE_PLUGIN_API_VERSION_2;
    g_api.create_instance = createInstance;
    g_api.destroy_instance = destroyInstance;
    g_api.on_midi = onMidi;
    g_api.set_param = setParam;
    g_api.get_param = getParam;
    g_api.get_error = getError;
    g_api.render_block = renderBlock;
    return &g_api;
}
