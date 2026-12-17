// SPDX-License-Identifier: MIT
// pathogen-bench: CPU benchmark and demo renderer for the core engine.
//
//   pathogen-bench                     benchmark the worst-case patch, 8 voices
//   pathogen-bench --voices 16         ... with 16 voices
//   pathogen-bench --classic           ... with classic oscillators (the worst case before 0.9)
//   pathogen-bench --wav demo.wav      render a short demo to listen to
//
// Builds natively (macOS) and for the Move (static aarch64 binary), so the
// same numbers can be compared on both.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "pathogen/DspUtil.h"
#include "pathogen/Engine.h"
#include "pathogen/Mutate.h"
#include "pathogen/Presets.h"

using namespace pathogen;

namespace {

constexpr int kBlock = 128;
constexpr float kSr = 44100.f;
constexpr double kBlockBudgetUs = 1e6 * kBlock / kSr; // 2902 us
constexpr double kSchwungSlackUs = 2370.0;            // documented slack per block

void heavyPatch(Engine& e, bool classic) {
    e.resetToDefaults();
    e.setParam(Osc1Shape, 100);
    e.setParam(Osc2Shape, 90);
    if (!classic) { // v0.9: spectral waves blended with the saw (two mip levels + saw per osc)
        e.setParam(Osc1Wave, 6);
        e.setParam(Osc2Wave, 26);
        e.setParam(Osc1Shape, 32);
        e.setParam(Osc2Shape, 40);
    }
    e.setParam(Osc2Sync, 1);
    e.setParam(Osc2Fm, 60);
    e.setParam(Osc2Semi, 7);
    e.setParam(SubLevel, 80);
    e.setParam(NoiseLevel, 30);
    e.setParam(Drive, 70);
    e.setParam(FilterMode, kLP24);
    e.setParam(Resonance, 90);
    e.setParam(FilterEnvAmt, 40);
    e.setParam(LfoPitch, 20);
    e.setParam(LfoCutoff, 20);
    e.setParam(LfoPw, 50);
    e.setParam(AEnvSustain, 127);
    e.setParam(AEnvRelease, 100);
    // v0.3 features: second filter and all three matrix slots
    e.setParam(FilterRoute, kRouteSplit);
    e.setParam(Resonance2, 80);
    e.setParam(Mod1Src, kSrcLfo2);
    e.setParam(Mod1Dst, kDstShape1);
    e.setParam(Mod1Amt, 30);
    e.setParam(Mod2Src, kSrcFEnv);
    e.setParam(Mod2Dst, kDstFm);
    e.setParam(Mod2Amt, 30);
    e.setParam(Mod3Src, kSrcRandom);
    e.setParam(Mod3Dst, kDstPan);
    e.setParam(Mod3Amt, 40);
    // v0.4: both effects on
    e.setParam(ChorusMix, 60);
    e.setParam(DelayMix, 50);
    e.setParam(DelayFeedback, 80);
}

int runBench(int voices, double seconds, bool classic) {
    Engine e;
    e.prepare(kSr);
    e.setPolyphony(voices);
    heavyPatch(e, classic);

    float L[kBlock], R[kBlock];
    const int blocks = (int)(seconds * kSr / kBlock);
    std::vector<double> times;
    times.reserve((size_t)blocks);

    // Hold `voices` notes; wiggle the cutoff so coefficient paths are exercised.
    for (int v = 0; v < voices; ++v) e.noteOn(36 + v * 5, 100);

    double sink = 0;
    for (int b = 0; b < blocks; ++b) {
        if (b % 64 == 0) e.setParam(Cutoff, 40 + (b / 64) % 80);
        const auto t0 = std::chrono::steady_clock::now();
        {
            ScopedFlushDenormals ftz;
            e.process(L, R, kBlock);
        }
        const auto t1 = std::chrono::steady_clock::now();
        times.push_back(std::chrono::duration<double, std::micro>(t1 - t0).count());
        sink += L[0] + R[kBlock - 1];
    }

    double sum = 0, worst = 0;
    for (double t : times) {
        sum += t;
        if (t > worst) worst = t;
    }
    const double mean = sum / (double)times.size();
    std::printf("voices active: %d / %d\n", e.activeVoices(), voices);
    std::printf("per 128-frame block: mean %.1f us, worst %.1f us\n", mean, worst);
    std::printf("per voice:           mean %.2f us\n", mean / voices);
    std::printf("of the real-time budget (%.0f us): mean %.1f%%\n", kBlockBudgetUs, 100.0 * mean / kBlockBudgetUs);
    std::printf("of Schwung's slack    (%.0f us): mean %.1f%%, worst %.1f%%\n", kSchwungSlackUs,
                100.0 * mean / kSchwungSlackUs, 100.0 * worst / kSchwungSlackUs);
    std::printf("(checksum %.3f)\n", sink);
    return 0;
}

// ---- Demo renderer -------------------------------------------------------

struct Event {
    double time; // seconds
    int type;    // 0 = note on, 1 = note off, 2 = param
    int a, b;
};

void writeWav(const char* path, const std::vector<int16_t>& pcm) {
    FILE* f = std::fopen(path, "wb");
    if (!f) {
        std::perror(path);
        std::exit(1);
    }
    auto u32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); };
    auto u16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
    const uint32_t dataBytes = (uint32_t)(pcm.size() * 2);
    std::fwrite("RIFF", 1, 4, f);
    u32(36 + dataBytes);
    std::fwrite("WAVEfmt ", 1, 8, f);
    u32(16); u16(1); u16(2); u32((uint32_t)kSr); u32((uint32_t)kSr * 4); u16(4); u16(16);
    std::fwrite("data", 1, 4, f);
    u32(dataBytes);
    std::fwrite(pcm.data(), 2, pcm.size(), f);
    std::fclose(f);
}

int runDemo(const char* path) {
    std::vector<Event> ev;
    double t = 0;
    auto note = [&](double at, int n, double len, int vel = 100) {
        ev.push_back({at, 0, n, vel});
        ev.push_back({at + len, 1, n, 0});
    };
    auto param = [&](double at, int id, int v) { ev.push_back({at, 2, id, v}); };

    // 1) Plain init patch: a chord progression.
    const int chords[4][4] = {{48, 55, 60, 64}, {45, 52, 57, 60}, {41, 48, 53, 57}, {43, 50, 55, 59}};
    for (int c = 0; c < 4; ++c)
        for (int k = 0; k < 4; ++k) note(t + c * 1.0, chords[c][k], 0.9);
    t += 4.5;

    // 2) Resonant LP24 bass with filter envelope and saturation, mono + glide.
    param(t - 0.05, VoiceMode, kMono);
    param(t - 0.05, Glide, 40);
    param(t - 0.05, SubLevel, 90);
    param(t - 0.05, Resonance, 100);
    param(t - 0.05, Cutoff, 40);
    param(t - 0.05, FilterEnvAmt, 50);
    param(t - 0.05, FEnvDecay, 60);
    param(t - 0.05, Drive, 60);
    const int bass[16] = {36, 36, 48, 36, 39, 36, 46, 36, 36, 36, 48, 36, 43, 41, 39, 34};
    for (int i = 0; i < 16; ++i) note(t + i * 0.15, bass[i], 0.12, i % 4 == 0 ? 127 : 80);
    t += 16 * 0.15 + 0.6;

    // 3) Hard-sync lead with FM and vibrato, sweeping osc 2 pitch.
    param(t - 0.05, VoiceMode, kLegato);
    param(t - 0.05, Glide, 30);
    param(t - 0.05, SubLevel, 0);
    param(t - 0.05, Drive, 30);
    param(t - 0.05, Resonance, 30);
    param(t - 0.05, Cutoff, 100);
    param(t - 0.05, FilterEnvAmt, 10);
    param(t - 0.05, Osc2Sync, 1);
    param(t - 0.05, OscBalance, 40);
    param(t - 0.05, Osc2Fm, 30);
    param(t - 0.05, LfoPitch, 20);
    param(t - 0.05, LfoRate, 75);
    for (int i = 0; i <= 40; ++i) param(t + i * 0.08, Osc2Semi, (i % 20) < 10 ? (i % 10) * 2 : 24 - (i % 10) * 2);
    const int lead[6] = {67, 70, 72, 74, 72, 79};
    for (int i = 0; i < 6; ++i) note(t + i * 0.5, lead[i], 0.55);
    t += 3.6;

    // 4) Slow, wide pad: triangle/saw blend, PWM, slow attack.
    param(t - 0.05, VoiceMode, kPoly);
    param(t - 0.05, Osc2Sync, 0);
    param(t - 0.05, Osc2Fm, 0);
    param(t - 0.05, Glide, 0);
    param(t - 0.05, Osc1Shape, 110);
    param(t - 0.05, Osc2Shape, 50);
    param(t - 0.05, Osc2Semi, 12);
    param(t - 0.05, Osc2Detune, 40);
    param(t - 0.05, OscBalance, 0);
    param(t - 0.05, LfoPw, 60);
    param(t - 0.05, LfoRate, 40);
    param(t - 0.05, LfoPitch, 0);
    param(t - 0.05, AEnvAttack, 80);
    param(t - 0.05, AEnvRelease, 90);
    param(t - 0.05, Cutoff, 70);
    param(t - 0.05, FilterEnvAmt, 0);
    param(t - 0.05, LfoCutoff, 10);
    param(t - 0.05, PanSpread, 127);
    for (int k : {48, 55, 59, 62, 66}) note(t, k, 3.5, 90);
    t += 6.0;

    std::sort(ev.begin(), ev.end(), [](const Event& a, const Event& b) { return a.time < b.time; });

    Engine e;
    e.prepare(kSr);
    e.setPolyphony(8);
    std::vector<int16_t> pcm;
    float L[kBlock], R[kBlock];
    size_t next = 0;
    const int totalBlocks = (int)(t * kSr / kBlock);
    for (int b = 0; b < totalBlocks; ++b) {
        const double now = b * kBlock / (double)kSr;
        while (next < ev.size() && ev[next].time <= now) {
            const Event& x = ev[next++];
            if (x.type == 0) e.noteOn(x.a, x.b);
            else if (x.type == 1) e.noteOff(x.a);
            else e.setParam(x.a, x.b);
        }
        e.process(L, R, kBlock);
        for (int i = 0; i < kBlock; ++i) {
            pcm.push_back((int16_t)(clampf(L[i], -1.f, 1.f) * 32767.f));
            pcm.push_back((int16_t)(clampf(R[i], -1.f, 1.f) * 32767.f));
        }
    }
    writeWav(path, pcm);
    std::printf("wrote %s (%.1f s)\n", path, t);
    return 0;
}

// Plays every factory preset in turn (chord for poly patches, a line for mono
// ones), prints level stats per preset and writes them all to one WAV.
int runPresetTour(const char* path) {
    Engine e;
    e.prepare(kSr);
    e.setPolyphony(8);
    std::vector<int16_t> pcm;
    float L[kBlock], R[kBlock];
    const double seg = 3.0;
    const int segBlocks = (int)(seg * kSr / kBlock);
    for (int p = 0; p < kNumPresets; ++p) {
        e.allSoundOff();
        applyPreset(e, p);
        const bool mono = e.getParam(VoiceMode) != kPoly;
        const int chord[4] = {48, 55, 60, 64};
        const int line[8] = {36, 36, 48, 39, 36, 43, 41, 46};
        double sum = 0, peak = 0;
        size_t clipped = 0;
        for (int b = 0; b < segBlocks; ++b) {
            const double t = b * kBlock / (double)kSr;
            if (mono) {
                const int step = (int)(t / 0.2);
                if (step < 8 && b == (int)(step * 0.2 * kSr / kBlock)) {
                    if (step > 0) e.noteOff(line[step - 1]);
                    e.noteOn(line[step], step % 4 == 0 ? 120 : 85);
                }
                if (b == (int)(1.6 * kSr / kBlock)) e.noteOff(line[7]);
            } else {
                if (b == 0) for (int k : chord) e.noteOn(k, 100);
                if (b == (int)(1.8 * kSr / kBlock)) for (int k : chord) e.noteOff(k);
            }
            e.process(L, R, kBlock);
            for (int i = 0; i < kBlock; ++i) {
                for (float x : {L[i], R[i]}) {
                    sum += (double)x * x;
                    if (std::fabs(x) > peak) peak = std::fabs(x);
                    if (std::fabs(x) > 0.98f) ++clipped;
                    pcm.push_back((int16_t)(clampf(x, -1.f, 1.f) * 32767.f));
                }
            }
        }
        const double rms = std::sqrt(sum / (segBlocks * kBlock * 2.0));
        std::printf("%2d %-15s %s rms %5.3f (%6.1f dBFS)  peak %4.2f%s\n", p, kPresets[p].name, mono ? "mono" : "poly",
                    rms, 20.0 * std::log10(rms + 1e-9), peak, clipped ? "  (near clip)" : "");
    }
    writeWav(path, pcm);
    std::printf("wrote %s (%.0f s)\n", path, seg * kNumPresets);
    return 0;
}

// Demo of the "fun" controls: an Infect sweep, then a chain of mutations.
int runFunDemo(const char* path) {
    Engine e;
    e.prepare(kSr);
    e.setPolyphony(12);
    std::vector<int16_t> pcm;
    float L[kBlock], R[kBlock];
    auto render = [&](double seconds) {
        const int blocks = (int)(seconds * kSr / kBlock);
        for (int b = 0; b < blocks; ++b) {
            e.process(L, R, kBlock);
            for (int i = 0; i < kBlock; ++i) {
                pcm.push_back((int16_t)(clampf(L[i], -1.f, 1.f) * 32767.f));
                pcm.push_back((int16_t)(clampf(R[i], -1.f, 1.f) * 32767.f));
            }
        }
    };
    const int chord[4] = {48, 55, 60, 63};

    // 1) Virulent Pad infected by Acid Infection, swept up and back over 8 s.
    applyPreset(e, findPreset("Virulent Pad"));
    e.setParam(InfectTarget, findPreset("Acid Infection"));
    for (int k : chord) e.noteOn(k, 100);
    for (int step = 0; step <= 64; ++step) {
        e.setParam(Infect, step <= 32 ? step * 4 : (64 - step) * 4);
        render(0.125);
    }
    for (int k : chord) e.noteOff(k);
    render(1.5);

    // 2) Eight mutations of Classic Brass, 1.5 s each.
    applyPreset(e, findPreset("Classic Brass"));
    e.setParam(MutateDepth, 70);
    for (int m = 0; m < 8; ++m) {
        if (m > 0) e.mutate();
        for (int k : chord) e.noteOn(k, 100);
        render(1.0);
        for (int k : chord) e.noteOff(k);
        render(0.5);
    }
    render(1.0);
    writeWav(path, pcm);
    std::printf("wrote %s (%.1f s)\n", path, pcm.size() / 2.0 / kSr);
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    int voices = 8;
    double seconds = 20.0;
    const char* wav = nullptr;
    bool classic = false;
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--voices") && i + 1 < argc) voices = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--seconds") && i + 1 < argc) seconds = std::atof(argv[++i]);
        else if (!std::strcmp(argv[i], "--wav") && i + 1 < argc) wav = argv[++i];
        else if (!std::strcmp(argv[i], "--classic")) classic = true; // the pre-0.9 worst case, for comparison
        else if (!std::strcmp(argv[i], "--presets") && i + 1 < argc) return runPresetTour(argv[++i]);
        else if (!std::strcmp(argv[i], "--fun") && i + 1 < argc) return runFunDemo(argv[++i]);
        else {
            std::fprintf(stderr, "usage: %s [--voices N] [--seconds S] [--classic] [--wav out.wav] [--presets out.wav]\n", argv[0]);
            return 2;
        }
    }
    if (wav) return runDemo(wav);
    return runBench(voices, seconds, classic);
}
