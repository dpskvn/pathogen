// SPDX-License-Identifier: MIT
// Pathogen — parameter table.
//
// This list is the single source of truth for every parameter. The Move
// wrapper derives chain_params / ui_hierarchy / state from it, the JUCE
// wrapper derives its AudioProcessorValueTreeState from it.
//
// All parameters are integers on the wire (the Schwung editor works best with
// native ints, and 0..127 / -64..+63 ranges are part of the character).
// The engine smooths them internally, so stepping is never audible.
#pragma once

#include <cstdint>

namespace pathogen {

// Number of factory presets (checked against Presets.cpp at compile time).
#define PATHOGEN_NUM_PRESETS 56

enum class ParamKind : uint8_t {
    Continuous, // smoothed numeric value
    Stepped,    // numeric, applied immediately (semitones, bend range)
    Choice      // enum, applied immediately; value is an option index
};

//  X(Id, key, name, shortName, min, max, default, kind, optionsArray, unit)
#define PATHOGEN_PARAM_LIST(X)                                                                      \
    /* ---- Oscillator 1 ---- */                                                                    \
    X(Osc1Shape,    "osc1_shape",   "Osc 1 Shape",     "Wave1",  0,   127, 64,  Continuous, nullptr,       nullptr) \
    X(Osc1Pw,       "osc1_pw",      "Osc 1 Pulse Wid", "PW",     0,   127, 0,   Continuous, nullptr,       nullptr) \
    X(Osc1Semi,     "osc1_semi",    "Osc 1 Semitone",  "Semi",   -24, 24,  0,   Stepped,    nullptr,       "st")    \
    X(Osc1Wave,     "osc1_wave",    "Osc 1 Wave",      "Spec",   0,   32,  0,   Choice,     kOptSpecWave,  nullptr) \
    /* ---- Oscillator 2 ---- */                                                                    \
    X(Osc2Shape,    "osc2_shape",   "Osc 2 Shape",     "Wave2",  0,   127, 64,  Continuous, nullptr,       nullptr) \
    X(Osc2Pw,       "osc2_pw",      "Osc 2 Pulse Wid", "PW",     0,   127, 0,   Continuous, nullptr,       nullptr) \
    X(Osc2Semi,     "osc2_semi",    "Osc 2 Semitone",  "Semi",   -24, 24,  0,   Stepped,    nullptr,       "st")    \
    X(Osc2Wave,     "osc2_wave",    "Osc 2 Wave",      "Spec",   0,   32,  0,   Choice,     kOptSpecWave,  nullptr) \
    X(Osc2Detune,   "osc2_detune",  "Osc 2 Detune",    "Detune", 0,   127, 20,  Continuous, nullptr,       nullptr) \
    X(Osc2Fm,       "osc2_fm",      "FM Amount",       "FM",     0,   127, 0,   Continuous, nullptr,       nullptr) \
    X(Osc2Sync,     "osc2_sync",    "Osc 2 Sync",      "Sync",   0,   1,   0,   Choice,     kOptOffOn,     nullptr) \
    /* ---- Mixer ---- */                                                                           \
    X(OscBalance,   "osc_balance",  "Osc Balance",     "Bal",    -64, 63,  0,   Continuous, nullptr,       nullptr) \
    X(SubLevel,     "sub_level",    "Sub Level",       "Sub",    0,   127, 0,   Continuous, nullptr,       nullptr) \
    X(SubShape,     "sub_shape",    "Sub Shape",       "SubSh",  0,   1,   0,   Choice,     kOptSubShape,  nullptr) \
    X(NoiseLevel,   "noise_level",  "Noise Level",     "Noise",  0,   127, 0,   Continuous, nullptr,       nullptr) \
    X(Drive,        "drive",        "Saturation",      "Sat",    0,   127, 0,   Continuous, nullptr,       nullptr) \
    /* ---- Filter ---- */                                                                          \
    X(Cutoff,       "cutoff",       "Cutoff",          "Cutoff", 0,   127, 96,  Continuous, nullptr,       nullptr) \
    X(Resonance,    "resonance",    "Resonance",       "Reso",   0,   127, 24,  Continuous, nullptr,       nullptr) \
    X(FilterMode,   "filter_mode",  "Filter Mode",     "Mode",   0,   3,   0,   Choice,     kOptFiltMode,  nullptr) \
    X(FilterEnvAmt, "filter_env",   "Filter Env Amt",  "Env",    -64, 63,  20,  Continuous, nullptr,       nullptr) \
    X(KeyTrack,     "key_track",    "Key Track",       "Key",    -64, 63,  32,  Continuous, nullptr,       nullptr) \
    X(VelFilter,    "vel_filter",   "Vel > Filter",    "Vel",    -64, 63,  0,   Continuous, nullptr,       nullptr) \
    /* ---- Filter 2 + routing ---- */                                                              \
    X(FilterRoute,  "filter_route", "Filter Routing",  "Route",  0,   3,   0,   Choice,     kOptRoute,     nullptr) \
    X(Cutoff2,      "cutoff2",      "Filter 2 Offset", "Cut2",   -64, 63,  0,   Continuous, nullptr,       nullptr) \
    X(Resonance2,   "resonance2",   "Filter 2 Reso",   "Reso2",  0,   127, 24,  Continuous, nullptr,       nullptr) \
    X(Filter2Mode,  "filter2_mode", "Filter 2 Mode",   "Mode2",  0,   3,   0,   Choice,     kOptFilt2Mode, nullptr) \
    X(FilterBalance,"filter_bal",   "Filter Balance",  "F.Bal",  -64, 63,  0,   Continuous, nullptr,       nullptr) \
    /* ---- Filter envelope ---- */                                                                 \
    X(FEnvAttack,   "fenv_attack",  "F.Env Attack",    "Atk",    0,   127, 0,   Continuous, nullptr,       nullptr) \
    X(FEnvDecay,    "fenv_decay",   "F.Env Decay",     "Dec",    0,   127, 72,  Continuous, nullptr,       nullptr) \
    X(FEnvSustain,  "fenv_sustain", "F.Env Sustain",   "Sus",    0,   127, 32,  Continuous, nullptr,       nullptr) \
    X(FEnvRelease,  "fenv_release", "F.Env Release",   "Rel",    0,   127, 48,  Continuous, nullptr,       nullptr) \
    /* ---- Amp envelope ---- */                                                                    \
    X(AEnvAttack,   "aenv_attack",  "Amp Attack",      "Atk",    0,   127, 0,   Continuous, nullptr,       nullptr) \
    X(AEnvDecay,    "aenv_decay",   "Amp Decay",       "Dec",    0,   127, 72,  Continuous, nullptr,       nullptr) \
    X(AEnvSustain,  "aenv_sustain", "Amp Sustain",     "Sus",    0,   127, 100, Continuous, nullptr,       nullptr) \
    X(AEnvRelease,  "aenv_release", "Amp Release",     "Rel",    0,   127, 44,  Continuous, nullptr,       nullptr) \
    X(VelAmp,       "vel_amp",      "Vel > Amp",       "Vel",    0,   127, 64,  Continuous, nullptr,       nullptr) \
    /* ---- LFO ---- */                                                                             \
    X(LfoRate,      "lfo_rate",     "LFO Rate",        "Rate",   0,   127, 70,  Continuous, nullptr,       nullptr) \
    X(LfoShape,     "lfo_shape",    "LFO Shape",       "Wave",   0,   4,   0,   Choice,     kOptLfoShape,  nullptr) \
    X(LfoSync,      "lfo_sync",     "LFO Sync",        "Sync",   0,   2,   1,   Choice,     kOptLfoSync,   nullptr) \
    X(LfoDiv,       "lfo_div",      "LFO Division",    "Div",    0,   14,  7,   Choice,     kOptLfoDiv,    nullptr) \
    X(LfoPitch,     "lfo_pitch",    "LFO > Pitch",     "Pitch",  0,   127, 0,   Continuous, nullptr,       nullptr) \
    X(LfoCutoff,    "lfo_cutoff",   "LFO > Cutoff",    "Cutoff", -64, 63,  0,   Continuous, nullptr,       nullptr) \
    X(LfoPw,        "lfo_pw",       "LFO > PW",        "PW",     0,   127, 0,   Continuous, nullptr,       nullptr) \
    /* ---- LFO 2 (mod matrix source) ---- */                                                       \
    X(Lfo2Rate,     "lfo2_rate",    "LFO 2 Rate",      "Rate",   0,   127, 50,  Continuous, nullptr,       nullptr) \
    X(Lfo2Shape,    "lfo2_shape",   "LFO 2 Shape",     "Wave",   0,   4,   1,   Choice,     kOptLfoShape,  nullptr) \
    X(Lfo2Sync,     "lfo2_sync",    "LFO 2 Sync",      "Sync",   0,   2,   0,   Choice,     kOptLfoSync,   nullptr) \
    X(Lfo2Div,      "lfo2_div",     "LFO 2 Division",  "Div",    0,   14,  7,   Choice,     kOptLfoDiv,    nullptr) \
    /* ---- Mod matrix ---- */                                                                      \
    X(Mod1Src,      "mod1_src",     "Mod 1 Source",    "Src1",   0,   9,   0,   Choice,     kOptModSrc,    nullptr) \
    X(Mod1Dst,      "mod1_dst",     "Mod 1 Dest",      "Dst1",   0,   15,  0,   Choice,     kOptModDst,    nullptr) \
    X(Mod1Amt,      "mod1_amt",     "Mod 1 Amount",    "Amt1",   -64, 63,  0,   Continuous, nullptr,       nullptr) \
    X(Mod2Src,      "mod2_src",     "Mod 2 Source",    "Src2",   0,   9,   0,   Choice,     kOptModSrc,    nullptr) \
    X(Mod2Dst,      "mod2_dst",     "Mod 2 Dest",      "Dst2",   0,   15,  0,   Choice,     kOptModDst,    nullptr) \
    X(Mod2Amt,      "mod2_amt",     "Mod 2 Amount",    "Amt2",   -64, 63,  0,   Continuous, nullptr,       nullptr) \
    X(Mod3Src,      "mod3_src",     "Mod 3 Source",    "Src3",   0,   9,   0,   Choice,     kOptModSrc,    nullptr) \
    X(Mod3Dst,      "mod3_dst",     "Mod 3 Dest",      "Dst3",   0,   15,  0,   Choice,     kOptModDst,    nullptr) \
    X(Mod3Amt,      "mod3_amt",     "Mod 3 Amount",    "Amt3",   -64, 63,  0,   Continuous, nullptr,       nullptr) \
    /* ---- Arpeggiator ---- */                                                                     \
    X(ArpMode,      "arp_mode",     "Arp Mode",        "Arp",    0,   5,   0,   Choice,     kOptArpMode,   nullptr) \
    X(ArpRate,      "arp_rate",     "Arp Rate",        "Rate",   0,   5,   3,   Choice,     kOptArpRate,   nullptr) \
    X(ArpOctaves,   "arp_oct",      "Arp Octaves",     "Oct",    1,   4,   1,   Stepped,    nullptr,       nullptr) \
    X(ArpGate,      "arp_gate",     "Arp Gate",        "Gate",   0,   127, 90,  Continuous, nullptr,       nullptr) \
    X(ArpSwing,     "arp_swing",    "Arp Swing",       "Swing",  0,   127, 0,   Continuous, nullptr,       nullptr) \
    X(ArpHold,      "arp_hold",     "Arp Hold",        "Hold",   0,   1,   0,   Choice,     kOptOffOn,     nullptr) \
    /* ---- Effects ---- */                                                                         \
    X(ChorusMix,    "chorus_mix",   "Chorus Mix",      "Chor",   0,   127, 0,   Continuous, nullptr,       nullptr) \
    X(ChorusRate,   "chorus_rate",  "Chorus Rate",     "Rate",   0,   127, 40,  Continuous, nullptr,       nullptr) \
    X(ChorusDepth,  "chorus_depth", "Chorus Depth",    "Depth",  0,   127, 64,  Continuous, nullptr,       nullptr) \
    X(DelayMix,     "delay_mix",    "Delay Mix",       "Delay",  0,   127, 0,   Continuous, nullptr,       nullptr) \
    X(DelayTime,    "delay_time",   "Delay Time",      "Time",   0,   6,   2,   Choice,     kOptDelayTime, nullptr) \
    X(DelayFeedback,"delay_fb",     "Delay Feedback",  "Fdbk",   0,   127, 50,  Continuous, nullptr,       nullptr) \
    X(DelayTone,    "delay_tone",   "Delay Tone",      "Tone",   0,   127, 80,  Continuous, nullptr,       nullptr) \
    /* ---- Infection: morph toward a preset or a captured sound, mutation ---- */                                      \
    X(InfectTarget, "infect_target","Infect Strain",   "Strain", 0,   PATHOGEN_NUM_PRESETS - 1, 4, Choice, kOptPresetNames, nullptr) \
    X(StrainSource, "strain_source","Strain Source",   "Source", 0,   1,   0,   Choice,     kOptStrainSrc, nullptr) \
    X(Infect,       "infect",       "Infection",       "Infect", 0,   127, 0,   Continuous, nullptr,       nullptr) \
    X(MutateDepth,  "mutate_depth", "Mutation Depth",  "Depth",  0,   127, 40,  Stepped,    nullptr,       nullptr) \
    /* ---- Global ---- */                                                                          \
    X(VoiceMode,    "voice_mode",   "Voice Mode",      "Mode",   0,   2,   0,   Choice,     kOptVoiceMode, nullptr) \
    X(Unison,       "unison",       "Unison Voices",   "Uni",    1,   4,   1,   Stepped,    nullptr,       nullptr) \
    X(UnisonDetune, "uni_detune",   "Unison Detune",   "UDet",   0,   127, 40,  Continuous, nullptr,       nullptr) \
    X(Glide,        "glide",        "Glide",           "Glide",  0,   127, 0,   Continuous, nullptr,       nullptr) \
    X(BendRange,    "bend_range",   "Bend Range",      "Bend",   0,   24,  2,   Stepped,    nullptr,       "st")    \
    X(PanSpread,    "pan_spread",   "Pan Spread",      "Spread", 0,   127, 40,  Continuous, nullptr,       nullptr) \
    X(Volume,       "volume",       "Volume",          "Vol",    0,   127, 100, Continuous, nullptr,       nullptr)

enum ParamId : int {
#define PATHOGEN_X_ENUM(id, ...) id,
    PATHOGEN_PARAM_LIST(PATHOGEN_X_ENUM)
#undef PATHOGEN_X_ENUM
    kNumParams
};

struct ParamInfo {
    const char* key;
    const char* name;
    const char* shortName;
    int min;
    int max;
    int def;
    ParamKind kind;
    const char* const* options; // Choice only; numOptions == max - min + 1
    const char* unit;           // optional display unit (Schwung "unit" field)
};

extern const ParamInfo kParamInfo[kNumParams];
extern const char* const kOptPresetNames[PATHOGEN_NUM_PRESETS]; // defined in Presets.cpp

// Returns -1 if the key is unknown.
int findParam(const char* key);

// Full name of option `index` of a Choice parameter (the `options` labels are
// abbreviated for the Move's display). Falls back to the short label.
const char* optionLongName(int id, int index);

// Clamp a value into a parameter's range.
inline int clampParam(int id, int v) {
    const ParamInfo& p = kParamInfo[id];
    return v < p.min ? p.min : (v > p.max ? p.max : v);
}

// Option enums (indices into the Choice option arrays).
enum FilterModeOpt { kLP24 = 0, kLP12, kBP, kHP };
enum LfoShapeOpt { kLfoSine = 0, kLfoTri, kLfoSaw, kLfoSquare, kLfoSampleHold };
// Free: runs on its own. Key: restarts with each note. Beat: locked to the host
// transport (all voices in phase), cycling once per LFO Division.
enum LfoSyncOpt { kLfoFree = 0, kLfoKey, kLfoBeat };
constexpr int kNumLfoDivs = 15;
extern const float kLfoDivBeats[kNumLfoDivs]; // beats per cycle for each LFO Division
enum VoiceModeOpt { kPoly = 0, kMono, kLegato };
enum FilterRouteOpt { kRouteOff = 0, kRouteSerial, kRouteParallel, kRouteSplit };
enum Filter2ModeOpt { kF2LP = 0, kF2HP, kF2BP, kF2Notch };
enum ArpModeOpt { kArpOff = 0, kArpUp, kArpDown, kArpUpDown, kArpRandom, kArpOrder };
enum ModSrc { kSrcOff = 0, kSrcLfo1, kSrcLfo2, kSrcFEnv, kSrcAEnv, kSrcVelocity, kSrcKey, kSrcModWheel,
              kSrcAftertouch, kSrcRandom, kNumModSrc };
enum ModDst { kDstOff = 0, kDstPitch, kDstOsc2Pitch, kDstShape1, kDstShape2, kDstPw, kDstFm, kDstBalance,
              kDstCutoff, kDstReso, kDstCutoff2, kDstDrive, kDstNoise, kDstAmp, kDstPan, kDstLfo1Rate,
              kNumModDst };

} // namespace pathogen
