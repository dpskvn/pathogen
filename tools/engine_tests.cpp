// SPDX-License-Identifier: MIT
// engine-tests: behavioural tests for the core engine (unison, arp, mono,
// mod matrix) plus a randomized parameter fuzz that checks the output stays
// finite and bounded.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>
#include <vector>

#include "pathogen/Engine.h"
#include "pathogen/Mutate.h"
#include "pathogen/Patch.h"
#include "pathogen/Presets.h"
#include "pathogen/Spectral.h"

using namespace pathogen;

static int failures = 0;
#define CHECK(cond, ...)                                                                                   \
    do {                                                                                                   \
        if (!(cond)) {                                                                                     \
            std::printf("  FAIL %s:%d: ", __FILE__, __LINE__);                                             \
            std::printf(__VA_ARGS__);                                                                      \
            std::printf("\n");                                                                             \
            ++failures;                                                                                    \
        }                                                                                                  \
    } while (0)

static float L[128], R[128];

static void run(Engine& e, int samples) {
    while (samples > 0) {
        const int n = samples < 128 ? samples : 128;
        e.process(L, R, n);
        samples -= n;
    }
}

static int gatedWith(const Engine& e, int note) {
    int c = 0;
    for (int i = 0; i < e.polyphony(); ++i) c += (e.voice(i).gate && e.voice(i).note == note) ? 1 : 0;
    return c;
}

static int gatedNote(const Engine& e) {
    for (int i = 0; i < e.polyphony(); ++i)
        if (e.voice(i).gate) return e.voice(i).note;
    return -1;
}

static void testUnisonPoly() {
    std::printf("unison (poly)\n");
    Engine e;
    e.prepare(44100.f);
    e.setPolyphony(8);
    e.setParam(Unison, 4);
    e.noteOn(60, 100);
    run(e, 256);
    CHECK(gatedWith(e, 60) == 4, "note 60 should use 4 voices, got %d", gatedWith(e, 60));
    e.noteOn(64, 100);
    run(e, 256);
    CHECK(gatedWith(e, 64) == 4 && e.activeVoices() == 8, "second note: %d voices, %d active", gatedWith(e, 64),
          e.activeVoices());
    e.noteOn(67, 100);
    run(e, 256);
    CHECK(gatedWith(e, 67) == 4, "third note should steal 4 voices, got %d", gatedWith(e, 67));
    CHECK(gatedWith(e, 60) == 0, "oldest note should have been stolen, still %d", gatedWith(e, 60));
    CHECK(gatedWith(e, 64) == 4, "middle note should survive, got %d", gatedWith(e, 64));
}

static void testUnisonMono() {
    std::printf("unison (mono)\n");
    Engine e;
    e.prepare(44100.f);
    e.setParam(VoiceMode, kMono);
    e.setParam(Unison, 3);
    e.noteOn(60, 100);
    run(e, 256);
    CHECK(gatedWith(e, 60) == 3, "mono unison voices %d", gatedWith(e, 60));
    e.noteOn(62, 100);
    run(e, 256);
    CHECK(gatedWith(e, 62) == 3 && e.activeVoices() == 3, "mono second note: %d gated, %d active",
          gatedWith(e, 62), e.activeVoices());
    e.noteOff(62);
    run(e, 256);
    CHECK(gatedWith(e, 60) == 3, "fall back to held note: %d", gatedWith(e, 60));
    e.noteOff(60);
    run(e, 256);
    CHECK(gatedNote(e) == -1, "all released");
}

// Records the arp's note at each step onset; returns the onset sample positions.
static std::vector<int> recordArp(Engine& e, int steps, std::vector<int>& notes) {
    std::vector<int> onsets;
    int last = -1, t = 0;
    while ((int)notes.size() < steps && t < 44100 * 20) {
        e.process(L, R, 16);
        t += 16;
        const int n = gatedNote(e);
        if (n >= 0 && n != last) {
            notes.push_back(n);
            onsets.push_back(t);
        }
        if (n < 0 && last >= 0) last = -1; // gap between steps
        else last = n;
    }
    return onsets;
}

// Like recordArp, but drives a host transport: beat position = startBeat at
// sample 0, advancing at 120 BPM; stops (beat < 0) from sample stopAt on.
static std::vector<int> recordArpSynced(Engine& e, int steps, std::vector<int>& notes, double startBeat,
                                        int stopAt = 1 << 30) {
    std::vector<int> onsets;
    int last = -1, t = 0;
    while ((int)notes.size() < steps && t < 44100 * 20) {
        e.setTransport(t < stopAt ? startBeat + t * 2.0 / 44100.0 : -1.0);
        e.process(L, R, 16);
        const int n = gatedNote(e);
        if (n >= 0 && n != last) {
            notes.push_back(n);
            onsets.push_back(t); // the block in which it started
        }
        last = n;
        t += 16;
    }
    return onsets;
}

static void testArpTransport() {
    std::printf("arpeggiator on the host transport\n");
    const double step = 5512.5; // 1/16 at 120 BPM, in samples
    auto makeArp = [](Engine& e, int swing) {
        e.prepare(44100.f);
        e.setTempo(120.f);
        e.setParam(ArpMode, kArpUp);
        e.setParam(ArpRate, 3); // 1/16
        e.setParam(ArpGate, 64);
        e.setParam(ArpSwing, swing);
        run(e, 2048); // let the swing value settle
        e.noteOn(60, 100);
        e.noteOn(64, 100);
        e.noteOn(67, 100);
    };
    {
        // Pressed 40% into a step: waits for the next grid line (beat 0.25), then stays on the grid.
        Engine e;
        makeArp(e, 0);
        std::vector<int> notes;
        const auto on = recordArpSynced(e, 5, notes, 0.1);
        bool ok = on.size() == 5;
        for (size_t k = 0; ok && k < on.size(); ++k) ok = std::fabs(on[k] - (3307.5 + step * k)) <= 32;
        CHECK(ok, "late press should start on the next grid step and stay on the grid (first onset %d, want ~3308)",
              on.empty() ? -1 : on[0]);
        CHECK(notes.size() == 5 && notes[0] == 60 && notes[1] == 64, "synced pattern should still start at its first note");
    }
    {
        // Pressed 4% into a step: plays at once.
        Engine e;
        makeArp(e, 0);
        std::vector<int> notes;
        const auto on = recordArpSynced(e, 2, notes, 0.26);
        CHECK(on.size() == 2 && on[0] <= 16, "early press should play immediately (first onset %d)", on.empty() ? -1 : on[0]);
        CHECK(on.size() == 2 && std::fabs(on[1] - 0.24 * 22050) <= 32, "next step should land on beat 0.5 (got %d, want ~5292)",
              on.size() == 2 ? on[1] : -1);
    }
    {
        // Full swing on the grid: second step of each pair starts at 75% of the pair.
        Engine e;
        makeArp(e, 127);
        std::vector<int> notes;
        const auto on = recordArpSynced(e, 5, notes, 0.0);
        const double want[5] = {0, 8268.75, 11025, 19293.75, 22050};
        bool ok = on.size() == 5;
        for (size_t k = 0; ok && k < 5; ++k) ok = std::fabs(on[k] - want[k]) <= 32;
        CHECK(ok, "swing should delay every second grid step to 75%% of the pair");
    }
    {
        // Transport stops mid-pattern: the arp keeps going at the same pace, no gap or stumble.
        Engine e;
        makeArp(e, 0);
        std::vector<int> notes;
        const auto on = recordArpSynced(e, 6, notes, 0.0, 12000);
        bool ok = on.size() == 6;
        for (size_t k = 1; ok && k < on.size(); ++k) ok = std::fabs((on[k] - on[k - 1]) - step) <= 32;
        CHECK(ok, "stopping the transport should continue the arp seamlessly");
    }
}

// Beat-synced LFO: a square LFO 1 on amp (amount -64) silences the first half
// of every cycle and doubles the second half.
static void testLfoBeat() {
    std::printf("LFO beat sync\n");
    auto setup = [](Engine& e) {
        e.prepare(44100.f);
        e.setTempo(120.f);
        e.setParam(LfoShape, kLfoSquare);
        e.setParam(LfoSync, kLfoBeat);
        e.setParam(LfoDiv, 7); // 1/4: one cycle per beat (22050 samples)
        e.setParam(Mod1Src, kSrcLfo1);
        e.setParam(Mod1Dst, kDstAmp);
        e.setParam(Mod1Amt, -64);
        e.setParam(AEnvAttack, 0);
        e.setParam(AEnvSustain, 127);
        e.setParam(Cutoff, 127);
    };
    // RMS over [b0, b1) beats; transport at 120 BPM from beat 0 (or stopped).
    struct Clock { int t = 0; };
    auto rmsBeats = [](Engine& e, Clock& c, double b0, double b1, bool transport) {
        double sum = 0;
        int count = 0;
        while (c.t < (int)(b1 * 22050.0)) {
            e.setTransport(transport ? c.t / 22050.0 : -1.0);
            e.process(L, R, 16);
            if (c.t >= (int)(b0 * 22050.0))
                for (int i = 0; i < 16; ++i, ++count) sum += (double)L[i] * L[i] + (double)R[i] * R[i];
            c.t += 16;
        }
        return count ? std::sqrt(sum / (2.0 * count)) : 0.0;
    };
    {
        Engine e;
        setup(e);
        Clock c;
        rmsBeats(e, c, 0.0, 0.3, true);
        e.noteOn(60, 100);              // pressed 0.3 beats in
        rmsBeats(e, c, 0.3, 0.7, true);
        e.noteOn(67, 100);              // a second voice, later still
        rmsBeats(e, c, 0.7, 2.05, true);
        const double quiet = rmsBeats(e, c, 2.05, 2.45, true);
        const double loud = rmsBeats(e, c, 2.55, 2.95, true);
        CHECK(loud > 0.05 && quiet < loud * 0.05,
              "both voices should follow the beat: first half of the beat quiet (%.4f), second loud (%.4f)", quiet, loud);
    }
    {
        // Transport stopped: still one cycle per beat at the tempo.
        Engine e;
        setup(e);
        e.noteOn(60, 100);
        Clock c;
        rmsBeats(e, c, 0.0, 1.0, false);
        int same = 0, opposite = 0, n = 0;
        double w[64];
        for (int k = 0; k < 64; ++k) w[k] = rmsBeats(e, c, 1.0 + k / 16.0, 1.0 + (k + 1) / 16.0, false);
        double mid = 0;
        for (double v : w) mid = std::max(mid, v);
        mid *= 0.5;
        for (int k = 0; k + 16 < 64; ++k) {
            if (std::fabs(w[k] - mid) < mid * 0.6) continue; // skip windows on a transition
            ++n;
            same += (w[k] > mid) == (w[k + 16] > mid);
            if (k + 8 < 64) opposite += (w[k] > mid) != (w[k + 8] > mid);
        }
        CHECK(n > 20 && same == n && opposite >= n - 2,
              "stopped transport: LFO should repeat every beat (%d/%d same a beat later, %d opposite half a beat later)",
              same, n, opposite);
    }
}

static void testArp() {
    std::printf("arpeggiator\n");
    {
        Engine e;
        e.prepare(44100.f);
        e.setTempo(120.f);
        e.setParam(ArpMode, kArpUp);
        e.setParam(ArpRate, 3); // 1/16
        e.setParam(ArpGate, 64);
        e.noteOn(67, 100);
        e.noteOn(60, 100);
        e.noteOn(64, 100);
        std::vector<int> notes;
        std::vector<int> onsets = recordArp(e, 7, notes);
        const int want[7] = {60, 64, 67, 60, 64, 67, 60};
        bool ok = notes.size() == 7;
        for (size_t i = 0; ok && i < 7; ++i) ok = notes[i] == want[i];
        CHECK(ok, "Up pattern wrong");
        if (onsets.size() >= 7) {
            const double step = (onsets[6] - onsets[0]) / 6.0;
            CHECK(std::fabs(step - 5512.5) < 16.0, "1/16 at 120 BPM should be 5512.5 samples, got %.1f", step);
        }
        e.noteOff(60);
        e.noteOff(64);
        e.noteOff(67);
        run(e, 44100);
        CHECK(gatedNote(e) == -1 && e.activeVoices() == 0, "arp should stop when keys are released");
    }
    {
        Engine e;
        e.prepare(44100.f);
        e.setParam(ArpMode, kArpUpDown);
        e.setParam(ArpOctaves, 2);
        e.setParam(ArpGate, 64);
        e.noteOn(60, 100);
        e.noteOn(64, 100);
        std::vector<int> notes;
        recordArp(e, 8, notes);
        const int want[8] = {60, 64, 72, 76, 72, 64, 60, 64};
        bool ok = notes.size() == 8;
        for (size_t i = 0; ok && i < 8; ++i) ok = notes[i] == want[i];
        CHECK(ok, "UpDown x2 pattern wrong");
    }
    {
        Engine e;
        e.prepare(44100.f);
        e.setParam(ArpMode, kArpUp);
        e.setParam(ArpHold, 1);
        e.noteOn(60, 100);
        e.noteOn(63, 100);
        e.noteOff(60);
        e.noteOff(63);
        run(e, 44100);
        CHECK(gatedNote(e) >= 0 || e.activeVoices() > 0, "hold should keep the arp running");
        e.noteOn(70, 100); // new gesture replaces the latched chord
        e.noteOff(70);
        run(e, 11025); // let the step that was already sounding finish
        std::vector<int> notes;
        recordArp(e, 3, notes);
        bool ok = notes.size() == 3;
        for (int n : notes) ok = ok && n == 70;
        CHECK(ok, "new chord should replace latched one");
        e.setParam(ArpHold, 0);
        run(e, 44100);
        CHECK(e.activeVoices() == 0, "turning hold off with no keys down should stop the arp");
    }
}

static void testMatrixAndRouting() {
    std::printf("mod matrix + filter routing\n");
    for (int route = 0; route < 4; ++route) {
        Engine e;
        e.prepare(44100.f);
        e.setParam(FilterRoute, route);
        e.setParam(Mod1Src, kSrcFEnv);
        e.setParam(Mod1Dst, kDstFm);
        e.setParam(Mod1Amt, 63);
        e.noteOn(48, 100);
        double sum = 0;
        for (int b = 0; b < 100; ++b) {
            e.process(L, R, 128);
            for (int i = 0; i < 128; ++i) sum += L[i] * L[i];
        }
        CHECK(sum > 1.0 && std::isfinite(sum), "route %d produced no / bad output (%f)", route, sum);
    }
}

static void testFuzz() {
    std::printf("fuzz (random patches, notes, wheels)\n");
    uint32_t s = 12345;
    auto rnd = [&]() {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return s;
    };
    for (int trial = 0; trial < 300; ++trial) {
        Engine e;
        e.prepare(trial % 3 == 0 ? 48000.f : 44100.f);
        e.setPolyphony(1 + (int)(rnd() % 16));
        e.setTempo(40.f + (float)(rnd() % 200));
        for (int i = 0; i < kNumParams; ++i) {
            const ParamInfo& p = kParamInfo[i];
            e.setParam(i, p.min + (int)(rnd() % (uint32_t)(p.max - p.min + 1)));
        }
        float peak = 0.f;
        bool finite = true;
        for (int b = 0; b < 200; ++b) {
            const uint32_t r = rnd();
            if (r % 7 == 0) e.noteOn((int)(rnd() % 128), 1 + (int)(rnd() % 127));
            if (r % 9 == 0) e.noteOff((int)(rnd() % 128));
            if (r % 23 == 0) e.pitchBend((int)(rnd() % 16384) - 8192);
            if (r % 29 == 0) e.modWheel((int)(rnd() % 128));
            if (r % 31 == 0) e.channelPressure((int)(rnd() % 128));
            if (r % 13 == 0) {
                const int id = (int)(rnd() % kNumParams);
                const ParamInfo& p = kParamInfo[id];
                e.setParam(id, p.min + (int)(rnd() % (uint32_t)(p.max - p.min + 1)));
            }
            const int n = 1 + (int)(rnd() % 128);
            e.process(L, R, n);
            for (int i = 0; i < n; ++i) {
                finite = finite && std::isfinite(L[i]) && std::isfinite(R[i]);
                peak = std::fmax(peak, std::fmax(std::fabs(L[i]), std::fabs(R[i])));
            }
        }
        CHECK(finite && peak <= 1.0001f, "trial %d: finite=%d peak=%f", trial, (int)finite, peak);
        if (!finite) break;
    }
}

static void testPresets() {
    std::printf("presets\n");
    for (int p = 0; p < kNumPresets; ++p) {
        Engine e;
        e.prepare(44100.f);
        applyPreset(e, p);
        e.noteOn(48, 100);
        e.noteOn(55, 100);
        double sum = 0;
        for (int b = 0; b < 200; ++b) {
            e.process(L, R, 128);
            for (int i = 0; i < 128; ++i) sum += (double)L[i] * L[i] + (double)R[i] * R[i];
        }
        CHECK(sum > 0.5 && std::isfinite(sum), "preset %s is silent or broken (%f)", kPresets[p].name, sum);
    }
}

static double rmsOf(Engine& e, int blocks) {
    double sum = 0;
    for (int b = 0; b < blocks; ++b) {
        e.process(L, R, 128);
        for (int i = 0; i < 128; ++i) sum += (double)L[i] * L[i] + (double)R[i] * R[i];
    }
    return std::sqrt(sum / (blocks * 256.0));
}

static void testInfect() {
    std::printf("infect (morph toward a preset)\n");
    Engine e;
    e.prepare(44100.f);
    const int bell = findPreset("Glass Bell");
    int bellVals[kNumParams];
    presetValues(bell, bellVals);
    e.setParam(InfectTarget, bell);
    e.setParam(Infect, 127);
    bool full = true;
    for (int i = 0; i < kNumParams; ++i)
        if (isMorphable(i) && e.effectiveParam(i) != bellVals[i]) full = false;
    CHECK(full, "Infect 127 should play the target preset");
    CHECK(e.getParam(Cutoff) == kParamInfo[Cutoff].def, "base values must not change");
    e.setParam(Infect, 64);
    const int mid = e.effectiveParam(Cutoff);
    const int lo = kParamInfo[Cutoff].def < bellVals[Cutoff] ? kParamInfo[Cutoff].def : bellVals[Cutoff];
    const int hi = kParamInfo[Cutoff].def < bellVals[Cutoff] ? bellVals[Cutoff] : kParamInfo[Cutoff].def;
    CHECK(mid > lo && mid < hi, "Infect 64 should land between (%d..%d), got %d", lo, hi, mid);
    e.setParam(Cutoff, 20); // editing while infected keeps working
    e.setParam(Infect, 0);
    bool back = true;
    for (int i = 0; i < kNumParams; ++i)
        if (e.effectiveParam(i) != e.getParam(i)) back = false;
    CHECK(back && e.getParam(Cutoff) == 20, "Infect 0 should return to the user's own values");
}

static void testCapturedStrain() {
    std::printf("captured strain (Infect toward your own sound)\n");
    Engine e;
    e.prepare(44100.f);
    const int acid = findPreset("Acid Infection"), bell = findPreset("Glass Bell");
    int acidVals[kNumParams];
    presetValues(acid, acidVals);
    applyPreset(e, acid);
    e.captureStrain();
    CHECK(e.hasCapturedStrain(), "captureStrain() captured nothing");
    e.setParam(StrainSource, 1);
    applyPreset(e, bell); // a factory preset keeps the captured strain selected
    CHECK(e.getParam(StrainSource) == 1, "a preset load reset Strain Source");
    e.setParam(Infect, 127);
    bool full = true;
    for (int i = 0; i < kNumParams; ++i)
        if (isMorphable(i) && e.effectiveParam(i) != acidVals[i]) full = false;
    CHECK(full, "Infect 127 with a captured strain should play the captured sound");
    e.setParam(StrainSource, 0);
    int bankVals[kNumParams];
    presetValues(e.getParam(InfectTarget), bankVals);
    CHECK(e.effectiveParam(Cutoff) == bankVals[Cutoff], "Strain Source Bank should morph toward the bank");

    // Patch JSON: the strain survives a round trip; a patch without one keeps it.
    e.setParam(StrainSource, 1);
    static char json[16384], json2[16384];
    CHECK(writePatchJson(e, json, sizeof json) > 0, "patch with a strain did not fit");
    Engine f;
    f.prepare(44100.f);
    readPatchJson(f, json);
    CHECK(writePatchJson(f, json2, sizeof json2) > 0 && std::strcmp(json, json2) == 0, "strain round trip differs");
    readPatchJson(f, "{\"_v\":1,\"cutoff\":10}");
    CHECK(f.hasCapturedStrain() && f.capturedStrain(Cutoff) == acidVals[Cutoff] && f.getParam(StrainSource) == 1,
          "a patch without a strain changed the captured one");
    CHECK(f.getParam(Cutoff) == 10, "patch value not applied");
    // Keys in any order still load (a file edited by hand, or re-serialized).
    readPatchJson(f, "{\"volume\":90,\"cutoff\":33,\"_v\":1,\"osc1_shape\":5}");
    CHECK(f.getParam(Cutoff) == 33 && f.getParam(Volume) == 90 && f.getParam(Osc1Shape) == 5,
          "out-of-order patch keys not found");
    // "Captured" without a captured strain falls back to the bank.
    Engine g;
    g.prepare(44100.f);
    g.setParam(StrainSource, 1);
    g.setParam(Infect, 127);
    presetValues(g.getParam(InfectTarget), bankVals);
    CHECK(g.effectiveParam(Cutoff) == bankVals[Cutoff], "an empty captured strain should fall back to the bank");
}

static void testMutate() {
    std::printf("mutate\n");
    Engine e;
    e.prepare(44100.f);
    applyPreset(e, findPreset("Classic Brass"));
    e.setParam(MutateDepth, 0);
    int before[kNumParams];
    for (int i = 0; i < kNumParams; ++i) before[i] = e.getParam(i);
    e.mutate();
    bool same = true;
    for (int i = 0; i < kNumParams; ++i) same = same && e.getParam(i) == before[i];
    CHECK(same, "depth 0 must not change anything");

    uint32_t seed = 99;
    int silent = 0, changedTotal = 0;
    const int trials = 200;
    for (int t = 0; t < trials; ++t) {
        int v[kNumParams];
        presetValues(t % kNumPresets, v);
        int orig[kNumParams];
        for (int i = 0; i < kNumParams; ++i) orig[i] = v[i];
        mutateValues(v, 127, seed);
        for (int i = 0; i < kNumParams; ++i) changedTotal += v[i] != orig[i];
        CHECK(v[Volume] == orig[Volume] && v[ArpMode] == orig[ArpMode] && v[VoiceMode] == orig[VoiceMode],
              "performance params must not mutate");
        Engine m;
        m.prepare(44100.f);
        for (int i = 0; i < kNumParams; ++i) m.setParam(i, v[i]);
        m.noteOn(48, 100);
        m.noteOn(60, 100);
        const double r = rmsOf(m, 150);
        CHECK(std::isfinite(r), "mutation %d not finite", t);
        if (r < 0.01) ++silent;
    }
    std::printf("  %d/%d mutations quiet, %.1f params changed on average\n", silent, trials,
                changedTotal / (double)trials);
    CHECK(silent <= trials / 20, "too many quiet mutations: %d", silent);
}

static void testDelay() {
    std::printf("delay timing\n");
    Engine e;
    e.prepare(44100.f);
    e.setTempo(120.f);
    e.setParam(DelayMix, 127);
    e.setParam(DelayTime, 4); // 1/4 = 22050 samples at 120 BPM
    e.setParam(DelayFeedback, 0);
    e.setParam(AEnvDecay, 20);
    e.setParam(AEnvSustain, 0);
    e.setParam(AEnvRelease, 10);
    run(e, 2048); // let smoothing settle
    e.noteOn(60, 127);
    std::vector<float> env;
    for (int b = 0; b < 300; ++b) {
        e.process(L, R, 128);
        float m = 0;
        for (int i = 0; i < 128; ++i) m = std::fmax(m, std::fabs(L[i]) + std::fabs(R[i]));
        env.push_back(m);
        if (b == 2) e.noteOff(60);
    }
    // Echo: the loudest block between 100 ms and 1 s after the note.
    int best = 0;
    for (int b = 35; b < 300; ++b)
        if (env[(size_t)b] > env[(size_t)best] || best == 0) best = b;
    const int echo = best * 128;
    CHECK(std::abs(echo - 22050) < 600, "echo at %d samples, expected ~22050", echo);
    CHECK(env[(size_t)best] > 0.05f, "echo too quiet (%f)", env[(size_t)best]);
}

// In-place radix-2 FFT (tests only).
static void fft(std::vector<double>& re, std::vector<double>& im) {
    const size_t n = re.size();
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) {
            std::swap(re[i], re[j]);
            std::swap(im[i], im[j]);
        }
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        const double a = -2.0 * 3.141592653589793 / (double)len;
        for (size_t i = 0; i < n; i += len)
            for (size_t k = 0; k < len / 2; ++k) {
                const double wr = std::cos(a * k), wi = std::sin(a * k);
                const size_t u = i + k, v = u + len / 2;
                const double tr = re[v] * wr - im[v] * wi, ti = re[v] * wi + im[v] * wr;
                re[v] = re[u] - tr;
                im[v] = im[u] - ti;
                re[u] += tr;
                im[u] += ti;
            }
    }
}

// Alias energy of osc 1 alone (filter open, steady level) holding `note`:
// power more than 6 bins away from every harmonic, relative to the total, in
// dB. Blackman-Harris window (sidelobes below -92 dB); audibleOut: the same
// counted below 10 kHz only.
static double aliasDb(int wave, int shape, int note, double* audibleOut = nullptr) {
    constexpr int kN = 16384;
    constexpr float kSr = 44100.f;
    Engine e;
    e.prepare(kSr);
    e.setParam(OscBalance, -64);
    e.setParam(Cutoff, 127);
    e.setParam(Resonance, 0);
    e.setParam(FilterEnvAmt, 0);
    e.setParam(KeyTrack, 0);
    e.setParam(AEnvSustain, 127); // a steady level: control-rate gain ramps would add sidebands
    e.setParam(Osc1Wave, wave);
    e.setParam(Osc1Shape, shape);
    e.noteOn(note, 127);
    run(e, 8192); // past the attack
    std::vector<double> re(kN), im(kN, 0.0);
    for (int i = 0; i < kN; i += 128) {
        e.process(L, R, 128);
        for (int j = 0; j < 128; ++j) {
            const double t = 2.0 * 3.141592653589793 * (i + j) / kN;
            const double w = 0.35875 - 0.48829 * std::cos(t) + 0.14128 * std::cos(2 * t) - 0.01168 * std::cos(3 * t);
            re[i + j] = L[j] * w;
        }
    }
    fft(re, im);
    const double f0 = 440.0 * std::pow(2.0, (note - 69) / 12.0) * kN / kSr; // in bins
    const int k10 = (int)(10000.0 * kN / kSr);
    double total = 0.0, alias = 0.0, audible = 0.0;
    for (int k = 1; k < kN / 2; ++k) {
        const double pw = re[k] * re[k] + im[k] * im[k];
        total += pw;
        if (std::fabs(k - std::round(k / f0) * f0) > 6.0) {
            alias += pw;
            if (k < k10) audible += pw;
        }
    }
    if (audibleOut) *audibleOut = 10.0 * std::log10(audible / total + 1e-30);
    return 10.0 * std::log10(alias / total + 1e-30);
}

static void testSpectral() {
    std::printf("spectral waves\n");
    const SpectralBank& b = SpectralBank::instance();

    // The bank is part of every patch that uses it: a changed formula must fail here.
    double sum = 0.0;
    for (int w = 0; w < SpectralBank::kWaves; ++w)
        for (int l = 0; l < SpectralBank::kLevels; ++l) {
            const float* t = b.table(w, l);
            const int n = SpectralBank::levelSize(l);
            for (int i = 0; i < n; ++i) sum += (double)t[i] * (double)((i % 7) + 1) * (double)(w + 1);
            CHECK(t[-1] == t[n - 1] && t[n] == t[0] && t[n + 1] == t[1], "wave %d level %d: guard samples", w, l);
        }
    // Tolerance covers libm differences between platforms, not a changed wave.
    CHECK(std::fabs(sum - -789.3327) < 0.01, "bank checksum %.6f changed: a released wave must never change", sum);

    // Level-matched to the saw, except where the peak limit (2.0) had to take
    // over: pulse-train-like waves (Sparse, Buzz) are quieter by nature.
    for (int w = 0; w < SpectralBank::kWaves; ++w) {
        const float* t = b.table(w, 0);
        const int n = SpectralBank::levelSize(0);
        double ss = 0.0, peak = 0.0;
        for (int i = 0; i < n; ++i) {
            ss += (double)t[i] * t[i];
            peak = std::fmax(peak, std::fabs(t[i]));
        }
        const double db = 20.0 * std::log10(std::sqrt(ss / n) * std::sqrt(3.0));
        CHECK(peak <= 2.0001 && db <= 0.1 && (peak > 1.99 || db > -0.5), "wave %d: rms %.2f dB, peak %.3f", w + 1, db,
              peak);
    }

    // Aliasing, below 10 kHz, against the classic (polyBLEP) saw: the hollow wave
    // and the brightest wave in the bank, which shows the interpolation limits.
    for (int note : {48, 72, 96, 115}) {
        double saw, hol, buz;
        aliasDb(0, 64, note, &saw);
        aliasDb(1, 0, note, &hol);
        aliasDb(28, 0, note, &buz);
        std::printf("  note %3d, alias below 10 kHz: saw %.1f, Hollow 1 %.1f, Buzz 4 %.1f dB\n", note, saw, hol, buz);
        CHECK(hol < -70.0 && buz < -65.0, "note %d: spectral aliasing too high", note);
    }
}

int main() {
    testSpectral();
    testArpTransport();
    testLfoBeat();
    testInfect();
    testCapturedStrain();
    testMutate();
    testDelay();
    testUnisonPoly();
    testUnisonMono();
    testArp();
    testMatrixAndRouting();
    testPresets();
    testFuzz();
    if (failures) {
        std::printf("%d failure(s)\n", failures);
        return 1;
    }
    std::printf("all engine tests passed\n");
    return 0;
}
