// SPDX-License-Identifier: AGPL-3.0-only
// User presets: one JSON file per sound, in the format Schwung's "My Presets"
// uses on the Move, so a file saved here can be uploaded to
// /data/UserData/schwung/presets/pathogen/ and a file saved on the Move loads here:
//
//   {"name": "Fat Brass", "module": "pathogen", "version": 1, "state": {<patch>}}
//
// <patch> is the module's state: {"_v":1,"cutoff":96,...,"preset":4}, plus the
// captured strain when there is one (see core/include/pathogen/Patch.h).
// Message thread only: everything here touches files.
#pragma once

#include <juce_core/juce_core.h>

namespace userpresets {

// ~/Library/Audio/Presets/Dino Paskvan/Pathogen on macOS,
// Documents\Pathogen\Presets on Windows. Created when first needed.
juce::File folder();

// Preset names, sorted case-insensitively. A file's name is its "name" field,
// or the file name when it has none; files for other modules are left out.
juce::StringArray list();

// The patch object saved under that name, or a void var.
juce::var load(const juce::String& name);

// Saves state under name, replacing a preset of the same name.
juce::Result save(const juce::String& name, const juce::var& state);

bool exists(const juce::String& name);
bool remove(const juce::String& name);

// Trims and limits a name to something that works as a file name everywhere.
juce::String cleanName(const juce::String& name);

} // namespace userpresets
