// SPDX-License-Identifier: MIT
// Analog-style exponential ADSR, evaluated at control rate.
#pragma once

#include <cmath>

#include "pathogen/DspUtil.h"

namespace pathogen {

struct EnvCoeffs {
    float attack = 1.f;  // one-pole coefficients per control tick
    float decay = 1.f;
    float release = 1.f;
    float sustain = 1.f; // level

    // Maps a 0..127 parameter to seconds (0.5 ms .. 10 s, exponential).
    static float paramToSeconds(float v) { return 0.0005f * std::pow(20000.f, v * (1.f / 127.f)); }

    // tickSeconds: duration of one control tick. tauDivisor: how many time
    // constants fit in the stage time.
    static float coeff(float seconds, float tickSeconds, float tauDivisor) {
        const float tau = seconds / tauDivisor;
        if (tau <= tickSeconds * 0.25f) return 1.f;
        return 1.f - std::exp(-tickSeconds / tau);
    }

    void set(float a, float d, float s, float r, float tickSeconds) {
        // Attack aims at 1.3 and stops at 1.0: ln(1.3 / 0.3) ≈ 1.466 time constants.
        attack = coeff(paramToSeconds(a), tickSeconds, 1.466f);
        decay = coeff(paramToSeconds(d), tickSeconds, 4.f);
        release = coeff(paramToSeconds(r), tickSeconds, 4.f);
        sustain = s * (1.f / 127.f);
    }
};

class Envelope {
public:
    enum Stage : unsigned char { Idle, Attack, Decay, Release };

    // Retriggers from the current level (no click on voice steal/legato retrigger).
    void gateOn() { stage = Attack; }
    void gateOff() {
        if (stage != Idle) stage = Release;
    }
    void reset() {
        stage = Idle;
        value = 0.f;
    }
    bool idle() const { return stage == Idle; }

    float tick(const EnvCoeffs& c) {
        switch (stage) {
        case Attack:
            value += (1.3f - value) * c.attack;
            if (value >= 1.f) {
                value = 1.f;
                stage = Decay;
            }
            break;
        case Decay:
            value += (c.sustain - value) * c.decay;
            break;
        case Release:
            value -= value * c.release;
            if (value < 1e-4f) {
                value = 0.f;
                stage = Idle;
            }
            break;
        case Idle:
            break;
        }
        return value;
    }

    float value = 0.f;
    Stage stage = Idle;
};

} // namespace pathogen
