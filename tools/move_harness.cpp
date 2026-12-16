// SPDX-License-Identifier: MIT
// move-harness: loads the Move module (built natively) the way the Schwung
// host does and exercises its API, so the module can be checked without a Move.
//
//   move-harness path/to/dsp.(so|dylib) [out_dir]
#include <dlfcn.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../move/schwung_api.h"

static int failures = 0;
#define CHECK(cond, ...)                         \
    do {                                         \
        if (!(cond)) {                           \
            fprintf(stderr, "FAIL: " __VA_ARGS__); \
            fprintf(stderr, "\n");               \
            ++failures;                          \
        }                                        \
    } while (0)

static bool python_json_ok(const char* s) {
    const size_t n = strlen(s);
    return n > 2 && s[0] == '{' && s[n - 1] == '}';
}

static void hostLog(const char* m) { printf("[host log] %s\n", m); }

static void dump(const char* dir, const char* name, const char* text) {
    if (!dir) return;
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    FILE* f = fopen(path, "w");
    if (!f) return;
    fputs(text, f);
    fclose(f);
}

static double renderRms(plugin_api_v2_t* api, void* inst, int blocks) {
    int16_t buf[2 * MOVE_FRAMES_PER_BLOCK];
    double sum = 0;
    for (int b = 0; b < blocks; ++b) {
        api->render_block(inst, buf, MOVE_FRAMES_PER_BLOCK);
        for (int i = 0; i < 2 * MOVE_FRAMES_PER_BLOCK; ++i) sum += (double)buf[i] * buf[i];
    }
    return sqrt(sum / (blocks * 2.0 * MOVE_FRAMES_PER_BLOCK)) / 32768.0;
}

int main(int argc, char** argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s dsp.so [out_dir]\n", argv[0]);
        return 2;
    }
    const char* outDir = argc > 2 ? argv[2] : nullptr;
    void* so = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!so) {
        fprintf(stderr, "dlopen: %s\n", dlerror());
        return 1;
    }
    typedef plugin_api_v2_t* (*init_fn)(const host_api_v1_t*);
    init_fn init = (init_fn)dlsym(so, "move_plugin_init_v2");
    CHECK(init, "move_plugin_init_v2 not exported");
    if (!init) return 1;

    host_api_v1_t host;
    memset(&host, 0, sizeof host);
    host.api_version = 1;
    host.sample_rate = MOVE_SAMPLE_RATE;
    host.frames_per_block = MOVE_FRAMES_PER_BLOCK;
    host.log = hostLog;

    plugin_api_v2_t* api = init(&host);
    CHECK(api && api->api_version == 2, "api_version != 2");
    void* inst = api->create_instance(".", "{}");
    CHECK(inst, "create_instance returned NULL");

    static char buf[262144];
    int n = api->get_param(inst, "chain_params", buf, sizeof buf);
    CHECK(n > 0 && n < 65536, "chain_params length %d", n);
    dump(outDir, "chain_params.json", buf);
    printf("chain_params: %d bytes\n", n);
    static char chainParams[65536];
    snprintf(chainParams, sizeof chainParams, "%s", buf);

    n = api->get_param(inst, "ui_hierarchy", buf, sizeof buf);
    CHECK(n > 0, "ui_hierarchy length %d", n);
    dump(outDir, "ui_hierarchy.json", buf);
    {
        // On each page (8 knobs per bank): no knob listed twice (an unfilled slot
        // once leaked as a copy of parameter 0 everywhere), and no two knobs with
        // the same label on the Move's display (two once both read "Shape").
        auto shortName = [](const char* key, char* out, size_t cap) {
            char pat[64];
            snprintf(pat, sizeof pat, "{\"key\":\"%s\",", key);
            const char* p = strstr(chainParams, pat);
            const char* s = p ? strstr(p, "\"short_name\":\"") : nullptr;
            const char* e = s ? strchr(s + 14, '"') : nullptr;
            if (!e) return false;
            snprintf(out, cap, "%.*s", (int)(e - s - 14), s + 14);
            return true;
        };
        int pages = 0, dupes = 0, sameLabel = 0, unknown = 0;
        for (const char* p = strstr(buf, "\"knobs\":["); p; p = strstr(p, "\"knobs\":[")) {
            p += 9;
            const char* end = strchr(p, ']');
            if (!end) break;
            char keys[16][32], labels[16][32];
            int count = 0; // slots, nulls included
            for (const char* q = p; q < end && count < 16;) {
                while (q < end && (*q == ',' || *q == ' ')) ++q;
                if (q >= end) break;
                if (strncmp(q, "null", 4) == 0) {
                    keys[count][0] = labels[count][0] = 0;
                    ++count;
                    q += 4;
                    continue;
                }
                const char* b = (*q == '"') ? strchr(q + 1, '"') : nullptr;
                if (!b || b >= end) break;
                snprintf(keys[count], sizeof keys[0], "%.*s", (int)(b - q - 1), q + 1);
                if (!shortName(keys[count], labels[count], sizeof labels[0])) {
                    ++unknown;
                    printf("  page %d: %s is not in chain_params\n", pages, keys[count]);
                    labels[count][0] = 0;
                }
                ++count;
                q = b + 1;
            }
            for (int i = 0; i < count; ++i)
                for (int j = i + 1; j < count; ++j) {
                    if (!keys[i][0] || !keys[j][0]) continue;
                    if (strcmp(keys[i], keys[j]) == 0) {
                        ++dupes;
                        printf("  page %d lists %s twice\n", pages, keys[i]);
                    } else if (i / 8 == j / 8 && labels[i][0] && strcmp(labels[i], labels[j]) == 0) {
                        ++sameLabel;
                        printf("  page %d: %s and %s are both labelled \"%s\"\n", pages, keys[i], keys[j], labels[i]);
                    }
                }
            ++pages;
            p = end;
        }
        CHECK(pages > 0 && dupes == 0, "ui_hierarchy: %d duplicated knobs across %d pages", dupes, pages);
        CHECK(sameLabel == 0, "ui_hierarchy: %d pairs of knobs share a label on one page", sameLabel);
        CHECK(unknown == 0, "ui_hierarchy: %d knobs are not in chain_params", unknown);
    }
    printf("ui_hierarchy: %d bytes\n", n);

    // Small buffers must fail cleanly, not truncate.
    char tiny[16];
    CHECK(api->get_param(inst, "chain_params", tiny, sizeof tiny) == -1, "small buffer not rejected");
    CHECK(api->get_param(inst, "nonexistent", buf, sizeof buf) == -1, "unknown key not rejected");

    // Silence before notes
    CHECK(renderRms(api, inst, 20) == 0.0, "output not silent before any note");

    // Note on -> sound
    const uint8_t on[3] = {0x90, 60, 100}, off[3] = {0x80, 60, 0};
    api->on_midi(inst, on, 3, MOVE_MIDI_SOURCE_INTERNAL);
    double rms = renderRms(api, inst, 100);
    printf("note rms: %.3f\n", rms);
    CHECK(rms > 0.01, "note produced no sound");
    api->on_midi(inst, off, 3, MOVE_MIDI_SOURCE_INTERNAL);
    renderRms(api, inst, 2000);
    CHECK(renderRms(api, inst, 10) == 0.0, "voice did not release to silence");

    // Params: numeric, float-formatted, enum by index and by name, clamping
    api->set_param(inst, "cutoff", "42");
    api->get_param(inst, "cutoff", buf, sizeof buf);
    CHECK(strcmp(buf, "42") == 0, "cutoff readback %s", buf);
    api->set_param(inst, "cutoff", "43.000000");
    api->get_param(inst, "cutoff", buf, sizeof buf);
    CHECK(strcmp(buf, "43") == 0, "float cutoff readback %s", buf);
    api->set_param(inst, "filter_mode", "HP");
    api->get_param(inst, "filter_mode", buf, sizeof buf);
    CHECK(strcmp(buf, "3") == 0, "enum by name readback %s", buf);
    api->set_param(inst, "filter_mode", "1");
    api->get_param(inst, "filter_mode", buf, sizeof buf);
    CHECK(strcmp(buf, "1") == 0, "enum by index readback %s", buf);
    api->set_param(inst, "resonance", "999");
    api->get_param(inst, "resonance", buf, sizeof buf);
    CHECK(strcmp(buf, "127") == 0, "clamp readback %s", buf);

    // State round trip into a second instance
    api->set_param(inst, "osc2_semi", "-7");
    n = api->get_param(inst, "state", buf, sizeof buf);
    CHECK(n > 0, "state length %d", n);
    dump(outDir, "state.json", buf);
    void* inst2 = api->create_instance(".", "{}");
    api->set_param(inst2, "state", buf);
    static char buf2[262144];
    api->get_param(inst2, "state", buf2, sizeof buf2);
    CHECK(strcmp(buf, buf2) == 0, "state round trip differs");

    // Odd block sizes and MIDI from other sources
    int16_t odd[2 * 300];
    api->on_midi(inst, on, 3, MOVE_MIDI_SOURCE_EXTERNAL);
    api->render_block(inst, odd, 300);
    api->render_block(inst, odd, 1);
    const uint8_t bend[3] = {0xE0, 0, 127}, cc[3] = {0xB0, 123, 0};
    api->on_midi(inst, bend, 3, 0);
    api->on_midi(inst, cc, 3, 0);

    // Polyphony stress: more notes than voices
    for (int k = 0; k < 24; ++k) {
        const uint8_t m[3] = {0x90, (uint8_t)(40 + k), 127};
        api->on_midi(inst, m, 3, 0);
        renderRms(api, inst, 1);
    }
    rms = renderRms(api, inst, 50);
    CHECK(rms > 0.01 && rms < 1.0, "poly stress rms %.3f", rms);

    // Factory presets: count, name, select by index and by name, survive state round trip
    api->get_param(inst, "preset_count", buf, sizeof buf);
    const int presetCount = atoi(buf);
    CHECK(presetCount > 1, "preset_count %s", buf);
    printf("presets: %d\n", presetCount);
    for (int p = 0; p < presetCount; ++p) {
        char idx[8];
        snprintf(idx, sizeof idx, "%d", p);
        api->set_param(inst, "preset", idx);
        api->get_param(inst, "preset_name", buf, sizeof buf);
        printf("  %2d %s\n", p, buf);
        api->get_param(inst, "preset", buf2, sizeof buf2);
        CHECK(atoi(buf2) == p, "preset readback %s != %d", buf2, p);
    }
    api->set_param(inst, "preset_name", "Acid Infection");
    api->get_param(inst, "voice_mode", buf, sizeof buf);
    CHECK(strcmp(buf, "1") == 0, "Acid Infection should be mono, got %s", buf);
    api->get_param(inst, "state", buf, sizeof buf);
    CHECK(python_json_ok(buf), "state not a JSON object");
    api->set_param(inst2, "state", buf);
    api->get_param(inst2, "preset_name", buf2, sizeof buf2);
    CHECK(strcmp(buf2, "Acid Infection") == 0, "preset name after state restore: %s", buf2);
    api->set_param(inst, "preset", "999"); // out of range: ignored
    api->get_param(inst, "preset_name", buf, sizeof buf);
    CHECK(strcmp(buf, "Acid Infection") == 0, "out-of-range preset changed name to %s", buf);

    // Mutate trigger: "-"/"0" must do nothing, "Go!" mutates.
    api->get_param(inst, "mutate", buf, sizeof buf);
    CHECK(strcmp(buf, "-") == 0, "mutate should report \"-\", got %s", buf);
    api->set_param(inst, "mutate_depth", "127");
    api->get_param(inst, "state", buf, sizeof buf);
    api->set_param(inst, "mutate", "0");
    api->set_param(inst, "mutate", "-");
    api->get_param(inst, "state", buf2, sizeof buf2);
    CHECK(strcmp(buf, buf2) == 0, "mutate \"0\" or \"-\" changed the patch");
    api->set_param(inst, "mutate", "Go!");
    api->get_param(inst, "state", buf2, sizeof buf2);
    CHECK(strcmp(buf, buf2) != 0, "mutate Go! did not change the patch");

    api->destroy_instance(inst2);
    api->destroy_instance(inst);
    dlclose(so);

    if (failures) {
        printf("%d check(s) failed\n", failures);
        return 1;
    }
    printf("all checks passed\n");
    return 0;
}
