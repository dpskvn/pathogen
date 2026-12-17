// SPDX-License-Identifier: MIT
#include "pathogen/Patch.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace pathogen {

int writePatchJson(const Engine& engine, char* buf, int bufLen) {
    int off = std::snprintf(buf, (size_t)bufLen, "{\"_v\":%d", kPatchVersion);
    if (off < 0 || off >= bufLen) return -1;
    for (int i = 0; i < kNumParams; ++i) {
        const int w = std::snprintf(buf + off, (size_t)(bufLen - off), ",\"%s\":%d", kParamInfo[i].key,
                                    engine.getParam(i));
        if (w < 0 || w >= bufLen - off) return -1;
        off += w;
    }
    if (engine.hasCapturedStrain()) {
        const int w = std::snprintf(buf + off, (size_t)(bufLen - off), ",\"strain\":1");
        if (w < 0 || w >= bufLen - off) return -1;
        off += w;
        for (int i = 0; i < kNumParams; ++i) {
            const int n = std::snprintf(buf + off, (size_t)(bufLen - off), ",\"%s%s\":%d", kStrainKeyPrefix,
                                        kParamInfo[i].key, engine.capturedStrain(i));
            if (n < 0 || n >= bufLen - off) return -1;
            off += n;
        }
    }
    if (off + 2 > bufLen) return -1;
    buf[off++] = '}';
    buf[off] = '\0';
    return off;
}

namespace {

// Finds "key": in json[from, to) and parses the number after it. On success
// *next points just past the number.
bool findIntIn(const char* from, const char* to, const char* key, int* out, const char** next) {
    const size_t klen = std::strlen(key);
    for (const char* p = std::strchr(from, '"'); p && p < to; p = std::strchr(p + 1, '"')) {
        if (std::strncmp(p + 1, key, klen) != 0 || p[1 + klen] != '"') continue;
        const char* q = p + 2 + klen;
        while (*q == ' ' || *q == '\t' || *q == '\n' || *q == '\r') ++q;
        if (*q != ':') continue;
        ++q;
        char* end = nullptr;
        const double d = std::strtod(q, &end);
        if (end == q) return false;
        *out = (int)(d < 0 ? d - 0.5 : d + 0.5);
        if (next) *next = end;
        return true;
    }
    return false;
}

// Patches are written in table order, so each key is usually just after the
// previous one: search from there, then wrap around. Keeps reading linear.
struct Cursor {
    const char* json;
    const char* end;
    const char* at;
    bool find(const char* key, int* out) {
        const char* next = nullptr;
        if (findIntIn(at, end, key, out, &next) || findIntIn(json, at, key, out, &next)) {
            at = next;
            return true;
        }
        return false;
    }
};

} // namespace

bool jsonFindInt(const char* json, const char* key, int* out) {
    return findIntIn(json, json + std::strlen(json), key, out, nullptr);
}

void readPatchJson(Engine& engine, const char* json) {
    if (!json) return;
    // A patch that carries no captured strain leaves the current one, and its
    // Strain Source, as they are: capture a sound, load another, infect.
    int flag = 0;
    const bool hasStrain = jsonFindInt(json, "strain", &flag) && flag == 1;
    Cursor c{json, json + std::strlen(json), json};
    for (int i = 0; i < kNumParams; ++i) {
        if (i == StrainSource && !hasStrain) continue;
        int v;
        engine.setParam(i, c.find(kParamInfo[i].key, &v) ? v : kParamInfo[i].def);
    }
    if (!hasStrain) return;
    int strain[kNumParams];
    char key[64];
    for (int i = 0; i < kNumParams; ++i) {
        std::snprintf(key, sizeof key, "%s%s", kStrainKeyPrefix, kParamInfo[i].key);
        if (!c.find(key, &strain[i])) strain[i] = kParamInfo[i].def;
    }
    engine.setCapturedStrain(strain);
}

} // namespace pathogen
