// SPDX-License-Identifier: MIT
// Prints engine facts the UI needs as JSON: full option names, which parameters
// Infect blends, the values of every factory preset (Infect "strain") and a
// 128-point picture of each spectral wave (one cycle, the engine's own tables).
// Merged into plugin/ui/parameters.json by tools/gen_ui_spec.py.
#include <cstdio>

#include "pathogen/Mutate.h"
#include "pathogen/Params.h"
#include "pathogen/Presets.h"
#include "pathogen/Spectral.h"

using namespace pathogen;

static void putString(const char* s) {
    std::putchar('"');
    for (; *s; ++s) {
        if (*s == '"' || *s == '\\') std::putchar('\\');
        std::putchar(*s);
    }
    std::putchar('"');
}

int main() {
    std::printf("{\"long_options\":{");
    bool first = true;
    for (int id = 0; id < kNumParams; ++id) {
        const ParamInfo& p = kParamInfo[id];
        if (p.kind != ParamKind::Choice || !p.options) continue;
        std::printf("%s\"%s\":[", first ? "" : ",", p.key);
        first = false;
        for (int i = 0; i <= p.max - p.min; ++i) {
            if (i) std::putchar(',');
            putString(optionLongName(id, i));
        }
        std::putchar(']');
    }
    std::printf("},\"morphs\":{");
    for (int id = 0; id < kNumParams; ++id)
        std::printf("%s\"%s\":%s", id ? "," : "", kParamInfo[id].key, isMorphable(id) ? "true" : "false");
    std::printf("},\"strains\":[");
    for (int s = 0; s < kNumPresets; ++s) {
        int v[kNumParams];
        presetValues(s, v);
        std::printf("%s{\"name\":", s ? "," : "");
        putString(kPresets[s].name);
        std::printf(",\"values\":{");
        for (int id = 0; id < kNumParams; ++id) {
            // Enums are option indices on the wire (Choice params all start at 0).
            std::printf("%s\"%s\":%d", id ? "," : "", kParamInfo[id].key, v[id] - (kParamInfo[id].kind == ParamKind::Choice ? kParamInfo[id].min : 0));
        }
        std::printf("}}");
    }
    std::printf("],\"spectral\":[");
    // Level 4 holds 32 harmonics: 128 points draw it without aliasing.
    const SpectralBank& bank = SpectralBank::instance();
    for (int w = 0; w < SpectralBank::kWaves; ++w) {
        const float* t = bank.table(w, 4);
        const int step = SpectralBank::levelSize(4) / 128;
        std::printf("%s[", w ? "," : "");
        for (int i = 0; i < 128; ++i) std::printf("%s%.3f", i ? "," : "", t[i * step]);
        std::putchar(']');
    }
    std::printf("]}\n");
    return 0;
}
