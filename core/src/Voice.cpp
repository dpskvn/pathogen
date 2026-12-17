// SPDX-License-Identifier: MIT
#include "pathogen/Voice.h"

#include <cmath>

namespace pathogen {

namespace {

// ---- Band-limited waveforms (phase p in [0,1), increment dt) ----

inline float sawBl(float p, float dt) { return 2.f * p - 1.f - 2.f * polyBlep(p, dt); }

inline float pulseBl(float p, float dt, float pw) {
    float t = p - pw;
    if (t < 0.f) t += 1.f;
    const float v = (p < pw ? 1.f : -1.f) + 2.f * polyBlep(p, dt) - 2.f * polyBlep(t, dt);
    return v - (2.f * pw - 1.f); // remove DC so PWM does not thump the filter
}

inline float triBl(float p, float dt) {
    float t = p + 0.5f;
    if (t >= 1.f) t -= 1.f;
    // Peak at p=0 (slope +4 -> -4), trough at p=0.5 (slope -4 -> +4).
    return 4.f * std::fabs(p - 0.5f) - 1.f + 8.f * dt * (polyBlamp(t, dt) - polyBlamp(p, dt));
}

// 4-point Hermite interpolation; t points at sample i of a table with one guard
// sample before index 0 and two after the end, so i - 1 .. i + 2 never wrap.
inline float hermite(const float* t, float pos) {
    const int i = (int)pos;
    const float f = pos - (float)i;
    const float xm = t[i - 1], x0 = t[i], x1 = t[i + 1], x2 = t[i + 2];
    const float c1 = 0.5f * (x1 - xm);
    const float c2 = xm - 2.5f * x0 + 2.f * x1 - 0.5f * x2;
    const float c3 = 0.5f * (x2 - xm) + 1.5f * (x0 - x1);
    return ((c3 * f + c2) * f + c1) * f + x0;
}

// Spectral wave: mip level ta, crossfaded with tb.
inline float specRead(float p, const OscShape& s) {
    float v = hermite(s.ta, p * s.na);
    if (s.tb) v += s.w * (hermite(s.tb, p * s.nb) - v);
    return v;
}

inline float oscBl(float p, float dt, const OscShape& s, float pw) {
    switch (s.seg) {
    case 0: return s.wA * sin01(p) + s.wB * triBl(p, dt);
    case 1: return s.wA * triBl(p, dt) + s.wB * sawBl(p, dt);
    case 2: return s.wA * sawBl(p, dt) + s.wB * pulseBl(p, dt, pw);
    default: return s.wA * specRead(p, s) + s.wB * sawBl(p, dt);
    }
}

// Naive (non band-limited) value, used to size the hard-sync discontinuity.
inline float oscNaive(float p, const OscShape& s, float pw) {
    const float tri = 4.f * std::fabs(p - 0.5f) - 1.f;
    const float saw = 2.f * p - 1.f;
    const float pulse = (p < pw ? 1.f : -1.f) - (2.f * pw - 1.f);
    switch (s.seg) {
    case 0: return s.wA * sin01(p) + s.wB * tri;
    case 1: return s.wA * tri + s.wB * saw;
    case 2: return s.wA * saw + s.wB * pulse;
    default: return s.wA * specRead(p, s) + s.wB * saw;
    }
}

// Size of the step a free-running oscillator makes at its own phase wrap,
// which oscBl() already corrects for.
inline float naturalWrapStep(const OscShape& s) {
    switch (s.seg) {
    case 0: return 0.f;
    case 1:
    case 3: return s.wB * -2.f; // the spectral wave is periodic: only the saw steps
    default: return s.wA * -2.f + s.wB * 2.f;
    }
}

// Shape (0..127) for one oscillator. With a spectral wave and shape below 64
// this picks the wave's mip levels for the phase increment: level L keeps its
// top harmonic below 0.6 fs (what folds back lands above 0.4 fs, out of
// hearing), and the crossfade toward L+1 at the top of the octave keeps the
// output continuous across level changes. See design/spectral-waves.md.
inline void setShape(OscShape& o, float shape, int wave, float inc, const SpectralBank* bank) {
    if (wave <= 0 || !bank || shape >= 64.f) {
        o.set(shape);
        return;
    }
    o.seg = 3;
    o.wB = shape * (1.f / 64.f);
    o.wA = 1.f - o.wB;
    constexpr int kMaxLevel = SpectralBank::kLevels - 1;
    const float x = std::log2((inc > 1e-7f ? inc : 1e-7f) * (2.f * SpectralBank::kTopHarmonic / 1.2f));
    int L = (int)std::ceil(x);
    L = L < 0 ? 0 : (L > kMaxLevel ? kMaxLevel : L);
    // Crossfade toward L+1 over the top third of the octave only: below that one
    // level is read, which is most pitches (and half the table cost).
    constexpr float kFade = 1.f / 3.f;
    const float w = L == kMaxLevel ? 0.f : clampf((x - (float)L + kFade) * (1.f / kFade), 0.f, 1.f);
    const int wi = wave - 1;
    o.tb = nullptr;
    if (w > 63.f / 64.f) {
        o.ta = bank->table(wi, L + 1);
        o.na = (float)SpectralBank::levelSize(L + 1);
        return;
    }
    o.ta = bank->table(wi, L);
    o.na = (float)SpectralBank::levelSize(L);
    if (w >= 1.f / 64.f) {
        o.tb = bank->table(wi, L + 1);
        o.nb = (float)SpectralBank::levelSize(L + 1);
        o.w = w;
    }
}

struct SvfCoeffs {
    float a1, a2, a3;
};

inline SvfCoeffs svf(float g, float k) {
    const float a1 = 1.f / (1.f + g * (g + k));
    const float a2 = g * a1;
    return {a1, a2, g * a2};
}

inline float resoToK(float r) { return 2.f - 1.92f * clampf(r, 0.f, 1.f); }

constexpr float kButterworthK = 1.41421356f;

} // namespace

void Voice::prepare(uint32_t seed, float panSide) {
    noise_.s = seed ? seed : 1u;
    panSide_ = panSide;
    // Free-running LFOs start out of step with each other.
    lfo1_.phase = (noise_.next() + 1.f) * 0.5f;
    lfo2_.phase = (noise_.next() + 1.f) * 0.5f;
    kill();
}

void Voice::kill() {
    fenv_.reset();
    aenv_.reset();
    gate = false;
    sustained = false;
    note = -1;
    amp_ = ampStep_ = 0.f;
}

void Voice::noteOn(int n, float velocity, float fromPitch, bool retrigger, const VoiceShared& s) {
    const bool wasIdle = !active();
    note = n;
    velocity_ = velocity;
    targetPitch_ = (float)n;
    pitch_ = (s.glideCoeff < 1.f && fromPitch >= 0.f) ? fromPitch : (float)n;
    gate = true;
    sustained = false;

    if (retrigger || wasIdle) {
        fenv_.gateOn();
        aenv_.gateOn();
        if (s.lfoKeySync) lfo1_.reset(noise_);
        if (s.lfo2KeySync) lfo2_.reset(noise_);
        random_ = noise_.next();
        pressure_ = 0.f;
    }
    if (wasIdle) {
        ic1_ = ic2_ = ic1a_ = ic2a_ = jc1_ = jc2_ = 0.f;
        amp_ = ampStep_ = 0.f;
        prev2_ = 0.f;
        fenv_.value = 0.f;
        lfoRateMul_ = 1.f;
        // Analog-style: oscillators start at a random phase.
        p1_ = (noise_.next() + 1.f) * 0.5f;
        p2_ = (noise_.next() + 1.f) * 0.5f;
        fresh_ = true;
    }
}

void Voice::noteOff() {
    gate = false;
    sustained = false;
    fenv_.gateOff();
    aenv_.gateOff();
}

void Voice::control(const VoiceShared& s) {
    // ---- Sources ----
    const float fe = fenv_.tick(s.fenv);
    const float ae = aenv_.tick(s.aenv);
    // In beat sync the rate comes from the transport, so the LFO 1 Rate matrix destination does not apply.
    const float l1 = s.lfoBeat ? lfo1_.at(s.lfoBeatPhase, s.lfoShape, noise_)
                               : lfo1_.tick(s.lfoInc * lfoRateMul_, s.lfoShape, noise_);
    const float l2 = s.lfo2Beat ? lfo2_.at(s.lfo2BeatPhase, s.lfo2Shape, noise_) : lfo2_.tick(s.lfo2Inc, s.lfo2Shape, noise_);

    // ---- Mod matrix ----
    float m[kNumModDst] = {};
    for (int i = 0; i < 3; ++i) {
        const int d = s.modDst[i];
        if (d == kDstOff) continue;
        float src;
        switch (s.modSrc[i]) {
        case kSrcLfo1: src = l1; break;
        case kSrcLfo2: src = l2; break;
        case kSrcFEnv: src = fe; break;
        case kSrcAEnv: src = ae; break;
        case kSrcVelocity: src = velocity_; break;
        case kSrcKey: src = (pitch_ - 60.f) * (1.f / 60.f); break;
        case kSrcModWheel: src = s.modWheel; break;
        case kSrcAftertouch: src = s.aftertouch > pressure_ ? s.aftertouch : pressure_; break;
        case kSrcRandom: src = random_; break;
        default: src = 0.f; break;
        }
        m[d] += src * s.modAmt[i];
    }
    lfoRateMul_ = m[kDstLfo1Rate] != 0.f ? std::exp2(m[kDstLfo1Rate]) : 1.f;

    // ---- Pitch (glide is a one-pole lag at control rate) ----
    pitch_ += (targetPitch_ - pitch_) * s.glideCoeff;
    const float base = pitch_ + s.bend + l1 * s.lfoPitch + m[kDstPitch] + uniPos_ * s.uniDetune;
    inc1_ = clampf(noteToHz(base + s.osc1Semi) * s.invSr, 0.f, 0.45f);
    inc2_ = clampf(noteToHz(base + s.osc2Semi + m[kDstOsc2Pitch]) * s.invSr, 0.f, 0.45f);

    // ---- Oscillators and mixer ----
    setShape(sh1_, clampf(s.shape1 + m[kDstShape1], 0.f, 127.f), s.wave1, inc1_, s.bank);
    setShape(sh2_, clampf(s.shape2 + m[kDstShape2], 0.f, 127.f), s.wave2, inc2_, s.bank);
    const float pwMod = l1 * s.lfoPw + m[kDstPw];
    pw1_ = clampf(s.pw1 + pwMod, 0.02f, 0.98f);
    pw2_ = clampf(s.pw2 + pwMod, 0.02f, 0.98f);
    fm_ = clampf(s.fm + m[kDstFm], 0.f, 4.f);

    const float bal = clampf(s.balance + m[kDstBalance], 0.f, 1.f);
    g1_ = std::cos(bal * kPi * 0.5f);
    g2_ = std::sin(bal * kPi * 0.5f);
    const float nz = clampf(s.noise + m[kDstNoise], 0.f, 1.f);
    gNoise_ = nz * nz * 0.7f;
    const float d = clampf(s.drive + m[kDstDrive], 0.f, 1.f);
    driveOn_ = d > 0.001f;
    if (driveOn_) {
        driveGain_ = 1.f + 16.f * d * d;
        driveMakeup_ = 1.f / fastTanh(driveGain_);
    }

    // ---- Amp ----
    const float velGain = 1.f - s.velAmp * (1.f - velocity_);
    const float ampTarget = ae * velGain * uniGain_ * clampf(1.f + m[kDstAmp], 0.f, 2.f);

    // ---- Filters: cutoff in semitones, then Hz ----
    const float cutNote = s.cutoffNote + fe * s.envAmt + (pitch_ - 60.f) * s.keyTrack + l1 * s.lfoCutoff +
                          (velocity_ * 2.f - 1.f) * s.velFilter + m[kDstCutoff];
    const float maxHz = s.sampleRate * 0.45f;
    const float g = std::tan(kPi * clampf(noteToHz(cutNote), 16.f, maxHz) * s.invSr);
    const float k1 = resoToK(s.reso1 + m[kDstReso]);
    const SvfCoeffs c = svf(g, k1);
    const SvfCoeffs ca = svf(g, kButterworthK);
    SvfCoeffs c2 = {0.f, 0.f, 0.f};
    float k2 = 2.f;
    if (s.route != kRouteOff) {
        const float g2 = std::tan(kPi * clampf(noteToHz(cutNote + s.cut2Offset + m[kDstCutoff2]), 16.f, maxHz) * s.invSr);
        k2 = resoToK(s.reso2 + m[kDstReso]);
        c2 = svf(g2, k2);
    }

    // ---- Pan ----
    const float pan = clampf(panSide_ * s.spread + m[kDstPan], -1.f, 1.f);
    panL_ = std::sqrt(1.f - pan);
    panR_ = std::sqrt(1.f + pan);

    constexpr float inv = 1.f / kCtl;
    if (fresh_) {
        a1_ = c.a1; a2_ = c.a2; a3_ = c.a3; k_ = k1;
        aa1_ = ca.a1; aa2_ = ca.a2; aa3_ = ca.a3;
        b1_ = c2.a1; b2_ = c2.a2; b3_ = c2.a3; kb_ = k2;
        da1_ = da2_ = da3_ = dk_ = daa1_ = daa2_ = daa3_ = 0.f;
        db1_ = db2_ = db3_ = dkb_ = 0.f;
        fresh_ = false;
    } else {
        da1_ = (c.a1 - a1_) * inv; da2_ = (c.a2 - a2_) * inv; da3_ = (c.a3 - a3_) * inv;
        dk_ = (k1 - k_) * inv;
        daa1_ = (ca.a1 - aa1_) * inv; daa2_ = (ca.a2 - aa2_) * inv; daa3_ = (ca.a3 - aa3_) * inv;
        db1_ = (c2.a1 - b1_) * inv; db2_ = (c2.a2 - b2_) * inv; db3_ = (c2.a3 - b3_) * inv;
        dkb_ = (k2 - kb_) * inv;
    }
    ampStep_ = (ampTarget - amp_) * inv;
}

void Voice::render(const VoiceShared& s, float* L, float* R, int n) {
    switch (s.filterMode) {
    case kLP24: renderRoute<kLP24>(s, L, R, n); break;
    case kLP12: renderRoute<kLP12>(s, L, R, n); break;
    case kBP: renderRoute<kBP>(s, L, R, n); break;
    default: renderRoute<kHP>(s, L, R, n); break;
    }
}

template <int Mode>
void Voice::renderRoute(const VoiceShared& s, float* L, float* R, int n) {
    switch (s.route) {
    case kRouteSerial: renderT<Mode, kRouteSerial>(s, L, R, n); break;
    case kRouteParallel: renderT<Mode, kRouteParallel>(s, L, R, n); break;
    case kRouteSplit: renderT<Mode, kRouteSplit>(s, L, R, n); break;
    default: renderT<Mode, kRouteOff>(s, L, R, n); break;
    }
}

template <int Mode, int Route>
void Voice::renderT(const VoiceShared& s, float* L, float* R, int n) {
    // Pull state into locals so the compiler can keep it in registers.
    float p1 = p1_, p2 = p2_, prev2 = prev2_;
    const float inc1 = inc1_, inc2 = inc2_, pw1 = pw1_, pw2 = pw2_;
    bool subFlip = subFlip_;
    float a1 = a1_, a2 = a2_, a3 = a3_, k = k_, aa1 = aa1_, aa2 = aa2_, aa3 = aa3_;
    const float da1 = da1_, da2 = da2_, da3 = da3_, dk = dk_, daa1 = daa1_, daa2 = daa2_, daa3 = daa3_;
    float ic1 = ic1_, ic2 = ic2_, ic1a = ic1a_, ic2a = ic2a_;
    float b1 = b1_, b2 = b2_, b3 = b3_, kb = kb_;
    const float db1 = db1_, db2 = db2_, db3 = db3_, dkb = dkb_;
    float jc1 = jc1_, jc2 = jc2_;
    float amp = amp_;
    const float ampStep = ampStep_, panL = panL_, panR = panR_;

    const OscShape sh1 = sh1_, sh2 = sh2_;
    const float fm = fm_, g1 = g1_, g2 = g2_, gSub = s.gSub, gNoise = gNoise_;
    const bool sync = s.sync, subTri = s.subTri, driveOn = driveOn_;
    const float driveGain = driveGain_, driveMakeup = driveMakeup_;
    const float wrapStep2 = naturalWrapStep(sh2);
    const float subDt = inc1 * 0.5f;
    const float f2Lp = s.f2Lp, f2Bp = s.f2Bp, f2Hp = s.f2Hp;
    // Filter balance as gains (x2 so the centre position keeps unity level).
    const float w1 = 2.f * (1.f - s.filterBal), w2 = 2.f * s.filterBal;

    for (int i = 0; i < n; ++i) {
        // ---- Oscillator 1 + sub ----
        p1 += inc1;
        const bool wrap1 = p1 >= 1.f;
        if (wrap1) {
            p1 -= 1.f;
            subFlip = !subFlip;
        }
        const float o1 = oscBl(p1, inc1, sh1, pw1);

        float sub = 0.f;
        if (gSub > 0.f) {
            const float sp = 0.5f * (p1 + (subFlip ? 1.f : 0.f));
            if (subTri) {
                sub = triBl(sp, subDt);
            } else {
                float t = sp + 0.5f;
                if (t >= 1.f) t -= 1.f;
                sub = (sp < 0.5f ? 1.f : -1.f) + 2.f * polyBlep(sp, subDt) - 2.f * polyBlep(t, subDt);
            }
        }

        // ---- Oscillator 2 (FM from osc 1, optional hard sync) ----
        const float i2 = clampf(inc2 * (1.f + fm * o1), 0.f, 0.49f);
        float o2;
        if (sync && wrap1) {
            const float frac = inc1 > 0.f ? p1 / inc1 : 0.f; // samples since the reset
            float pe = p2 + i2 * (1.f - frac);
            if (pe >= 1.f) pe -= 1.f;
            const float h = oscNaive(0.f, sh2, pw2) - oscNaive(pe, sh2, pw2);
            p2 = i2 * frac;
            o2 = oscBl(p2, i2, sh2, pw2);
            const float x = 1.f - frac;
            o2 += (h - wrapStep2) * (-0.5f * x * x); // after-step residual
            prev2 += h * 0.5f * frac * frac;          // before-step residual, one sample back
        } else {
            p2 += i2;
            if (p2 >= 1.f) p2 -= 1.f;
            o2 = oscBl(p2, i2, sh2, pw2);
        }
        const float osc2Out = prev2;
        prev2 = o2;

        // ---- Mixer + saturation ----
        float nz = 0.f;
        if (gNoise > 0.f) nz = gNoise * noise_.next();
        float x, xb = 0.f; // xb: filter 2's own input in split mode
        if (Route == kRouteSplit) {
            x = g1 * o1 + gSub * sub + nz;
            xb = g2 * osc2Out;
            if (driveOn) {
                x = fastTanh(x * driveGain) * driveMakeup;
                xb = fastTanh(xb * driveGain) * driveMakeup;
            }
        } else {
            x = g1 * o1 + g2 * osc2Out + gSub * sub + nz;
            if (driveOn) x = fastTanh(x * driveGain) * driveMakeup;
        }
        if (Route == kRouteParallel) xb = x;

        // ---- Filter 1 (TPT state-variable, optional 4-pole cascade) ----
        float in1 = x;
        if (Mode == kLP24) {
            const float v3a = in1 - ic2a;
            const float v1a = aa1 * ic1a + aa2 * v3a;
            const float v2a = ic2a + aa2 * ic1a + aa3 * v3a;
            ic1a = 2.f * v1a - ic1a;
            ic2a = 2.f * v2a - ic2a;
            in1 = v2a;
        }
        const float v3 = in1 - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.f * v1 - ic1;
        ic2 = 2.f * v2 - ic2;
        float y;
        if (Mode == kLP24 || Mode == kLP12) y = v2;
        else if (Mode == kBP) y = v1;
        else y = in1 - k * v1 - v2;

        // ---- Filter 2 (12 dB SVF, mode as output weights) ----
        if (Route != kRouteOff) {
            const float in2 = (Route == kRouteSerial) ? y : xb;
            const float u3 = in2 - jc2;
            const float u1 = b1 * jc1 + b2 * u3;
            const float u2 = jc2 + b2 * jc1 + b3 * u3;
            jc1 = 2.f * u1 - jc1;
            jc2 = 2.f * u2 - jc2;
            const float y2 = f2Lp * u2 + f2Bp * u1 + f2Hp * (in2 - kb * u1 - u2);
            y = (Route == kRouteSerial) ? y2 : (w1 * y + w2 * y2) * 0.5f;
            b1 += db1; b2 += db2; b3 += db3; kb += dkb;
        }

        a1 += da1; a2 += da2; a3 += da3; k += dk;
        if (Mode == kLP24) { aa1 += daa1; aa2 += daa2; aa3 += daa3; }

        // ---- Amp + pan ----
        y *= amp;
        amp += ampStep;
        L[i] += y * panL;
        R[i] += y * panR;
    }

    p1_ = p1; p2_ = p2; prev2_ = prev2; subFlip_ = subFlip;
    a1_ = a1; a2_ = a2; a3_ = a3; k_ = k; aa1_ = aa1; aa2_ = aa2; aa3_ = aa3;
    ic1_ = ic1; ic2_ = ic2; ic1a_ = ic1a; ic2a_ = ic2a;
    b1_ = b1; b2_ = b2; b3_ = b3; kb_ = kb; jc1_ = jc1; jc2_ = jc2;
    amp_ = amp;
}

} // namespace pathogen
