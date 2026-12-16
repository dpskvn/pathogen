// SPDX-License-Identifier: MIT
// Master effects: stereo chorus and tempo-synced ping-pong delay.
// Buffers are allocated in prepare() (not real-time); process() never allocates.
// Plain malloc rather than std::vector keeps the Move module free of the C++ runtime.
#pragma once

#include "pathogen/DspUtil.h"

namespace pathogen {

// Owns a pair of float buffers (left/right).
class StereoBuffer {
public:
    StereoBuffer() = default;
    ~StereoBuffer();
    StereoBuffer(const StereoBuffer&) = delete;
    StereoBuffer& operator=(const StereoBuffer&) = delete;

    void allocate(int size); // power of two; contents zeroed
    void clear();
    float* left() { return l_; }
    float* right() { return r_; }
    int size() const { return size_; }
    bool empty() const { return size_ == 0; }

private:
    float* l_ = nullptr;
    float* r_ = nullptr;
    int size_ = 0;
};

// Linear-interpolated read from a circular buffer, `delay` samples behind `write`.
inline float readFrac(const float* buf, int mask, int write, float delay) {
    const int d = (int)delay;
    const float f = delay - (float)d;
    const float a = buf[(write - d) & mask];
    const float b = buf[(write - d - 1) & mask];
    return a + (b - a) * f;
}

class Chorus {
public:
    void prepare(float sampleRate);
    // rate: Hz, depth: 0..1, mix: 0..1
    void process(float* L, float* R, int n, float rateHz, float depth, float mix);

private:
    StereoBuffer buf_;
    int mask_ = 0, write_ = 0;
    float phase_ = 0.f, sr_ = 44100.f;
};

class PingPongDelay {
public:
    void prepare(float sampleRate, float maxSeconds);
    // delaySamples is the target time; the actual time glides there (tape-style).
    void process(float* L, float* R, int n, float delaySamples, float feedback, float toneCoeff, float mix);
    void clear();

private:
    StereoBuffer buf_;
    int mask_ = 0, write_ = 0;
    float time_ = 0.f;
    float lpL_ = 0.f, lpR_ = 0.f;
    float maxDelay_ = 0.f;
};

} // namespace pathogen
