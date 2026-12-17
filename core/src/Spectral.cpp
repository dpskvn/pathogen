// SPDX-License-Identifier: MIT
#include "pathogen/Spectral.h"

#include <cmath>
#include <cstdint>
#include <vector>

namespace pathogen {

namespace {

// Deterministic per-harmonic random value in [0, 1) (integer hash, same on
// every platform and standard library).
double hash01(uint32_t seed, uint32_t n) {
    uint32_t x = seed * 0x9E3779B9u ^ n * 0x85EBCA6Bu;
    x ^= x >> 16;
    x *= 0x7FEB352Du;
    x ^= x >> 15;
    x *= 0x846CA68Bu;
    x ^= x >> 16;
    return (double)(x >> 8) * (1.0 / 16777216.0);
}

// Organ registrations: levels 0..8 on harmonics 1, 2, 3, 4, 6, 8, 10, 12, 16.
constexpr int kOrganHarm[9] = {1, 2, 3, 4, 6, 8, 10, 12, 16};
constexpr int kOrganReg[4][9] = {
    {8, 8, 8, 0, 0, 0, 0, 0, 0}, // round, three low bars
    {8, 4, 8, 4, 6, 2, 0, 0, 0}, // fuller, reedy fifth
    {6, 8, 0, 8, 0, 8, 0, 0, 6}, // octaves only: hollow, high shimmer
    {8, 0, 6, 0, 4, 0, 6, 5, 4}, // bright mixture
};

constexpr double kPiD = 3.14159265358979323846;
// Peak limit after level matching: spiky waves give up some loudness instead
// of hitting the mixer at several times the saw's peak.
constexpr double kMaxPeak = 2.0;

} // namespace

double SpectralBank::amplitude(int wave, int n) {
    if (n < 1) return 0.0;
    const int family = wave / 4, v = wave % 4;
    const double dn = (double)n;
    switch (family) {
    case 0: { // Hollow: odd harmonics only
        static const double q[4] = {1.0, 1.5, 2.0, 3.0};
        return (n & 1) ? std::pow(dn, -q[v]) : 0.0;
    }
    case 1: { // Formant: saw with a resonant hump around harmonic k
        static const double k[4] = {3.0, 5.0, 8.0, 13.0};
        const double d = (dn - k[v]) / 1.5;
        return (1.0 / dn) * (1.0 + 6.0 * std::exp(-d * d));
    }
    case 2: { // Organ
        for (int i = 0; i < 9; ++i)
            if (kOrganHarm[i] == n) return kOrganReg[v][i] / 8.0;
        return 0.0;
    }
    case 3: { // Sparse: every m-th harmonic from the fundamental (glassy)
        static const int m[4] = {3, 4, 5, 7};
        return (n - 1) % m[v] == 0 ? 1.0 / dn : 0.0;
    }
    case 4: { // Comb: saw with every k-th harmonic removed (the last: offset comb)
        static const int k[4] = {3, 4, 5, 3};
        const int r = v == 3 ? 2 : 0;
        return n % k[v] == r ? 0.0 : 1.0 / dn;
    }
    case 5: { // Peak: saw with one harmonic boosted x8
        static const int k[4] = {4, 8, 16, 32};
        return (n == k[v] ? 8.0 : 1.0) / dn;
    }
    case 6: { // Buzz: brighter than a saw
        static const double q[4] = {0.9, 0.8, 0.7, 0.6};
        return std::pow(dn, -q[v]);
    }
    default: { // Spore: saw envelope with seeded random harmonic gains
        return (1.0 / dn) * (0.2 + 1.6 * hash01((uint32_t)(v + 1), (uint32_t)n));
    }
    }
}

const SpectralBank& SpectralBank::instance() {
    static const SpectralBank bank;
    return bank;
}

SpectralBank::SpectralBank() {
    constexpr int kTop = levelSize(0);
    std::vector<double> sinTab(kTop), acc(kTop); // construction only, never on the audio thread
    for (int i = 0; i < kTop; ++i) sinTab[i] = std::sin(2.0 * kPiD * i / kTop);

    for (int w = 0; w < kWaves; ++w) {
        double a[kTopHarmonic + 1];
        double power = 0.0;
        for (int n = 1; n <= kTopHarmonic; ++n) {
            a[n] = amplitude(w, n);
            power += 0.5 * a[n] * a[n];
        }
        // Same RMS as the saw (1/sqrt 3) at the top level; the gain is shared by
        // all levels so the level does not jump when the voice changes mip.
        double gain = power > 0.0 ? (1.0 / std::sqrt(3.0)) / std::sqrt(power) : 0.0;

        for (int L = 0; L < kLevels; ++L) {
            const int size = levelSize(L), harm = kTopHarmonic >> L, stride = kTop / size;
            for (int i = 0; i < size; ++i) acc[i] = 0.0;
            for (int n = 1; n <= harm; ++n) {
                if (a[n] == 0.0) continue;
                int idx = 0;
                const int step = n * stride;
                for (int i = 0; i < size; ++i) {
                    acc[i] -= a[n] * sinTab[idx];
                    idx = (idx + step) & (kTop - 1);
                }
            }
            if (L == 0) { // keep the peak civil (pulse-train-like waves)
                double peak = 0.0;
                for (int i = 0; i < size; ++i) peak = std::fmax(peak, std::fabs(acc[i]) * gain);
                if (peak > kMaxPeak) gain *= kMaxPeak / peak;
            }
            float* t = data_[w] + spectral::levelOffset(L);
            for (int i = 0; i < size; ++i) t[i] = (float)(acc[i] * gain);
            t[-1] = t[size - 1];
            t[size] = t[0];
            t[size + 1] = t[1];
        }
    }
}

} // namespace pathogen
