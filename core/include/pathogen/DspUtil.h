// SPDX-License-Identifier: MIT
// Small, allocation-free DSP helpers shared by the whole engine.
#pragma once

#include <cmath>
#include <cstdint>

namespace pathogen {

constexpr float kPi = 3.14159265358979f;

// Control-rate period in samples. Envelopes, LFOs, pitch and filter
// coefficients are evaluated once per kCtl samples and interpolated in
// between. This is the main reason the engine is cheap.
constexpr int kCtl = 16;

inline float clampf(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }

// Rational tanh approximation, accurate to ~2% and exactly bounded to [-1, 1].
inline float fastTanh(float x) {
    x = clampf(x, -3.f, 3.f);
    const float x2 = x * x;
    return x * (27.f + x2) / (27.f + 9.f * x2);
}

// sin(2*pi*p) for p in [0, 1). Parabolic approximation with one refinement
// step; max error ~0.001.
inline float sin01(float p) {
    float q = p - 0.5f;                        // [-0.5, 0.5)
    float y = -8.f * q + 16.f * q * std::fabs(q); // ≈ sin(2*pi*p)
    return 0.225f * (y * std::fabs(y) - y) + y;
}

inline float noteToHz(float note) { return 440.f * std::exp2((note - 69.f) * (1.f / 12.f)); }

// Two-sample polynomial band-limited step residual for a unit upward step.
// t: phase since the discontinuity, wrapped to [0, 1). dt: phase increment.
inline float polyBlep(float t, float dt) {
    if (t < dt) {
        const float x = t / dt;
        return -0.5f * (1.f - x) * (1.f - x);
    }
    if (t > 1.f - dt) {
        const float x = (t - 1.f) / dt + 1.f;
        return 0.5f * x * x;
    }
    return 0.f;
}

// Integrated polyBLEP: residual for a unit change of slope (per sample).
inline float polyBlamp(float t, float dt) {
    if (t < dt) {
        const float x = 1.f - t / dt;
        return (1.f / 6.f) * x * x * x;
    }
    if (t > 1.f - dt) {
        const float x = (t - 1.f) / dt + 1.f;
        return (1.f / 6.f) * x * x * x;
    }
    return 0.f;
}

inline float wrap01(float p) { return p - std::floor(p); }

// xorshift32 white noise in [-1, 1).
struct Noise {
    uint32_t s = 0x9E3779B9u;
    float next() {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return (float)(int32_t)s * (1.f / 2147483648.f);
    }
};

// Flush denormals to zero for the scope of an audio callback.
class ScopedFlushDenormals {
public:
    ScopedFlushDenormals() {
#if defined(__aarch64__)
        uint64_t fpcr;
        __asm__ __volatile__("mrs %0, fpcr" : "=r"(fpcr));
        saved_ = fpcr;
        fpcr |= (1ull << 24); // FZ
        __asm__ __volatile__("msr fpcr, %0" : : "r"(fpcr));
#elif defined(__SSE__) || defined(__x86_64__)
        uint32_t csr;
        __asm__ __volatile__("stmxcsr %0" : "=m"(csr));
        saved_ = csr;
        csr |= 0x8040; // FTZ | DAZ
        __asm__ __volatile__("ldmxcsr %0" : : "m"(csr));
#endif
    }
    ~ScopedFlushDenormals() {
#if defined(__aarch64__)
        __asm__ __volatile__("msr fpcr, %0" : : "r"(saved_));
#elif defined(__SSE__) || defined(__x86_64__)
        uint32_t csr = (uint32_t)saved_;
        __asm__ __volatile__("ldmxcsr %0" : : "m"(csr));
#endif
    }
    ScopedFlushDenormals(const ScopedFlushDenormals&) = delete;
    ScopedFlushDenormals& operator=(const ScopedFlushDenormals&) = delete;

private:
    uint64_t saved_ = 0;
};

} // namespace pathogen
