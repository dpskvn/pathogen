// SPDX-License-Identifier: MIT
// Spectral wave bank: 32 single-cycle waves, each stored as mip levels so a
// voice can read it without aliasing at any pitch (design/spectral-waves.md).
//
// The tables are generated once per process, the first time instance() is
// called (Engine::prepare does that, never the audio thread). They live in
// static storage: nothing is allocated.
//
// A wave's formula must never change once released: patches store the wave
// by index. New waves go at the end. engine-tests pins a checksum of the bank.
#pragma once

namespace pathogen {

namespace spectral {
constexpr int kTopHarmonic = 512;
constexpr int levelSize(int level) { return (8 * (kTopHarmonic >> level)) < 64 ? 64 : 8 * (kTopHarmonic >> level); }
constexpr int kGuardBefore = 1, kGuardAfter = 2; // for 4-point interpolation without wrapping
constexpr int levelOffset(int level) {
    int o = kGuardBefore;
    for (int l = 0; l < level; ++l) o += kGuardBefore + levelSize(l) + kGuardAfter;
    return o;
}
} // namespace spectral

class SpectralBank {
public:
    static constexpr int kWaves = 32;
    static constexpr int kLevels = 10;     // level L holds harmonics 1..(512 >> L)
    static constexpr int kTopHarmonic = spectral::kTopHarmonic;

    static const SpectralBank& instance();

    // Table for wave 0..kWaves-1 at a level: levelSize(L) samples of one cycle.
    // t[-1] repeats the last sample, t[size] and t[size + 1] the first two.
    const float* table(int wave, int level) const { return data_[wave] + spectral::levelOffset(level); }
    static constexpr int levelSize(int level) { return spectral::levelSize(level); }
    // Harmonic amplitude a_n (before normalization) of a wave: each wave is
    // sum_n a_n * -sin(2 pi n p), the phase of the oscillator's saw.
    static double amplitude(int wave, int n);

private:
    SpectralBank();
    static constexpr int kPerWave = spectral::levelOffset(kLevels) - spectral::kGuardBefore;
    float data_[kWaves][kPerWave];
};

} // namespace pathogen
