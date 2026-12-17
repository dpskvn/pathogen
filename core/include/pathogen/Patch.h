// SPDX-License-Identifier: MIT
// Patch (de)serialization as a flat JSON object: {"_v":1,"cutoff":96,...}.
// A captured strain follows as "strain":1 and one "s.<key>" per parameter.
// Allocation-free so it can run on the Move's audio thread.
#pragma once

#include "pathogen/Engine.h"

namespace pathogen {

constexpr int kPatchVersion = 1;
constexpr const char* kStrainKeyPrefix = "s."; // keys of the captured strain's values

// Writes the patch into buf. Returns the length written, or -1 if buf is too small.
int writePatchJson(const Engine& engine, char* buf, int bufLen);

// Applies every known key found in json; unknown keys are ignored, missing
// keys reset to their default (so a patch is always self-contained). The
// captured strain and Strain Source change only if the patch carries a strain.
void readPatchJson(Engine& engine, const char* json);

// Finds "key": <number> in a flat JSON object. Returns false if absent.
bool jsonFindInt(const char* json, const char* key, int* out);

} // namespace pathogen
