// SPDX-License-Identifier: MIT
#include "pathogen/Effects.h"

#include <cmath>
#include <cstdlib>
#include <cstring>

namespace pathogen {

namespace {
int nextPow2(int n) {
    int p = 1;
    while (p < n) p <<= 1;
    return p;
}
} // namespace

StereoBuffer::~StereoBuffer() {
    std::free(l_);
    std::free(r_);
}

void StereoBuffer::allocate(int size) {
    if (size != size_) {
        std::free(l_);
        std::free(r_);
        l_ = static_cast<float*>(std::calloc((size_t)size, sizeof(float)));
        r_ = static_cast<float*>(std::calloc((size_t)size, sizeof(float)));
        size_ = (l_ && r_) ? size : 0;
    }
    clear();
}

void StereoBuffer::clear() {
    if (size_ == 0) return;
    std::memset(l_, 0, sizeof(float) * (size_t)size_);
    std::memset(r_, 0, sizeof(float) * (size_t)size_);
}

// ---------------------------------------------------------------------------
// Chorus: one modulated delay per channel, LFOs in quadrature.

void Chorus::prepare(float sampleRate) {
    sr_ = sampleRate;
    const int size = nextPow2((int)(sampleRate * 0.03f) + 4); // 30 ms
    buf_.allocate(size);
    mask_ = buf_.size() > 0 ? size - 1 : 0;
    write_ = 0;
}

void Chorus::process(float* L, float* R, int n, float rateHz, float depth, float mix) {
    if (mix <= 0.f || buf_.empty()) return;
    const float base = 0.009f * sr_;         // 9 ms centre
    const float swing = depth * 0.006f * sr_; // up to +-6 ms
    const float inc = rateHz / sr_;
    float* bl = buf_.left();
    float* br = buf_.right();
    float ph = phase_;
    int w = write_;
    const float dry = 1.f - 0.5f * mix, wet = mix;
    for (int i = 0; i < n; ++i) {
        // Triangle LFOs (cheaper than sine, sound the same here), 90 degrees apart.
        float pr = ph + 0.25f;
        if (pr >= 1.f) pr -= 1.f;
        const float tl = 1.f - 4.f * std::fabs(ph - 0.5f);
        const float tr = 1.f - 4.f * std::fabs(pr - 0.5f);
        bl[w] = L[i];
        br[w] = R[i];
        const float wl = readFrac(bl, mask_, w, base + swing * tl);
        const float wr = readFrac(br, mask_, w, base + swing * tr);
        L[i] = L[i] * dry + wr * wet; // cross the wet signals for width
        R[i] = R[i] * dry + wl * wet;
        w = (w + 1) & mask_;
        ph += inc;
        if (ph >= 1.f) ph -= 1.f;
    }
    phase_ = ph;
    write_ = w;
}

// ---------------------------------------------------------------------------
// Ping-pong delay: mono input into the left line, lines feed each other.

void PingPongDelay::prepare(float sampleRate, float maxSeconds) {
    const int size = nextPow2((int)(sampleRate * maxSeconds) + 4);
    buf_.allocate(size);
    mask_ = buf_.size() > 0 ? size - 1 : 0;
    maxDelay_ = buf_.size() > 0 ? (float)(size - 4) : 0.f;
    clear();
}

void PingPongDelay::clear() {
    buf_.clear();
    write_ = 0;
    lpL_ = lpR_ = 0.f;
    time_ = 0.f;
}

void PingPongDelay::process(float* L, float* R, int n, float delaySamples, float feedback, float toneCoeff,
                            float mix) {
    if (buf_.empty()) return;
    const float target = clampf(delaySamples, 1.f, maxDelay_);
    if (time_ <= 0.f) time_ = target;
    float* bl = buf_.left();
    float* br = buf_.right();
    int w = write_;
    float t = time_, lpL = lpL_, lpR = lpR_;
    for (int i = 0; i < n; ++i) {
        t += (target - t) * 0.0005f; // ~45 ms glide on time changes
        const float dl = readFrac(bl, mask_, w, t);
        const float dr = readFrac(br, mask_, w, t);
        // One-pole low-pass in the feedback path darkens each repeat.
        lpL += (dl - lpL) * toneCoeff;
        lpR += (dr - lpR) * toneCoeff;
        const float in = 0.5f * (L[i] + R[i]);
        bl[w] = fastTanh(in + lpR * feedback); // saturating feedback never runs away
        br[w] = lpL * feedback;
        L[i] += dl * mix;
        R[i] += dr * mix;
        w = (w + 1) & mask_;
    }
    write_ = w;
    time_ = t;
    lpL_ = lpL;
    lpR_ = lpR;
}

} // namespace pathogen
