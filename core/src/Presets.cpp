// SPDX-License-Identifier: MIT
#include "pathogen/Presets.h"


namespace pathogen {

namespace {

#define PRESET(var) const PresetValue var[] =
#define COUNT(var) (int)(sizeof(var) / sizeof(var[0]))

// Defaults (see Params.h): two saws, LP24 at 96, reso 24, short envelopes, poly.
const PresetValue kInit[] = {{Volume, 100}};

PRESET(kBrass){
    {ChorusMix, 40},
    {Osc2Detune, 45}, {Cutoff, 62}, {Resonance, 10}, {FilterEnvAmt, 38}, {VelFilter, 20},
    {FEnvAttack, 60}, {FEnvDecay, 85}, {FEnvSustain, 60}, {FEnvRelease, 60},
    {AEnvAttack, 40}, {AEnvSustain, 110}, {AEnvRelease, 60}, {PanSpread, 60},
};

PRESET(kAcid){
    {VoiceMode, kMono}, {Glide, 25}, {OscBalance, -64}, {Cutoff, 38}, {Resonance, 112},
    {FilterEnvAmt, 52}, {FEnvDecay, 62}, {FEnvSustain, 0}, {FEnvRelease, 40}, {VelFilter, 30},
    {AEnvDecay, 80}, {AEnvSustain, 90}, {AEnvRelease, 30}, {Drive, 70}, {KeyTrack, 20},
};

PRESET(kSyncScream){
    {DelayMix, 35}, {DelayTime, 3}, {DelayFeedback, 45},
    {Volume, 120},
    {VoiceMode, kLegato}, {Glide, 20}, {Osc2Sync, 1}, {Osc2Semi, 19}, {OscBalance, 50},
    {Osc2Fm, 20}, {Cutoff, 92}, {Resonance, 30}, {FilterEnvAmt, 25}, {Drive, 40},
    {LfoPitch, 14}, {LfoRate, 82}, {AEnvRelease, 50},
};

PRESET(kPad){
    {ChorusMix, 60}, {DelayMix, 30}, {DelayTime, 4}, {DelayFeedback, 60}, {DelayTone, 60},
    {Osc1Shape, 110}, {Osc2Shape, 50}, {Osc2Semi, 12}, {Osc2Detune, 40},
    {LfoPw, 70}, {LfoRate, 45}, {LfoSync, 0}, {LfoCutoff, 8},
    {AEnvAttack, 95}, {AEnvDecay, 90}, {AEnvSustain, 110}, {AEnvRelease, 100},
    {Cutoff, 72}, {Resonance, 20}, {FilterEnvAmt, 15},
    {FEnvAttack, 100}, {FEnvDecay, 100}, {FEnvSustain, 60}, {FEnvRelease, 100}, {PanSpread, 127},
};

PRESET(kSubBass){
    {Volume, 115},
    {VoiceMode, kMono}, {Osc1Shape, 20}, {OscBalance, -40}, {SubLevel, 90}, {Cutoff, 52},
    {Resonance, 20}, {FilterEnvAmt, 30}, {FEnvDecay, 55}, {FEnvSustain, 20},
    {AEnvDecay, 80}, {AEnvSustain, 120}, {AEnvRelease, 25}, {Drive, 30}, {VelFilter, 15},
};

PRESET(kGlassBell){
    {DelayMix, 40}, {DelayTime, 5}, {DelayFeedback, 55},
    {Volume, 110},
    {Osc1Shape, 0}, {Osc1Semi, 21}, {Osc2Shape, 0}, {OscBalance, 63}, {Osc2Fm, 30},
    {Mod1Src, kSrcAEnv}, {Mod1Dst, kDstFm}, {Mod1Amt, 50}, {Mod2Src, kSrcVelocity}, {Mod2Dst, kDstFm}, {Mod2Amt, 20},
    {Cutoff, 115}, {Resonance, 0}, {FilterEnvAmt, 0}, {KeyTrack, 0},
    {AEnvDecay, 105}, {AEnvSustain, 0}, {AEnvRelease, 100}, {VelAmp, 90}, {PanSpread, 90},
};

PRESET(kHollowPluck){
    {DelayMix, 30}, {DelayTime, 3}, {DelayFeedback, 35},
    {Volume, 118},
    {Osc1Shape, 32}, {Osc2Shape, 127}, {Osc2Pw, 60}, {Osc2Semi, 12}, {OscBalance, -10},
    {Cutoff, 55}, {Resonance, 50}, {FilterEnvAmt, 45}, {FEnvDecay, 60}, {FEnvSustain, 0},
    {FEnvRelease, 50}, {AEnvDecay, 85}, {AEnvSustain, 0}, {AEnvRelease, 60}, {KeyTrack, 50},
    {PanSpread, 80},
};

PRESET(kMutantStab){
    {Volume, 110},
    {Osc2Semi, 7}, {Osc2Detune, 60}, {SubLevel, 60}, {Cutoff, 70}, {Resonance, 40},
    {FilterEnvAmt, 40}, {FEnvDecay, 66}, {FEnvSustain, 10}, {AEnvDecay, 75}, {AEnvSustain, 30},
    {AEnvRelease, 50}, {Drive, 50},
};

PRESET(kWobble){
    {VoiceMode, kMono}, {SubLevel, 80}, {Osc2Detune, 30}, {Cutoff, 45}, {Resonance, 85},
    {Drive, 60}, {FilterEnvAmt, 0}, {LfoShape, kLfoTri}, {LfoRate, 85}, {LfoCutoff, 50},
    {AEnvSustain, 127}, {AEnvRelease, 30},
};

PRESET(kWindChoir){
    {ChorusMix, 50}, {DelayMix, 35}, {DelayTime, 6}, {DelayFeedback, 70}, {DelayTone, 50},
    {Osc1Shape, 32}, {Osc2Shape, 32}, {Osc2Semi, 12}, {NoiseLevel, 70}, {FilterMode, kBP},
    {Cutoff, 80}, {Resonance, 90}, {FilterEnvAmt, 0}, {LfoCutoff, 25}, {LfoRate, 35}, {LfoSync, 0},
    {AEnvAttack, 100}, {AEnvSustain, 120}, {AEnvRelease, 100}, {PanSpread, 127},
};

PRESET(kSquareLead){
    {DelayMix, 30}, {DelayTime, 2}, {DelayFeedback, 40},
    {Volume, 118},
    {VoiceMode, kLegato}, {Glide, 30}, {Osc1Shape, 127}, {Osc1Pw, 20}, {Osc2Shape, 127},
    {Osc2Semi, 12}, {OscBalance, -20}, {LfoPitch, 15}, {LfoRate, 85}, {Cutoff, 95},
    {Resonance, 30}, {Drive, 25},
};

PRESET(kPwmStrings){
    {ChorusMix, 70}, {ChorusDepth, 80},
    {Volume, 88},
    {Osc1Shape, 127}, {Osc1Pw, 40}, {Osc2Shape, 127}, {Osc2Pw, 40}, {Osc2Detune, 50},
    {LfoPw, 80}, {LfoRate, 60}, {LfoSync, 0}, {AEnvAttack, 70}, {AEnvDecay, 90},
    {AEnvSustain, 115}, {AEnvRelease, 85}, {Cutoff, 85}, {Resonance, 10}, {FilterEnvAmt, 10},
    {FEnvAttack, 60}, {KeyTrack, 40}, {PanSpread, 127},
};

PRESET(kRingFever){
    {Volume, 92},
    {Osc2Sync, 1}, {Osc2Fm, 90}, {Osc2Semi, 5}, {OscBalance, 30}, {Cutoff, 100},
    {Resonance, 40}, {Drive, 60}, {AEnvDecay, 80}, {AEnvSustain, 70},
};

PRESET(kOrgan){
    {Volume, 84},
    {Osc1Shape, 0}, {Osc2Shape, 0}, {Osc2Semi, 12}, {SubLevel, 60}, {SubShape, 1},
    {Cutoff, 127}, {Resonance, 0}, {FilterEnvAmt, 0}, {AEnvAttack, 10}, {AEnvDecay, 0},
    {AEnvSustain, 127}, {AEnvRelease, 20}, {VelAmp, 0}, {LfoPitch, 6}, {LfoRate, 92},
};

PRESET(kDarkDrone){
    {Volume, 88},
    {Osc1Semi, -12}, {Osc2Shape, 127}, {Osc2Semi, -5}, {Osc2Detune, 70}, {SubLevel, 80},
    {Cutoff, 50}, {Resonance, 70}, {FilterEnvAmt, 0}, {LfoCutoff, 20}, {LfoRate, 30},
    {LfoSync, 0}, {Drive, 40}, {AEnvAttack, 90}, {AEnvSustain, 127}, {AEnvRelease, 110},
    {PanSpread, 100},
};

PRESET(kSwarm){
    {ChorusMix, 30}, {DelayMix, 25}, {DelayTime, 4},
    {VoiceMode, kLegato}, {Unison, 4}, {UnisonDetune, 58}, {Glide, 18}, {Osc2Semi, 12}, {Osc2Detune, 35},
    {Cutoff, 92}, {Resonance, 20}, {FilterEnvAmt, 18}, {Drive, 30}, {PanSpread, 127},
    {AEnvRelease, 55}, {Volume, 108},
};

PRESET(kContagionArp){
    {DelayMix, 40}, {DelayTime, 3}, {DelayFeedback, 50}, {DelayTone, 60},
    {ArpMode, kArpUp}, {ArpRate, 3}, {ArpOctaves, 2}, {ArpGate, 55}, {ArpSwing, 22}, {ArpHold, 1},
    {Cutoff, 50}, {Resonance, 62}, {FilterEnvAmt, 40}, {FEnvDecay, 55}, {FEnvSustain, 0},
    {AEnvDecay, 72}, {AEnvSustain, 0}, {AEnvRelease, 40}, {Osc2Semi, 7}, {Osc2Detune, 30},
    {Lfo2Rate, 30}, {Mod1Src, kSrcLfo2}, {Mod1Dst, kDstCutoff}, {Mod1Amt, 18},
    {Mod2Src, kSrcRandom}, {Mod2Dst, kDstPan}, {Mod2Amt, 40}, {Volume, 124},
};

PRESET(kSplitPersonality){
    {FilterRoute, kRouteSplit}, {Osc2Shape, 127}, {Osc2Pw, 50}, {Osc2Semi, 12}, {Osc2Detune, 25},
    {Cutoff, 58}, {Resonance, 55}, {FilterEnvAmt, 30}, {FEnvDecay, 70}, {FEnvSustain, 30},
    {Filter2Mode, kF2HP}, {Cutoff2, 30}, {Resonance2, 70}, {Lfo2Rate, 55}, {Lfo2Shape, kLfoSine},
    {Mod1Src, kSrcLfo2}, {Mod1Dst, kDstCutoff2}, {Mod1Amt, 30}, {AEnvSustain, 110}, {AEnvRelease, 60},
    {Volume, 122},
};

PRESET(kVowelMorph){
    {FilterRoute, kRouteParallel}, {FilterMode, kBP}, {Filter2Mode, kF2BP}, {Cutoff, 68}, {Resonance, 100},
    {Cutoff2, 24}, {Resonance2, 100}, {FilterEnvAmt, 0}, {KeyTrack, 16}, {NoiseLevel, 25},
    {Lfo2Rate, 48}, {Lfo2Shape, kLfoTri}, {Mod1Src, kSrcLfo2}, {Mod1Dst, kDstCutoff}, {Mod1Amt, 14},
    {Mod2Src, kSrcLfo2}, {Mod2Dst, kDstCutoff2}, {Mod2Amt, -22}, {AEnvAttack, 50}, {AEnvSustain, 120},
    {AEnvRelease, 70}, {Volume, 118},
};

PRESET(kPressurePad){
    {ChorusMix, 50},
    {Unison, 2}, {UnisonDetune, 45}, {Osc1Shape, 72}, {Osc2Shape, 40}, {Osc2Semi, 12}, {Cutoff, 68},
    {Resonance, 35}, {FilterEnvAmt, 10}, {Mod1Src, kSrcAftertouch}, {Mod1Dst, kDstCutoff}, {Mod1Amt, 40},
    {Mod2Src, kSrcLfo2}, {Mod2Dst, kDstShape1}, {Mod2Amt, 24}, {Mod3Src, kSrcModWheel}, {Mod3Dst, kDstDrive},
    {Mod3Amt, 50}, {Lfo2Rate, 40}, {LfoSync, 0}, {AEnvAttack, 85}, {AEnvSustain, 115}, {AEnvRelease, 95},
    {PanSpread, 127}, {Volume, 124},
};

#undef PRESET

} // namespace

const char* const kOptPresetNames[PATHOGEN_NUM_PRESETS] = {
    "Init",         "Classic Brass", "Acid Infection", "Sync Scream", "Virulent Pad",  "Sub Bass",
    "Glass Bell",   "Hollow Pluck",  "Mutant Stab",    "Wobble Germ", "Wind Choir",    "Square Lead",
    "PWM Strings",  "Ring Fever",    "Drawbar Organ",  "Dark Drone",  "Swarm Lead",    "Contagion Arp",
    "Split Persona", "Vowel Morph",  "Pressure Pad",
};

#define ENTRY(i, var) {kOptPresetNames[i], var, COUNT(var)}
const Preset kPresets[] = {
    ENTRY(0, kInit),          ENTRY(1, kBrass),        ENTRY(2, kAcid),
    ENTRY(3, kSyncScream),    ENTRY(4, kPad),          ENTRY(5, kSubBass),
    ENTRY(6, kGlassBell),     ENTRY(7, kHollowPluck),  ENTRY(8, kMutantStab),
    ENTRY(9, kWobble),        ENTRY(10, kWindChoir),   ENTRY(11, kSquareLead),
    ENTRY(12, kPwmStrings),   ENTRY(13, kRingFever),   ENTRY(14, kOrgan),
    ENTRY(15, kDarkDrone),    ENTRY(16, kSwarm),       ENTRY(17, kContagionArp),
    ENTRY(18, kSplitPersonality), ENTRY(19, kVowelMorph), ENTRY(20, kPressurePad),
};
#undef ENTRY
static_assert(sizeof(kPresets) / sizeof(kPresets[0]) == PATHOGEN_NUM_PRESETS, "update PATHOGEN_NUM_PRESETS");
#undef COUNT

const int kNumPresets = (int)(sizeof(kPresets) / sizeof(kPresets[0]));

// ASCII case-insensitive comparison (strcasecmp is POSIX-only).
static bool sameName(const char* a, const char* b) {
    auto lower = [](char c) { return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c; };
    for (; *a && *b; ++a, ++b)
        if (lower(*a) != lower(*b)) return false;
    return *a == *b;
}

int findPreset(const char* name) {
    if (!name) return -1;
    for (int i = 0; i < kNumPresets; ++i)
        if (sameName(kPresets[i].name, name)) return i;
    return -1;
}

void presetValues(int index, int* out) {
    for (int i = 0; i < kNumParams; ++i) out[i] = kParamInfo[i].def;
    if (index < 0 || index >= kNumPresets) return;
    const Preset& p = kPresets[index];
    for (int i = 0; i < p.count; ++i) out[p.values[i].id] = clampParam(p.values[i].id, p.values[i].value);
}

void applyPreset(Engine& engine, int index) {
    int v[kNumParams];
    presetValues(index, v);
    for (int i = 0; i < kNumParams; ++i)
        if (i != StrainSource) engine.setParam(i, v[i]); // a captured strain outlives preset changes
}

} // namespace pathogen
