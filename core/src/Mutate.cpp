// SPDX-License-Identifier: MIT
#include "pathogen/Mutate.h"

#include <cmath>

namespace pathogen {

namespace {

uint32_t next(uint32_t& s) {
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return s;
}

float uniform(uint32_t& s) { return (float)(next(s) >> 8) * (1.f / 16777216.f); } // [0, 1)

// Roughly normal, unit variance (Irwin-Hall with 4 terms).
float gauss(uint32_t& s) { return (uniform(s) + uniform(s) + uniform(s) + uniform(s) - 2.f) * 1.732f; }

bool isPerformanceParam(int id) {
    switch (id) {
    case Volume: case VoiceMode: case Unison: case BendRange: case Glide:
    case ArpMode: case ArpRate: case ArpOctaves: case ArpGate: case ArpSwing: case ArpHold:
    case InfectTarget: case StrainSource: case Infect: case MutateDepth:
    case ChorusMix: case ChorusRate: case ChorusDepth:
    case DelayMix: case DelayTime: case DelayFeedback: case DelayTone:
        return true;
    default:
        return false;
    }
}

int clampTo(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

} // namespace

bool isMorphable(int id) {
    switch (id) {
    // Changing these mid-morph would cut notes or change the voice layout.
    case VoiceMode: case Unison: case BendRange:
    case ArpMode: case ArpRate: case ArpOctaves: case ArpHold:
    case InfectTarget: case StrainSource: case Infect: case MutateDepth:
        return false;
    default:
        return true;
    }
}

void mutateValues(int* v, int depth, uint32_t& seed) {
    const float a = clampTo(depth, 0, 127) * (1.f / 127.f);
    if (a <= 0.f) return;
    if (seed == 0) seed = 0x2545F491u;

    for (int id = 0; id < kNumParams; ++id) {
        if (isPerformanceParam(id)) continue;
        const ParamInfo& p = kParamInfo[id];
        switch (p.kind) {
        case ParamKind::Continuous: {
            const float range = (float)(p.max - p.min);
            const int delta = (int)std::lround(gauss(seed) * a * range * 0.3f);
            v[id] = clampTo(v[id] + delta, p.min, p.max);
            break;
        }
        case ParamKind::Stepped:
            if (uniform(seed) < a * 0.25f) {
                if (id == Osc2Semi) {
                    static const int kIntervals[] = {0, 0, 7, 12, -12, 5, 19, 24, -5};
                    v[id] = kIntervals[next(seed) % (sizeof(kIntervals) / sizeof(kIntervals[0]))];
                } else if (id == Osc1Semi) {
                    static const int kIntervals[] = {0, 0, 0, 12, -12};
                    v[id] = kIntervals[next(seed) % (sizeof(kIntervals) / sizeof(kIntervals[0]))];
                }
            }
            break;
        case ParamKind::Choice:
            if (uniform(seed) < a * 0.2f) v[id] = p.min + (int)(next(seed) % (uint32_t)(p.max - p.min + 1));
            break;
        }
    }

    // ---- Keep it musical and audible ----
    v[AEnvAttack] = clampTo(v[AEnvAttack], 0, 100);
    v[AEnvRelease] = clampTo(v[AEnvRelease], 0, 110);
    if (v[AEnvSustain] < 30 && v[AEnvDecay] < 50) v[AEnvDecay] = 50 + (int)(next(seed) % 40);
    v[Resonance] = clampTo(v[Resonance], 0, 115);
    v[Resonance2] = clampTo(v[Resonance2], 0, 115);
    v[NoiseLevel] = clampTo(v[NoiseLevel], 0, 80);
    v[Drive] = clampTo(v[Drive], 0, 100);
    if (v[FilterMode] == kHP) v[Cutoff] = clampTo(v[Cutoff], 0, 90);
    else v[Cutoff] = clampTo(v[Cutoff], 30, 127);
    // A slow attack plus a short decay and no sustain would be silent.
    if (v[FEnvSustain] < 20 && v[FilterEnvAmt] > 50 && v[Cutoff] < 45) v[Cutoff] = 45;
    for (int slot = 0; slot < 3; ++slot) {
        const int dst = v[Mod1Dst + 3 * slot];
        if (dst == kDstPitch || dst == kDstOsc2Pitch)
            v[Mod1Amt + 3 * slot] = clampTo(v[Mod1Amt + 3 * slot], -24, 24); // no seasick pitch
        if (dst == kDstAmp) v[Mod1Amt + 3 * slot] = clampTo(v[Mod1Amt + 3 * slot], -40, 40);
    }
}

} // namespace pathogen
