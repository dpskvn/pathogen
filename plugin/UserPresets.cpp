// SPDX-License-Identifier: AGPL-3.0-only
#include "UserPresets.h"

namespace userpresets {

namespace {

constexpr const char* kModuleId = "pathogen"; // the Move module's id: Schwung files presets under it

juce::Array<juce::File> presetFiles() {
    return folder().findChildFiles(juce::File::findFiles, false, "*.json");
}

// The patch inside a preset file: its "state" (an object, or a JSON string),
// or the whole file when it is a bare patch. Void if it is not Pathogen's.
juce::var patchOf(const juce::var& file) {
    if (!file.isObject()) return {};
    const auto module = file["module"].toString();
    if (module.isNotEmpty() && module != kModuleId) return {};
    const auto& state = file["state"];
    if (state.isObject()) return state;
    if (state.isString()) {
        const auto parsed = juce::JSON::parse(state.toString());
        return parsed.isObject() ? parsed : juce::var();
    }
    return file.hasProperty("_v") ? file : juce::var();
}

juce::String nameOf(const juce::File& f, const juce::var& file) {
    const auto n = file["name"].toString().trim();
    return n.isNotEmpty() ? n : f.getFileNameWithoutExtension();
}

// The file holding the preset of that name, if any.
juce::File find(const juce::String& name) {
    for (const auto& f : presetFiles()) {
        const auto file = juce::JSON::parse(f);
        if (!patchOf(file).isVoid() && nameOf(f, file).equalsIgnoreCase(name)) return f;
    }
    return {};
}

} // namespace

juce::File folder() {
#if JUCE_MAC
    auto dir = juce::File::getSpecialLocation(juce::File::userHomeDirectory)
                   .getChildFile("Library/Audio/Presets/Dino Paskvan/Pathogen");
#else
    auto dir = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("Pathogen/Presets");
#endif
    dir.createDirectory();
    return dir;
}

juce::String cleanName(const juce::String& name) {
    return juce::File::createLegalFileName(name.trim()).substring(0, 64).trim();
}

juce::StringArray list() {
    juce::StringArray names;
    for (const auto& f : presetFiles()) {
        const auto file = juce::JSON::parse(f);
        if (!patchOf(file).isVoid()) names.addIfNotAlreadyThere(nameOf(f, file), true);
    }
    names.sortNatural();
    return names;
}

juce::var load(const juce::String& name) {
    const auto f = find(name);
    return f.existsAsFile() ? patchOf(juce::JSON::parse(f)) : juce::var();
}

bool exists(const juce::String& name) { return find(name).existsAsFile(); }

juce::Result save(const juce::String& rawName, const juce::var& state) {
    const auto name = cleanName(rawName);
    if (name.isEmpty()) return juce::Result::fail("Give the preset a name.");
    auto* obj = new juce::DynamicObject();
    obj->setProperty("name", name);
    obj->setProperty("module", kModuleId);
    obj->setProperty("version", 1);
    obj->setProperty("state", state);
    // Replace a preset of the same name wherever it is; otherwise use the name as the file name.
    auto file = find(name);
    if (!file.existsAsFile()) file = folder().getChildFile(name + ".json");
    const auto text = juce::JSON::toString(juce::var(obj), true);
    if (!file.replaceWithText(text, false, false, "\n"))
        return juce::Result::fail("Could not write " + file.getFullPathName());
    return juce::Result::ok();
}

bool remove(const juce::String& name) {
    const auto f = find(name);
    return f.existsAsFile() && f.deleteFile();
}

} // namespace userpresets
