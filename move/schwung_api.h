// SPDX-License-Identifier: MIT
// Minimal re-declaration of the Schwung plugin ABI (src/host/plugin_api_v1.h
// in the Schwung repository) so this module builds stand-alone. Layout must
// match the host exactly, including the reserved tail.
#pragma once

#include <stddef.h>
#include <stdint.h>

extern "C" {

#define MOVE_SAMPLE_RATE 44100
#define MOVE_FRAMES_PER_BLOCK 128
#define MOVE_MIDI_SOURCE_INTERNAL 0
#define MOVE_MIDI_SOURCE_EXTERNAL 2
#define MOVE_MIDI_SOURCE_HOST 3
#define MOVE_MIDI_SOURCE_FX_BROADCAST 4
#define MOVE_MIDI_SOURCE_TOUCH 5

typedef int (*move_mod_emit_value_fn)(void* ctx, const char* source_id, const char* target, const char* param,
                                      float signal, float depth, float offset, int bipolar, int enabled);
typedef void (*move_mod_clear_source_fn)(void* ctx, const char* source_id);

typedef struct host_api_v1 {
    uint32_t api_version;
    int sample_rate;
    int frames_per_block;
    uint8_t* mapped_memory;
    int audio_out_offset;
    int audio_in_offset;
    void (*log)(const char* msg); // never from the audio thread
    int (*midi_send_internal)(const uint8_t* msg, int len);
    int (*midi_send_external)(const uint8_t* msg, int len);
    int (*get_clock_status)(void);
    move_mod_emit_value_fn mod_emit_value;
    move_mod_clear_source_fn mod_clear_source;
    void* mod_host_ctx;
    float (*get_bpm)(void);
    int (*midi_inject_to_move)(const uint8_t* msg, int len);
    int (*slot_recv_channel)(void* instance);
    double (*get_beat_position)(void);
    void* reserved[8];
} host_api_v1_t;

#define MOVE_PLUGIN_API_VERSION_2 2

typedef struct plugin_api_v2 {
    uint32_t api_version;
    void* (*create_instance)(const char* module_dir, const char* json_defaults);
    void (*destroy_instance)(void* instance);
    void (*on_midi)(void* instance, const uint8_t* msg, int len, int source);
    void (*set_param)(void* instance, const char* key, const char* val);
    int (*get_param)(void* instance, const char* key, char* buf, int buf_len);
    int (*get_error)(void* instance, char* buf, int buf_len);
    void (*render_block)(void* instance, int16_t* out_interleaved_lr, int frames);
} plugin_api_v2_t;

} // extern "C"

#if defined(__LP64__) || defined(__aarch64__)
static_assert(offsetof(host_api_v1_t, reserved) == 120, "host_api_v1_t layout must match the Schwung host");
#endif
