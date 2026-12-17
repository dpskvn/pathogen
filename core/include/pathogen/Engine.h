// SPDX-License-Identifier: MIT
// Pathogen engine: the platform-independent synth.
//
// Real-time contract: after prepare(), no method allocates, locks, logs or
// does I/O. Not thread-safe: call everything from the audio thread (the
// wrappers marshal parameter changes onto it).
#pragma once

#include <cstdint>

#include "pathogen/Effects.h"
#include "pathogen/Params.h"
#include "pathogen/Voice.h"

namespace pathogen {

class Engine {
public:
    static constexpr int kMaxVoices = 16;

    Engine();

    void prepare(float sampleRate);
    void setPolyphony(int voices); // 1..kMaxVoices
    int polyphony() const { return polyphony_; }

    // Parameters as the user set them (what is saved and shown). With Infect
    // above zero the engine plays a blend of these and the target preset.
    void setParam(int id, int value);
    int getParam(int id) const { return base_[id]; }
    int effectiveParam(int id) const { return params_[id]; } // after Infect
    void resetToDefaults();

    // Randomizes the patch by the Mutation Depth parameter.
    void mutate();

    // Captured strain: a stored sound that Infect morphs toward while Strain
    // Source is "Captured". captureStrain() takes the current sound;
    // setCapturedStrain(values) takes kNumParams values, nullptr clears it.
    void captureStrain();
    void setCapturedStrain(const int* values);
    bool hasCapturedStrain() const { return hasStrain_; }
    int capturedStrain(int id) const { return strain_[id]; }

    // MIDI-level input. With the arpeggiator on, notes feed the arp instead
    // of the voices directly.
    void noteOn(int note, int velocity);
    void noteOff(int note);
    void sustainPedal(bool down);
    void pitchBend(int value);              // -8192 .. 8191
    void modWheel(int value);               // 0 .. 127
    void channelPressure(int value);        // 0 .. 127
    void polyPressure(int note, int value); // 0 .. 127
    void allNotesOff();                     // release everything
    void allSoundOff();                     // silence immediately

    void setTempo(float bpm); // drives the arpeggiator
    // Host transport: beats since the transport started, at the start of the
    // next process() call; negative when stopped. While it runs, arp steps sit
    // on the beat grid; when stopped the arp free-runs at the tempo.
    void setTransport(double beat) { beat_ = beat; }

    // Renders n samples, overwriting L and R.
    void process(float* L, float* R, int n);

    int activeVoices() const;
    const Voice& voice(int i) const { return voices_[i]; } // for tests and meters

private:
    void controlTick();
    void updateShared();
    void applyEffective(int id);
    void refreshEffective();

    // Voice layer (below the arpeggiator)
    void voiceNoteOn(int note, float vel);
    void voiceNoteOff(int note);
    int allocVoices(int note, int count, int* out);
    void monoNoteOn(int note, float vel);
    void monoNoteOff(int note);
    int unisonCount() const;
    void setupUnison(Voice& v, int voiceIndex, int k, int count);

    // Arpeggiator
    void arpTick();
    void arpRebuild();
    void arpStop();
    void arpNoteOn(int note, float vel);
    void arpNoteOff(int note);

    float sampleRate_ = 44100.f;
    int base_[kNumParams];      // user values
    int params_[kNumParams];    // effective values (after Infect), for discrete reads
    float target_[kNumParams];  // effective values as floats (Infect blends finely)
    float smooth_[kNumParams];  // smoothed toward target_
    int infectVals_[kNumParams]; // values Infect morphs toward (a preset or the captured strain)
    int infectLoaded_ = -1;      // preset index in infectVals_, kInfectCaptured, or -1 (stale)
    static constexpr int kInfectCaptured = -2;
    int strain_[kNumParams];     // captured strain
    bool hasStrain_ = false;
    uint32_t mutateSeed_ = 0x9E3779B9u;

    Chorus chorus_;
    PingPongDelay delay_;
    bool dirty_ = true;

    VoiceShared shared_;
    Voice voices_[kMaxVoices];
    int polyphony_ = 8;
    uint32_t ageCounter_ = 0;
    int ctlCountdown_ = 0;

    float masterGain_ = 0.f, masterTarget_ = 0.f;
    float dcCoeff_ = 0.999f, dcXL_ = 0.f, dcYL_ = 0.f, dcXR_ = 0.f, dcYR_ = 0.f;
    float bend_ = 0.f, modWheel_ = 0.f, pressure_ = 0.f;
    bool sustain_ = false;
    float lastPitch_ = -1.f;

    // Mono / legato note stack (last-note priority)
    int stack_[16];
    float stackVel_[16];
    int stackSize_ = 0;

    // Arpeggiator state
    static constexpr int kArpMaxHeld = 16;
    static constexpr int kArpMaxPattern = kArpMaxHeld * 4 * 2;
    float tempo_ = 120.f;
    int arpHeld_[kArpMaxHeld];     // in press order
    float arpHeldVel_[kArpMaxHeld];
    int arpHeldCount_ = 0;
    int arpKeysDown_ = 0;          // physical keys currently down
    int arpPattern_[kArpMaxPattern];
    float arpPatternVel_[kArpMaxPattern];
    int arpPatternLen_ = 0;
    int arpStep_ = 0;
    bool arpRunning_ = false;
    double beat_ = -1.0;       // transport position (beats), advanced as samples render
    long long arpGridStep_ = 0; // grid step last played while synced
    bool arpWaitGrid_ = true;   // next synced step must find its place on the grid
    void arpFire(float stepSamples, float elapsedSamples);
    void lfoBeatTick();
    double lfoBeatPhase_[2] = {0.0, 0.0}; // beat-synced LFO phases (LFO 1, LFO 2)
    float arpToNext_ = 0.f; // samples until the next step
    float arpToOff_ = 0.f;  // samples until the sounding note is released
    int arpNote_ = -1;
    Noise arpRng_;
};

} // namespace pathogen
