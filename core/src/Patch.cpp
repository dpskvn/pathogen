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
    if (off + 2 > bufLen) return -1;
    buf[off++] = '}';
    buf[off] = '\0';
    return off;
}

// Finds "key": in json and parses the number after it.
bool jsonFindInt(const char* json, const char* key, int* out) {
    const size_t klen = std::strlen(key);
    for (const char* p = std::strchr(json, '"'); p; p = std::strchr(p + 1, '"')) {
        if (std::strncmp(p + 1, key, klen) != 0 || p[1 + klen] != '"') continue;
        const char* q = p + 2 + klen;
        while (*q == ' ' || *q == '\t' || *q == '\n' || *q == '\r') ++q;
        if (*q != ':') continue;
        ++q;
        char* end = nullptr;
        const double d = std::strtod(q, &end);
        if (end == q) return false;
        *out = (int)(d < 0 ? d - 0.5 : d + 0.5);
        return true;
    }
    return false;
}

void readPatchJson(Engine& engine, const char* json) {
    if (!json) return;
    for (int i = 0; i < kNumParams; ++i) {
        int v;
        engine.setParam(i, jsonFindInt(json, kParamInfo[i].key, &v) ? v : kParamInfo[i].def);
    }
}

} // namespace pathogen
