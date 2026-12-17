// SPDX-License-Identifier: MIT
// Factory presets, shared by the Move module and the desktop plugin.
// A preset lists only the parameters that differ from the defaults.
#pragma once

#include "pathogen/Engine.h"

namespace pathogen {

struct PresetValue {
    int id;
    int value;
};

struct Preset {
    const char* name;
    const PresetValue* values;
    int count;
};

extern const Preset kPresets[];
extern const int kNumPresets;

// Returns -1 if no preset has that name (case-insensitive).
int findPreset(const char* name);

// Fills out[kNumParams] with the preset's full parameter set.
void presetValues(int index, int* out);

// Applies the preset to the engine. Continuous parameters glide to their new
// values over a few milliseconds, so switching presets while playing is smooth.
// Strain Source is left alone, so a captured strain stays selected.
void applyPreset(Engine& engine, int index);

} // namespace pathogen
