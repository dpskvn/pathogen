// SPDX-License-Identifier: MIT
#include "pathogen/Engine.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "pathogen/Mutate.h"
#include "pathogen/Presets.h"

namespace pathogen {

namespace {
// Pan positions for voices, alternating sides so chords spread out evenly.
constexpr float kPanSides[Engine::kMaxVoices] = {-1.f,   1.f,    -0.5f,  0.5f,  -0.75f, 0.75f,
                                                 -0.25f, 0.25f,  -0.9f,  0.9f,  -0.4f,  0.4f,
                                                 -0.65f, 0.65f,  -0.15f, 0.15f};
constexpr float kSmoothCoeff = 0.15f; // per control tick (~2.4 ms time constant at 44.1 kHz)
constexpr int kArpStepsPerBeat[6] = {1, 2, 3, 4, 6, 8}; // 1/4 1/8 1/8T 1/16 1/16T 1/32
constexpr float kDelayBeats[7] = {0.25f, 1.f / 3.f, 0.5f, 0.75f, 1.f, 1.5f, 2.f};
constexpr float kDelayMaxSeconds = 2.f;

// Full-scale mod matrix amount, in each destination's own units.
constexpr float kModRange[kNumModDst] = {
    0.f,   // Off
    24.f,  // Pitch (semitones, squared curve)
    24.f,  // Osc 2 pitch (semitones, squared curve)
    64.f,  // Shape 1 (shape units)
    64.f,  // Shape 2
    0.48f, // Pulse width
    3.f,   // FM index
    1.f,   // Osc balance
    60.f,  // Cutoff (semitones)
    1.f,   // Resonance
    48.f,  // Filter 2 offset (semitones)
    1.f,   // Saturation
    1.f,   // Noise level
    1.f,   // Amp (tremolo)
    1.f,   // Pan
    4.f,   // LFO 1 rate (octaves)
};
} // namespace

Engine::Engine() {
    resetToDefaults();
    prepare(44100.f);
}

void Engine::prepare(float sampleRate) {
    sampleRate_ = sampleRate > 1000.f ? sampleRate : 44100.f;
    shared_.sampleRate = sampleRate_;
    shared_.invSr = 1.f / sampleRate_;
    shared_.tickSeconds = kCtl / sampleRate_;
    shared_.bank = &SpectralBank::instance(); // generated on the first prepare()
    dcCoeff_ = 1.f - 2.f * kPi * 8.f / sampleRate_; // ~8 Hz high-pass
    dcXL_ = dcYL_ = dcXR_ = dcYR_ = 0.f;
    for (int i = 0; i < kMaxVoices; ++i) voices_[i].prepare(0x1234567u * (uint32_t)(i + 1), kPanSides[i]);
    for (int i = 0; i < kNumParams; ++i) smooth_[i] = target_[i];
    chorus_.prepare(sampleRate_);
    delay_.prepare(sampleRate_, kDelayMaxSeconds);
    stackSize_ = 0;
    ctlCountdown_ = 0;
    arpHeldCount_ = arpKeysDown_ = arpPatternLen_ = 0;
    arpRunning_ = false;
    arpNote_ = -1;
    dirty_ = true;
    updateShared();
    masterGain_ = masterTarget_;
}

void Engine::setPolyphony(int voices) {
    voices = voices < 1 ? 1 : (voices > kMaxVoices ? kMaxVoices : voices);
    for (int i = voices; i < polyphony_; ++i) voices_[i].kill();
    polyphony_ = voices;
}

void Engine::resetToDefaults() {
    for (int i = 0; i < kNumParams; ++i) {
        base_[i] = params_[i] = kParamInfo[i].def;
        target_[i] = smooth_[i] = (float)params_[i];
        strain_[i] = kParamInfo[i].def;
    }
    hasStrain_ = false;
    infectLoaded_ = -1;
    refreshEffective();
    dirty_ = true;
}

void Engine::setParam(int id, int value) {
    if (id < 0 || id >= kNumParams) return;
    value = clampParam(id, value);
    if (base_[id] == value) return;
    base_[id] = value;
    if (id == InfectTarget || id == StrainSource || id == Infect) refreshEffective();
    else applyEffective(id);
}

void Engine::captureStrain() { setCapturedStrain(base_); }

void Engine::setCapturedStrain(const int* values) {
    hasStrain_ = values != nullptr;
    for (int i = 0; i < kNumParams; ++i) strain_[i] = values ? clampParam(i, values[i]) : kParamInfo[i].def;
    infectLoaded_ = -1;
    refreshEffective();
}

void Engine::mutate() {
    int v[kNumParams];
    for (int i = 0; i < kNumParams; ++i) v[i] = base_[i];
    mutateValues(v, base_[MutateDepth], mutateSeed_);
    for (int i = 0; i < kNumParams; ++i) setParam(i, v[i]);
}

void Engine::refreshEffective() {
    // Without a captured strain, "Captured" falls back to the bank.
    const int want = (base_[StrainSource] == 1 && hasStrain_) ? kInfectCaptured : base_[InfectTarget];
    if (infectLoaded_ != want) {
        if (want == kInfectCaptured)
            for (int i = 0; i < kNumParams; ++i) infectVals_[i] = strain_[i];
        else presetValues(want, infectVals_); // a table lookup, no allocation
        infectLoaded_ = want;
    }
    for (int i = 0; i < kNumParams; ++i) applyEffective(i);
}

// Computes the effective value of one parameter (base blended toward the
// Infect target) and applies side effects when it changes.
void Engine::applyEffective(int id) {
    const float t = base_[Infect] * (1.f / 127.f);
    float f = (float)base_[id];
    int value = base_[id];
    if (t > 0.f && isMorphable(id)) {
        const int b = infectVals_[id];
        if (kParamInfo[id].kind == ParamKind::Continuous) {
            f = f + ((float)b - f) * t;
            value = (int)std::lround(f);
        } else if (t >= 0.5f) {
            value = b;
            f = (float)b;
        }
    }
    target_[id] = f;
    if (kParamInfo[id].kind != ParamKind::Continuous) smooth_[id] = f;
    dirty_ = true;
    if (params_[id] == value) return;
    const int old = params_[id];
    params_[id] = value;

    switch (id) {
    case VoiceMode:
    case Unison:
        // Voice layout changes: release what is sounding (the arp keeps its notes).
        for (int i = 0; i < kMaxVoices; ++i)
            if (voices_[i].active()) voices_[i].noteOff();
        stackSize_ = 0;
        arpNote_ = -1;
        break;
    case ArpMode:
        if (value == kArpOff || old == kArpOff) {
            arpStop();
            arpHeldCount_ = arpKeysDown_ = 0;
            arpPatternLen_ = 0;
        } else {
            arpRebuild();
        }
        break;
    case ArpOctaves: arpRebuild(); break;
    case ArpHold:
        if (value == 0 && arpKeysDown_ == 0) { // release a latched chord
            arpHeldCount_ = 0;
            arpRebuild();
            arpStop();
        }
        break;
    default: break;
    }
}

// ---------------------------------------------------------------------------
// Derived parameters

void Engine::updateShared() {
    VoiceShared& s = shared_;
    const float* v = smooth_;
    auto uni = [&](int id) { return v[id] * (1.f / 127.f); };               // 0..1
    auto bi = [&](int id) { return clampf(v[id] * (1.f / 64.f), -1.f, 1.f); }; // -1..1

    s.shape1 = v[Osc1Shape];
    s.shape2 = v[Osc2Shape];
    s.wave1 = params_[Osc1Wave];
    s.wave2 = params_[Osc2Wave];
    s.pw1 = 0.5f + 0.48f * uni(Osc1Pw);
    s.pw2 = 0.5f + 0.48f * uni(Osc2Pw);
    s.osc1Semi = (float)params_[Osc1Semi];
    const float det = uni(Osc2Detune);
    s.osc2Semi = (float)params_[Osc2Semi] + det * det; // up to +1 semitone, fine near zero
    const float fm = uni(Osc2Fm);
    s.fm = fm * fm * 3.f;
    s.sync = params_[Osc2Sync] != 0;

    s.balance = (v[OscBalance] + 64.f) * (1.f / 127.f);
    s.gSub = uni(SubLevel) * 0.8f;
    s.noise = uni(NoiseLevel);
    s.subTri = params_[SubShape] != 0;
    s.drive = uni(Drive);

    s.filterMode = params_[FilterMode];
    s.route = params_[FilterRoute];
    s.cutoffNote = 3.f + v[Cutoff] * (132.f / 127.f); // ~10 Hz .. ~20 kHz
    s.reso1 = uni(Resonance);
    s.reso2 = uni(Resonance2);
    s.cut2Offset = v[Cutoff2] * 0.75f; // +-48 semitones
    switch (params_[Filter2Mode]) {
    case kF2HP: s.f2Lp = 0.f; s.f2Bp = 0.f; s.f2Hp = 1.f; break;
    case kF2BP: s.f2Lp = 0.f; s.f2Bp = 1.f; s.f2Hp = 0.f; break;
    case kF2Notch: s.f2Lp = 1.f; s.f2Bp = 0.f; s.f2Hp = 1.f; break;
    default: s.f2Lp = 1.f; s.f2Bp = 0.f; s.f2Hp = 0.f; break;
    }
    s.filterBal = (v[FilterBalance] + 64.f) * (1.f / 127.f);
    s.envAmt = bi(FilterEnvAmt) * 72.f;
    s.keyTrack = bi(KeyTrack);
    s.velFilter = bi(VelFilter) * 36.f;

    s.fenv.set(v[FEnvAttack], v[FEnvDecay], v[FEnvSustain], v[FEnvRelease], s.tickSeconds);
    s.aenv.set(v[AEnvAttack], v[AEnvDecay], v[AEnvSustain], v[AEnvRelease], s.tickSeconds);
    s.velAmp = uni(VelAmp);

    s.lfoInc = 0.02f * std::pow(2000.f, uni(LfoRate)) * s.tickSeconds; // 0.02 .. 40 Hz
    s.lfoShape = params_[LfoShape];
    s.lfoKeySync = params_[LfoSync] == kLfoKey;
    s.lfoBeat = params_[LfoSync] == kLfoBeat;
    const float lp = uni(LfoPitch);
    s.lfoPitch = lp * lp * 12.f + modWheel_ * 0.5f; // mod wheel adds vibrato
    s.lfoCutoff = bi(LfoCutoff) * 48.f;
    s.lfoPw = uni(LfoPw) * 0.45f;
    s.lfo2Inc = 0.02f * std::pow(2000.f, uni(Lfo2Rate)) * s.tickSeconds;
    s.lfo2Shape = params_[Lfo2Shape];
    s.lfo2KeySync = params_[Lfo2Sync] == kLfoKey;
    s.lfo2Beat = params_[Lfo2Sync] == kLfoBeat;

    for (int i = 0; i < 3; ++i) {
        const int dst = params_[Mod1Dst + 3 * i];
        const float a = bi(Mod1Amt + 3 * i);
        s.modSrc[i] = params_[Mod1Src + 3 * i];
        s.modDst[i] = s.modSrc[i] == kSrcOff ? kDstOff : dst;
        // Pitch destinations use a squared curve so small amounts give fine vibrato.
        const bool pitch = dst == kDstPitch || dst == kDstOsc2Pitch;
        s.modAmt[i] = (pitch ? a * std::fabs(a) : a) * kModRange[dst];
    }
    s.modWheel = modWheel_;
    s.aftertouch = pressure_;

    const float ud = uni(UnisonDetune);
    s.uniDetune = ud * ud * 0.6f; // outermost voices up to +-0.6 semitones
    if (v[Glide] < 0.5f) {
        s.glideCoeff = 1.f;
    } else {
        const float seconds = 0.003f * std::pow(1000.f, uni(Glide)); // 3 ms .. 3 s
        s.glideCoeff = EnvCoeffs::coeff(seconds, s.tickSeconds, 3.f);
    }
    s.bend = bend_ * (float)params_[BendRange];
    s.spread = uni(PanSpread);

    const float vol = uni(Volume);
    masterTarget_ = 0.5f * vol * vol;
    dirty_ = false;
}

void Engine::controlTick() {
    // Smooth continuous parameters so knob steps never zipper.
    for (int i = 0; i < kNumParams; ++i) {
        const float target = target_[i];
        const float diff = target - smooth_[i];
        if (diff != 0.f) {
            if (std::fabs(diff) < 0.01f) smooth_[i] = target;
            else smooth_[i] += diff * kSmoothCoeff;
            dirty_ = true;
        }
    }
    if (dirty_) updateShared();

    masterGain_ += (masterTarget_ - masterGain_) * kSmoothCoeff;

    arpTick();
    lfoBeatTick();

    for (int i = 0; i < polyphony_; ++i)
        if (voices_[i].active()) voices_[i].control(shared_);
}

// Beat-synced LFO phases: from the transport while it runs, otherwise carried
// on at the tempo (and snapped back to the grid when the transport restarts).
void Engine::lfoBeatTick() {
    const int sync[2] = {LfoSync, Lfo2Sync}, div[2] = {LfoDiv, Lfo2Div};
    for (int k = 0; k < 2; ++k) {
        if (params_[sync[k]] != kLfoBeat) continue;
        const double cycle = (double)kLfoDivBeats[params_[div[k]]];
        double ph;
        if (beat_ >= 0.0) {
            ph = beat_ / cycle;
        } else {
            ph = lfoBeatPhase_[k] + (double)kCtl * (double)tempo_ / (60.0 * (double)sampleRate_ * cycle);
        }
        ph -= std::floor(ph);
        lfoBeatPhase_[k] = ph;
        (k == 0 ? shared_.lfoBeatPhase : shared_.lfo2BeatPhase) = (float)ph;
    }
}

void Engine::process(float* L, float* R, int n) {
    std::memset(L, 0, sizeof(float) * (size_t)n);
    std::memset(R, 0, sizeof(float) * (size_t)n);

    int done = 0;
    while (done < n) {
        if (ctlCountdown_ == 0) {
            controlTick();
            ctlCountdown_ = kCtl;
        }
        const int len = (n - done) < ctlCountdown_ ? (n - done) : ctlCountdown_;
        for (int i = 0; i < polyphony_; ++i)
            if (voices_[i].active()) voices_[i].render(shared_, L + done, R + done, len);
        done += len;
        ctlCountdown_ -= len;
        if (beat_ >= 0.0) beat_ += (double)len * (double)tempo_ / (60.0 * (double)sampleRate_);
    }

    // DC blocker (sync and asymmetric waves carry DC) and master gain.
    const float g = masterGain_, r = dcCoeff_;
    float xl = dcXL_, yl = dcYL_, xr = dcXR_, yr = dcYR_;
    for (int i = 0; i < n; ++i) {
        yl = L[i] - xl + r * yl;
        xl = L[i];
        yr = R[i] - xr + r * yr;
        xr = R[i];
        L[i] = yl * g;
        R[i] = yr * g;
    }
    dcXL_ = xl; dcYL_ = yl; dcXR_ = xr; dcYR_ = yr;

    // Effects
    const float* v = smooth_;
    chorus_.process(L, R, n, 0.05f * std::pow(100.f, v[ChorusRate] * (1.f / 127.f)), v[ChorusDepth] * (1.f / 127.f),
                    v[ChorusMix] * (1.f / 127.f));
    const float delaySamples = kDelayBeats[params_[DelayTime]] * 60.f / tempo_ * sampleRate_;
    const float toneHz = 500.f * std::pow(36.f, v[DelayTone] * (1.f / 127.f));
    delay_.process(L, R, n, delaySamples, v[DelayFeedback] * (0.95f / 127.f),
                   1.f - std::exp(-2.f * kPi * toneHz / sampleRate_), v[DelayMix] * (0.7f / 127.f));

    // Soft clip
    for (int i = 0; i < n; ++i) {
        L[i] = fastTanh(L[i]);
        R[i] = fastTanh(R[i]);
    }
}

int Engine::activeVoices() const {
    int count = 0;
    for (int i = 0; i < polyphony_; ++i) count += voices_[i].active() ? 1 : 0;
    return count;
}

// ---------------------------------------------------------------------------
// MIDI-level input

void Engine::noteOn(int note, int velocity) {
    if (note < 0 || note > 127) return;
    if (velocity <= 0) {
        noteOff(note);
        return;
    }
    const float vel = velocity * (1.f / 127.f);
    if (params_[ArpMode] != kArpOff) arpNoteOn(note, vel);
    else voiceNoteOn(note, vel);
}

void Engine::noteOff(int note) {
    if (note < 0 || note > 127) return;
    if (params_[ArpMode] != kArpOff) arpNoteOff(note);
    else voiceNoteOff(note);
}

void Engine::sustainPedal(bool down) {
    sustain_ = down;
    if (down) return;
    for (int i = 0; i < polyphony_; ++i)
        if (voices_[i].sustained) voices_[i].noteOff();
}

void Engine::pitchBend(int value) {
    bend_ = value * (1.f / 8192.f);
    dirty_ = true;
}

void Engine::modWheel(int value) {
    modWheel_ = value * (1.f / 127.f);
    dirty_ = true;
}

void Engine::channelPressure(int value) {
    pressure_ = value * (1.f / 127.f);
    dirty_ = true;
}

void Engine::polyPressure(int note, int value) {
    for (int i = 0; i < polyphony_; ++i)
        if (voices_[i].note == note && voices_[i].active()) voices_[i].setPressure(value * (1.f / 127.f));
}

void Engine::allNotesOff() {
    arpStop();
    arpHeldCount_ = arpKeysDown_ = arpPatternLen_ = 0;
    stackSize_ = 0;
    sustain_ = false;
    for (int i = 0; i < kMaxVoices; ++i)
        if (voices_[i].active()) voices_[i].noteOff();
}

void Engine::allSoundOff() {
    // The delay tail is left to ring out: clearing a 1 MB buffer here would be
    // unbounded work on the audio thread.
    arpStop();
    arpHeldCount_ = arpKeysDown_ = arpPatternLen_ = 0;
    stackSize_ = 0;
    sustain_ = false;
    for (int i = 0; i < kMaxVoices; ++i) voices_[i].kill();
}

void Engine::setTempo(float bpm) { tempo_ = clampf(bpm, 20.f, 400.f); }

// ---------------------------------------------------------------------------
// Voice layer

int Engine::unisonCount() const {
    const int n = params_[Unison];
    return n < polyphony_ ? n : polyphony_;
}

void Engine::setupUnison(Voice& v, int voiceIndex, int k, int count) {
    if (count <= 1) {
        // Single voice: poly voices keep their own spread position, mono is centred.
        v.setUnison(0.f, params_[VoiceMode] == kPoly ? kPanSides[voiceIndex] : 0.f, 1.f);
        return;
    }
    const float pos = -1.f + 2.f * (float)k / (float)(count - 1);
    v.setUnison(pos, pos, 1.f / std::sqrt((float)count));
}

int Engine::allocVoices(int note, int count, int* out) {
    uint32_t used = 0;
    int c = 0;
    // Same key again: reuse its voices.
    for (int i = 0; i < polyphony_ && c < count; ++i)
        if (voices_[i].active() && voices_[i].note == note) {
            out[c++] = i;
            used |= 1u << i;
        }
    for (int i = 0; i < polyphony_ && c < count; ++i)
        if (!voices_[i].active() && !(used & (1u << i))) {
            out[c++] = i;
            used |= 1u << i;
        }
    // Steal: the quietest released voice, else the oldest held one.
    while (c < count) {
        int best = -1;
        float bestLevel = 2.f;
        for (int i = 0; i < polyphony_; ++i)
            if (!(used & (1u << i)) && voices_[i].released() && voices_[i].level() < bestLevel) {
                bestLevel = voices_[i].level();
                best = i;
            }
        if (best < 0)
            for (int i = 0; i < polyphony_; ++i)
                if (!(used & (1u << i)) && (best < 0 || voices_[i].age < voices_[best].age)) best = i;
        if (best < 0) break;
        out[c++] = best;
        used |= 1u << best;
    }
    return c;
}

void Engine::voiceNoteOn(int note, float vel) {
    if (dirty_) updateShared(); // glide/LFO sync must reflect the latest patch
    if (params_[VoiceMode] != kPoly) {
        monoNoteOn(note, vel);
        return;
    }
    int idx[Engine::kMaxVoices];
    const int n = allocVoices(note, unisonCount(), idx);
    for (int k = 0; k < n; ++k) {
        Voice& v = voices_[idx[k]];
        v.age = ++ageCounter_;
        setupUnison(v, idx[k], k, n);
        v.noteOn(note, vel, lastPitch_, true, shared_);
    }
    lastPitch_ = (float)note;
}

void Engine::voiceNoteOff(int note) {
    if (params_[VoiceMode] != kPoly) {
        monoNoteOff(note);
        return;
    }
    for (int i = 0; i < polyphony_; ++i) {
        Voice& v = voices_[i];
        if (v.gate && v.note == note) {
            if (sustain_ && !arpRunning_) v.sustained = true;
            else v.noteOff();
        }
    }
}

void Engine::monoNoteOn(int note, float vel) {
    // Move the note to the top of the stack.
    int w = 0;
    for (int r = 0; r < stackSize_; ++r)
        if (stack_[r] != note) {
            stack_[w] = stack_[r];
            stackVel_[w] = stackVel_[r];
            ++w;
        }
    stackSize_ = w;
    if (stackSize_ == 16) { // drop the oldest
        std::memmove(stack_, stack_ + 1, sizeof(int) * 15);
        std::memmove(stackVel_, stackVel_ + 1, sizeof(float) * 15);
        --stackSize_;
    }
    stack_[stackSize_] = note;
    stackVel_[stackSize_] = vel;
    ++stackSize_;

    const int n = unisonCount();
    const bool legato = params_[VoiceMode] == kLegato && voices_[0].active() && voices_[0].gate;
    for (int k = 0; k < n; ++k) {
        Voice& v = voices_[k];
        const float from = v.active() ? v.currentPitch() : lastPitch_;
        v.age = ++ageCounter_;
        setupUnison(v, k, k, n);
        v.noteOn(note, vel, from, !legato, shared_);
    }
    lastPitch_ = (float)note;
}

void Engine::monoNoteOff(int note) {
    int w = 0;
    for (int r = 0; r < stackSize_; ++r)
        if (stack_[r] != note) {
            stack_[w] = stack_[r];
            stackVel_[w] = stackVel_[r];
            ++w;
        }
    stackSize_ = w;

    if (voices_[0].note != note || !voices_[0].gate) return;
    const int n = unisonCount();
    for (int k = 0; k < n; ++k) {
        Voice& v = voices_[k];
        if (stackSize_ > 0) {
            // Fall back to the previously held key without retriggering.
            v.noteOn(stack_[stackSize_ - 1], stackVel_[stackSize_ - 1], v.currentPitch(), false, shared_);
        } else if (sustain_ && !arpRunning_) {
            v.sustained = true;
        } else {
            v.noteOff();
        }
    }
    if (stackSize_ > 0) lastPitch_ = (float)stack_[stackSize_ - 1];
}

// ---------------------------------------------------------------------------
// Arpeggiator

void Engine::arpNoteOn(int note, float vel) {
    ++arpKeysDown_;
    // With hold, the first key of a new gesture replaces the latched chord.
    if (params_[ArpHold] && arpKeysDown_ == 1) arpHeldCount_ = 0;

    bool found = false;
    for (int i = 0; i < arpHeldCount_; ++i)
        if (arpHeld_[i] == note) {
            arpHeldVel_[i] = vel;
            found = true;
        }
    if (!found) {
        if (arpHeldCount_ == kArpMaxHeld) { // drop the oldest
            std::memmove(arpHeld_, arpHeld_ + 1, sizeof(int) * (kArpMaxHeld - 1));
            std::memmove(arpHeldVel_, arpHeldVel_ + 1, sizeof(float) * (kArpMaxHeld - 1));
            --arpHeldCount_;
        }
        arpHeld_[arpHeldCount_] = note;
        arpHeldVel_[arpHeldCount_] = vel;
        ++arpHeldCount_;
    }
    arpRebuild();
    if (!arpRunning_) {
        arpRunning_ = true;
        arpStep_ = 0;
        arpToNext_ = 0.f; // free-running: first step on the next control tick
        arpWaitGrid_ = true;
    }
}

void Engine::arpNoteOff(int note) {
    if (arpKeysDown_ > 0) --arpKeysDown_;
    if (params_[ArpHold]) return;
    int w = 0;
    for (int r = 0; r < arpHeldCount_; ++r)
        if (arpHeld_[r] != note) {
            arpHeld_[w] = arpHeld_[r];
            arpHeldVel_[w] = arpHeldVel_[r];
            ++w;
        }
    arpHeldCount_ = w;
    arpRebuild();
    if (arpHeldCount_ == 0) arpStop();
}

void Engine::arpStop() {
    if (arpNote_ >= 0) voiceNoteOff(arpNote_);
    arpNote_ = -1;
    arpRunning_ = false;
}

void Engine::arpRebuild() {
    const int mode = params_[ArpMode];
    int base[kArpMaxHeld];
    float baseVel[kArpMaxHeld];
    const int n = arpHeldCount_;
    for (int i = 0; i < n; ++i) {
        base[i] = arpHeld_[i];
        baseVel[i] = arpHeldVel_[i];
    }
    if (mode != kArpOrder) { // insertion sort by pitch
        for (int i = 1; i < n; ++i) {
            const int b = base[i];
            const float bv = baseVel[i];
            int j = i - 1;
            while (j >= 0 && base[j] > b) {
                base[j + 1] = base[j];
                baseVel[j + 1] = baseVel[j];
                --j;
            }
            base[j + 1] = b;
            baseVel[j + 1] = bv;
        }
    }
    int len = 0;
    const int octaves = params_[ArpOctaves];
    for (int o = 0; o < octaves; ++o)
        for (int i = 0; i < n; ++i) {
            const int note = base[i] + 12 * o;
            if (note > 127) continue;
            arpPattern_[len] = note;
            arpPatternVel_[len] = baseVel[i];
            ++len;
        }
    if (mode == kArpDown) {
        for (int i = 0, j = len - 1; i < j; ++i, --j) {
            const int t = arpPattern_[i];
            arpPattern_[i] = arpPattern_[j];
            arpPattern_[j] = t;
            const float tv = arpPatternVel_[i];
            arpPatternVel_[i] = arpPatternVel_[j];
            arpPatternVel_[j] = tv;
        }
    } else if (mode == kArpUpDown && len > 2) {
        const int up = len;
        for (int i = up - 2; i >= 1; --i) {
            arpPattern_[len] = arpPattern_[i];
            arpPatternVel_[len] = arpPatternVel_[i];
            ++len;
        }
    }
    arpPatternLen_ = len;
}

void Engine::arpTick() {
    if (!arpRunning_) return;
    arpToOff_ -= (float)kCtl;
    arpToNext_ -= (float)kCtl;
    if (arpNote_ >= 0 && arpToOff_ <= 0.f) {
        voiceNoteOff(arpNote_);
        arpNote_ = -1;
    }
    const int perBeat = kArpStepsPerBeat[params_[ArpRate]];
    const float stepLen = sampleRate_ * 60.f / (tempo_ * (float)perBeat);
    const float swing = smooth_[ArpSwing] * (0.5f / 127.f); // up to 75/25

    if (beat_ < 0.0) { // free-running
        arpWaitGrid_ = true; // re-align when the transport starts
        if (arpToNext_ > 0.f) return;
        // -arpToNext_ is how far past the step boundary this tick is; carrying it keeps time exact.
        arpFire(stepLen * ((arpStep_ & 1) ? (1.f - swing) : (1.f + swing)), -arpToNext_);
        return;
    }

    // On the grid: steps come in pairs of 2/perBeat beats; swing delays the
    // second step of each pair.
    const double pairs = beat_ * (double)perBeat * 0.5;
    const double pair = std::floor(pairs);
    const double inPair = (pairs - pair) * 2.0; // 0..2, in steps
    const bool odd = inPair >= 1.0 + swing;
    const long long step = (long long)pair * 2 + (odd ? 1 : 0);
    const double span = odd ? 1.0 - swing : 1.0 + swing; // this step's length, in steps
    const double into = (inPair - (odd ? 1.0 + swing : 0.0)) / span; // 0..1 through it
    if (arpWaitGrid_) {
        // A key pressed early in a step plays at once; later, it waits for the next one.
        arpWaitGrid_ = false;
        arpGridStep_ = step;
        if (into > 0.25) return;
    } else if (step == arpGridStep_) {
        return;
    }
    arpGridStep_ = step;
    const float thisLen = stepLen * (float)span;
    arpFire(thisLen, thisLen * (float)into);
}

// Plays the next pattern note for a step of `stepSamples`, `elapsedSamples`
// of which have already passed.
void Engine::arpFire(float stepSamples, float elapsedSamples) {
    if (arpPatternLen_ == 0) {
        arpStop();
        return;
    }
    if (arpNote_ >= 0) {
        voiceNoteOff(arpNote_);
        arpNote_ = -1;
    }
    int idx;
    if (params_[ArpMode] == kArpRandom) {
        idx = (int)((arpRng_.next() + 1.f) * 0.5f * (float)arpPatternLen_);
        if (idx >= arpPatternLen_) idx = arpPatternLen_ - 1;
    } else {
        idx = arpStep_ % arpPatternLen_;
    }
    arpNote_ = arpPattern_[idx];
    voiceNoteOn(arpNote_, arpPatternVel_[idx]);

    const float gate = stepSamples * (0.05f + 0.95f * smooth_[ArpGate] * (1.f / 127.f));
    arpToOff_ = std::max(gate - elapsedSamples, 0.05f * stepSamples);
    arpToNext_ = stepSamples - elapsedSamples; // where free-running continues from
    if (arpToNext_ < 0.f) arpToNext_ = 0.f;
    ++arpStep_;
}

} // namespace pathogen
