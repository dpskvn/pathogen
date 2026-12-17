// SPDX-License-Identifier: MIT
#include "pathogen/Params.h"

#include <cstring>

namespace pathogen {

// Option labels are drawn in a ~16px cell on the Move, so keep them to 3-4 chars.
static const char* const kOptOffOn[]     = {"Off", "On"};
static const char* const kOptSubShape[]  = {"Sqr", "Tri"};
static const char* const kOptFiltMode[]  = {"LP24", "LP12", "BP", "HP"};
static const char* const kOptLfoShape[]  = {"Sin", "Tri", "Saw", "Sqr", "S&H"};
static const char* const kOptLfoSync[]   = {"Free", "Key", "Beat"};
static const char* const kOptLfoDiv[]    = {"8Bar", "4Bar", "2Bar", "1Bar", "1/2", "1/2T", "1/4D", "1/4",
                                            "1/4T", "1/8D", "1/8",  "1/8T", "1/16", "16T", "1/32"};
const float kLfoDivBeats[kNumLfoDivs]    = {32.f, 16.f, 8.f, 4.f, 2.f, 4.f / 3.f, 1.5f, 1.f,
                                            2.f / 3.f, 0.75f, 0.5f, 1.f / 3.f, 0.25f, 1.f / 6.f, 0.125f};
static const char* const kOptVoiceMode[] = {"Poly", "Mono", "Leg"};
static const char* const kOptRoute[]     = {"Off", "Ser", "Par", "Splt"};
static const char* const kOptFilt2Mode[] = {"LP", "HP", "BP", "Ntch"};
static const char* const kOptModSrc[]    = {"Off", "LFO1", "LFO2", "FEnv", "AEnv", "Velo", "Key", "ModW", "AT", "Rand"};
static const char* const kOptModDst[]    = {"Off", "Ptch", "Osc2", "Shp1", "Shp2", "PW",   "FM",  "Bal",
                                            "Cut", "Res",  "Cut2", "Drv",  "Nois", "Amp", "Pan", "LRt1"};
static const char* const kOptArpMode[]   = {"Off", "Up", "Down", "UpDn", "Rand", "Ord"};
static const char* const kOptArpRate[]   = {"1/4", "1/8", "1/8T", "1/16", "16T", "1/32"};
static const char* const kOptDelayTime[] = {"1/16", "1/8T", "1/8", "1/8D", "1/4", "1/4D", "1/2"};
static const char* const kOptStrainSrc[] = {"Bank", "Capt"};
// Osc wave: Classic (sine/tri/saw/pulse morph), then the spectral bank (Spectral.h).
static const char* const kOptSpecWave[]  = {"Clsc", "Hol1", "Hol2", "Hol3", "Hol4", "Vox1", "Vox2", "Vox3", "Vox4", "Org1", "Org2",
                                            "Org3", "Org4", "Spr1", "Spr2", "Spr3", "Spr4", "Cmb1", "Cmb2", "Cmb3", "Cmb4", "Pk1",
                                            "Pk2", "Pk3", "Pk4", "Buz1", "Buz2", "Buz3", "Buz4", "Spo1", "Spo2", "Spo3", "Spo4"};

// Full option names, for UIs with room for them (plugin, browser).
static const char* const kLongSubShape[]  = {"Square", "Triangle"};
static const char* const kLongFiltMode[]  = {"Low-pass 24", "Low-pass 12", "Band-pass", "High-pass"};
static const char* const kLongLfoShape[]  = {"Sine", "Triangle", "Saw", "Square", "Sample & Hold"};
static const char* const kLongVoiceMode[] = {"Poly", "Mono", "Legato"};
static const char* const kLongRoute[]     = {"Off", "Serial", "Parallel", "Split"};
static const char* const kLongFilt2Mode[] = {"Low-pass", "High-pass", "Band-pass", "Notch"};
static const char* const kLongModSrc[]    = {"Off",      "LFO 1",    "LFO 2", "Filter Env", "Amp Env",
                                             "Velocity", "Key",      "Mod Wheel", "Aftertouch", "Random"};
static const char* const kLongModDst[]    = {"Off",       "Pitch",     "Osc 2 Pitch", "Osc 1 Wave", "Osc 2 Wave", "Pulse Width",
                                             "FM",        "Osc Balance", "Cutoff",    "Resonance",  "Cutoff 2",   "Drive",
                                             "Noise",     "Amp",       "Pan",         "LFO 1 Rate"};
static const char* const kLongArpMode[]   = {"Off", "Up", "Down", "Up/Down", "Random", "As Played"};
static const char* const kLongArpRate[]   = {"1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32"};
static const char* const kLongLfoDiv[]    = {"8 bars", "4 bars", "2 bars", "1 bar", "1/2", "1/2 triplet",
                                             "1/4 dotted", "1/4", "1/4 triplet", "1/8 dotted", "1/8",
                                             "1/8 triplet", "1/16", "1/16 triplet", "1/32"};
static const char* const kLongDelayTime[] = {"1/16", "1/8T", "1/8", "1/8 dotted", "1/4", "1/4 dotted", "1/2"};
static const char* const kLongStrainSrc[] = {"Strain bank", "Captured sound"};
static const char* const kLongSpecWave[]  = {"Classic", "Hollow 1", "Hollow 2", "Hollow 3", "Hollow 4", "Formant 1", "Formant 2",
                                            "Formant 3", "Formant 4", "Organ 1", "Organ 2", "Organ 3", "Organ 4", "Sparse 1",
                                            "Sparse 2", "Sparse 3", "Sparse 4", "Comb 1", "Comb 2", "Comb 3", "Comb 4", "Peak 1",
                                            "Peak 2", "Peak 3", "Peak 4", "Buzz 1", "Buzz 2", "Buzz 3", "Buzz 4", "Spore 1", "Spore 2",
                                            "Spore 3", "Spore 4"};

const char* optionLongName(int id, int index) {
    if (id < 0 || id >= kNumParams) return "";
    const ParamInfo& p = kParamInfo[id];
    if (!p.options || index < 0 || index > p.max - p.min) return "";
    static const struct { const char* const* shortNames; const char* const* longNames; } kMap[] = {
        {kOptSubShape, kLongSubShape}, {kOptFiltMode, kLongFiltMode}, {kOptLfoShape, kLongLfoShape},
        {kOptVoiceMode, kLongVoiceMode}, {kOptRoute, kLongRoute}, {kOptFilt2Mode, kLongFilt2Mode},
        {kOptModSrc, kLongModSrc}, {kOptModDst, kLongModDst}, {kOptArpMode, kLongArpMode},
        {kOptArpRate, kLongArpRate}, {kOptDelayTime, kLongDelayTime}, {kOptLfoDiv, kLongLfoDiv},
        {kOptStrainSrc, kLongStrainSrc}, {kOptSpecWave, kLongSpecWave},
    };
    for (const auto& m : kMap)
        if (m.shortNames == p.options) return m.longNames[index];
    return p.options[index];
}

const ParamInfo kParamInfo[kNumParams] = {
#define PATHOGEN_X_INFO(id, key, name, shortName, mn, mx, df, kind, opts, unit) \
    {key, name, shortName, mn, mx, df, ParamKind::kind, opts, unit},
    PATHOGEN_PARAM_LIST(PATHOGEN_X_INFO)
#undef PATHOGEN_X_INFO
};

int findParam(const char* key) {
    for (int i = 0; i < kNumParams; ++i)
        if (std::strcmp(kParamInfo[i].key, key) == 0) return i;
    return -1;
}

} // namespace pathogen
