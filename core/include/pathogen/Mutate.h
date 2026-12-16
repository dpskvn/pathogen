// SPDX-License-Identifier: MIT
// Mutation: musically constrained randomization of a patch.
#pragma once

#include <cstdint>

#include "pathogen/Params.h"

namespace pathogen {

// Mutates values[kNumParams] in place. depth 0..127 controls how far it
// wanders; performance settings (volume, arp, voice mode, unison, effects,
// infection) are never touched, and the result is always audible.
void mutateValues(int* values, int depth, uint32_t& seed);

// True for parameters that Infect morphs toward its target preset.
bool isMorphable(int id);

} // namespace pathogen
