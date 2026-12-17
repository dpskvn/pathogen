// SPDX-License-Identifier: MIT
// One synth voice: 2 oscillators + sub + noise -> saturation -> filter 1/2
// (off / serial / parallel / split) -> VCA.
//
// Everything slow (envelopes, LFOs, mod matrix, pitch, filter coefficients) is
// evaluated in control() once per kCtl samples. render() is the per-sample hot
// loop and only does oscillators, filters and amp with linear interpolation.
#pragma once

#include <cstdint>

#include "pathogen/DspUtil.h"
#include "pathogen/Envelope.h"
#include "pathogen/Params.h"
#include "pathogen/Spectral.h"

namespace pathogen {

// Oscillator shape morph. 0 = sine, 32 = triangle, 64 = saw, 127 = pulse.
// With a spectral wave selected, 0..64 morphs from that wave to saw instead.
// At most two waveforms are ever computed for one oscillator.
struct OscShape {
    int seg = 2;     // 0: sine->tri, 1: tri->saw, 2: saw->pulse, 3: spectral->saw
    float wA = 1.f;  // weight of the first waveform of the segment
    float wB = 0.f;  // weight of the second
    // Segment 3: the wave's mip levels L (ta) and L+1 (tb, null when one level
    // is enough), their sizes and the crossfade weight of tb. Set at control rate.
    const float* ta = nullptr;
    const float* tb = nullptr;
    float na = 0.f, nb = 0.f, w = 0.f;

    void set(float shape) {
        if (shape < 32.f) {
            seg = 0;
            wB = shape * (1.f / 32.f);
        } else if (shape < 64.f) {
            seg = 1;
            wB = (shape - 32.f) * (1.f / 32.f);
        } else {
            seg = 2;
            wB = (shape - 64.f) * (1.f / 63.f);
        }
        wA = 1.f - wB;
    }
};

struct Lfo {
    float phase = 0.f, hold = 0.f;

    float tick(float inc, int shape, Noise& rng) {
        phase += inc;
        if (phase >= 1.f) {
            phase -= (float)(int)phase;
            hold = rng.next();
        }
        return value(shape);
    }
    // Follows a phase computed elsewhere (beat sync); a new cycle re-samples S&H.
    float at(float p, int shape, Noise& rng) {
        if (p < phase) hold = rng.next();
        phase = p;
        return value(shape);
    }
    float value(int shape) const {
        switch (shape) {
        case kLfoSine: return sin01(phase);
        case kLfoTri: return 1.f - 4.f * std::fabs(phase - 0.5f); // -1 at 0, +1 at 0.5
        case kLfoSaw: return 1.f - 2.f * phase;                    // falling ramp
        case kLfoSquare: return phase < 0.5f ? 1.f : -1.f;
        default: return hold;
        }
    }
    void reset(Noise& rng) {
        phase = 0.f;
        hold = rng.next();
    }
};

// Values derived from the patch, shared by every voice. Recomputed by the
// Engine only when a parameter (or wheel/bend/pressure) actually moves.
// Per-voice modulation is applied on top of these in Voice::control().
struct VoiceShared {
    float sampleRate = 44100.f;
    float invSr = 1.f / 44100.f;
    float tickSeconds = kCtl / 44100.f;

    float shape1 = 64.f, shape2 = 64.f; // 0..127
    int wave1 = 0, wave2 = 0;           // 0 = classic, 1.. = spectral bank wave + 1
    const SpectralBank* bank = nullptr; // set by Engine::prepare
    float pw1 = 0.5f, pw2 = 0.5f;       // pulse width 0.5..0.98
    float osc1Semi = 0.f, osc2Semi = 0.f; // osc2 includes detune
    float fm = 0.f;
    bool sync = false;

    float balance = 0.5f; // 0 = osc 1 only, 1 = osc 2 only
    float gSub = 0.f;
    float noise = 0.f;    // 0..1
    bool subTri = false;
    float drive = 0.f;    // 0..1

    int filterMode = 0;
    int route = kRouteOff;
    float cutoffNote = 100.f;
    float reso1 = 0.f, reso2 = 0.f; // 0..1
    float cut2Offset = 0.f;         // semitones
    float f2Lp = 1.f, f2Bp = 0.f, f2Hp = 0.f; // filter 2 mode as output weights
    float filterBal = 0.5f;          // 0 = filter 1, 1 = filter 2 (parallel / split)
    float envAmt = 0.f;    // semitones at full envelope
    float keyTrack = 0.f;  // 1.0 = cutoff follows the keyboard 1:1
    float velFilter = 0.f; // semitones at full velocity swing

    EnvCoeffs fenv, aenv;
    float velAmp = 0.5f;

    float lfoInc = 0.f; // phase increment per control tick
    int lfoShape = 0;
    bool lfoKeySync = true;
    bool lfoBeat = false;     // beat sync: every voice uses lfoBeatPhase
    float lfoBeatPhase = 0.f; // 0..1, set by the engine every control tick
    float lfoPitch = 0.f;  // semitones
    float lfoCutoff = 0.f; // semitones
    float lfoPw = 0.f;
    float lfo2Inc = 0.f;
    int lfo2Shape = 0;
    bool lfo2KeySync = false;
    bool lfo2Beat = false;
    float lfo2BeatPhase = 0.f;

    // Mod matrix: amounts already scaled to destination units.
    int modSrc[3] = {0, 0, 0};
    int modDst[3] = {0, 0, 0};
    float modAmt[3] = {0.f, 0.f, 0.f};
    float modWheel = 0.f;   // 0..1
    float aftertouch = 0.f; // channel pressure 0..1

    float uniDetune = 0.f; // semitones between the outermost unison voices / 2
    float glideCoeff = 1.f;
    float bend = 0.f; // semitones
    float spread = 0.f;
};

class Voice {
public:
    void prepare(uint32_t seed, float panSide);
    // unisonPos: -1..1 position inside a unison stack (0 when not stacked).
    void noteOn(int note, float velocity, float fromPitch, bool retrigger, const VoiceShared& s);
    void setUnison(float unisonPos, float panSide, float gain) {
        uniPos_ = unisonPos;
        panSide_ = panSide;
        uniGain_ = gain;
    }
    void noteOff();
    void kill();
    void setPressure(float p) { pressure_ = p; }

    bool active() const { return !aenv_.idle(); }
    bool released() const { return aenv_.stage == Envelope::Release; }
    float level() const { return aenv_.value; }
    float currentPitch() const { return pitch_; }

    void control(const VoiceShared& s);
    void render(const VoiceShared& s, float* L, float* R, int n);

    int note = -1;
    bool gate = false;      // key is (logically) held
    bool sustained = false; // key released while the sustain pedal is down
    uint32_t age = 0;

private:
    template <int Mode, int Route>
    void renderT(const VoiceShared& s, float* L, float* R, int n);
    template <int Mode>
    void renderRoute(const VoiceShared& s, float* L, float* R, int n);

    // Oscillators
    float p1_ = 0.f, p2_ = 0.f, inc1_ = 0.f, inc2_ = 0.f;
    float pw1_ = 0.5f, pw2_ = 0.5f;
    bool subFlip_ = false;
    float prev2_ = 0.f; // osc 2 runs one sample late so hard sync can be band-limited
    Noise noise_;

    // Per-voice values after modulation (read by render)
    OscShape sh1_, sh2_;
    float fm_ = 0.f, g1_ = 0.7f, g2_ = 0.7f, gNoise_ = 0.f;
    bool driveOn_ = false;
    float driveGain_ = 1.f, driveMakeup_ = 1.f;

    // Filter 1: stage A is a fixed Butterworth pre-stage used only by LP24
    float a1_ = 0, a2_ = 0, a3_ = 0, k_ = 2, aa1_ = 0, aa2_ = 0, aa3_ = 0;
    float da1_ = 0, da2_ = 0, da3_ = 0, dk_ = 0, daa1_ = 0, daa2_ = 0, daa3_ = 0;
    float ic1_ = 0, ic2_ = 0, ic1a_ = 0, ic2a_ = 0;
    // Filter 2 (12 dB SVF)
    float b1_ = 0, b2_ = 0, b3_ = 0, kb_ = 2;
    float db1_ = 0, db2_ = 0, db3_ = 0, dkb_ = 0;
    float jc1_ = 0, jc2_ = 0;

    // Amp
    float amp_ = 0.f, ampStep_ = 0.f;
    float panSide_ = 0.f, panL_ = 1.f, panR_ = 1.f;
    float uniPos_ = 0.f, uniGain_ = 1.f;

    // Modulation
    Envelope fenv_, aenv_;
    Lfo lfo1_, lfo2_;
    float lfoRateMul_ = 1.f;
    float pitch_ = 60.f, targetPitch_ = 60.f;
    float velocity_ = 1.f;
    float random_ = 0.f;   // per-note random value
    float pressure_ = 0.f; // polyphonic aftertouch
    bool fresh_ = true;    // first control tick after starting from idle: no interpolation
};

} // namespace pathogen
