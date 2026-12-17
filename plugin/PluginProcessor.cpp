// SPDX-License-Identifier: AGPL-3.0-only
#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <algorithm>
#include <cmath>

#include "pathogen/Mutate.h"
#include "pathogen/Patch.h"
#include "pathogen/Presets.h"

using namespace pathogen;

namespace {
constexpr int kDesktopPolyphony = 16;
}

PathogenProcessor::PathogenProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PATHOGEN", createLayout()) {
    for (int i = 0; i < kNumParams; ++i) raw[(size_t)i] = apvts.getRawParameterValue(kParamInfo[i].key);
    mutateButton = apvts.getRawParameterValue("mutate");
    mutateSeed ^= (uint32_t)juce::Time::currentTimeMillis();
    startTimerHz(20);
}

void PathogenProcessor::setParamValue(int id, int value) {
    if (auto* p = dynamic_cast<juce::RangedAudioParameter*>(apvts.getParameter(kParamInfo[id].key))) {
        const int v = kParamInfo[id].kind == ParamKind::Choice ? value - kParamInfo[id].min : value;
        p->setValueNotifyingHost(p->convertTo0to1((float)v));
    }
}

int PathogenProcessor::paramValue(int id) const {
    const int v = (int)std::lround(raw[(size_t)id]->load());
    return kParamInfo[id].kind == ParamKind::Choice ? v + kParamInfo[id].min : v;
}

void PathogenProcessor::timerCallback() {
    // "Mutate" is a momentary button: mutate the patch, then pop it back up.
    if (mutateButton->load() < 0.5f) return;
    mutate();
    if (auto* b = apvts.getParameter("mutate")) b->setValueNotifyingHost(0.f);
}

juce::StringArray PathogenProcessor::mutate() {
    int values[kNumParams];
    for (int i = 0; i < kNumParams; ++i) values[i] = paramValue(i);
    int before[kNumParams];
    std::copy(values, values + kNumParams, before);
    mutateValues(values, values[MutateDepth], mutateSeed);
    juce::StringArray changed;
    for (int i = 0; i < kNumParams; ++i)
        if (values[i] != before[i]) {
            setParamValue(i, values[i]);
            changed.add(kParamInfo[i].key);
        }
    return changed;
}

juce::AudioProcessorValueTreeState::ParameterLayout PathogenProcessor::createLayout() {
    // Built from the shared parameter table, so it always matches the Move module.
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (int i = 0; i < kNumParams; ++i) {
        const ParamInfo& p = kParamInfo[i];
        const juce::ParameterID id{p.key, 1};
        if (p.kind == ParamKind::Choice) {
            juce::StringArray options;
            for (int k = 0; k <= p.max - p.min; ++k) options.add(optionLongName(i, k));
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, p.name, options, p.def - p.min));
        } else {
            auto attrs = juce::AudioParameterIntAttributes{};
            if (p.unit) attrs = attrs.withLabel(p.unit);
            layout.add(std::make_unique<juce::AudioParameterInt>(id, p.name, p.min, p.max, p.def, attrs));
        }
    }
    // Plugin-only momentary button (on the Move, Mutate is a Schwung trigger).
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"mutate", 1}, "Mutate!", false));
    return layout;
}

bool PathogenProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void PathogenProcessor::prepareToPlay(double sampleRate, int) {
    engine.prepare((float)sampleRate);
    engine.setPolyphony(kDesktopPolyphony);
    syncParams();
}

void PathogenProcessor::syncParams() {
    for (int i = 0; i < kNumParams; ++i) {
        const int v = (int)std::lround(raw[(size_t)i]->load(std::memory_order_relaxed));
        // Choice parameters report their index; the table's range starts at min.
        engine.setParam(i, kParamInfo[i].kind == ParamKind::Choice ? v + kParamInfo[i].min : v);
    }
}

void PathogenProcessor::handleMidi(const juce::MidiMessage& m) {
    if (m.isNoteOn()) engine.noteOn(m.getNoteNumber(), m.getVelocity());
    else if (m.isNoteOff()) engine.noteOff(m.getNoteNumber());
    else if (m.isPitchWheel()) engine.pitchBend(m.getPitchWheelValue() - 8192);
    else if (m.isSustainPedalOn()) engine.sustainPedal(true);
    else if (m.isSustainPedalOff()) engine.sustainPedal(false);
    else if (m.isAllNotesOff()) engine.allNotesOff();
    else if (m.isAllSoundOff()) engine.allSoundOff();
    else if (m.isController() && m.getControllerNumber() == 1) engine.modWheel(m.getControllerValue());
    else if (m.isChannelPressure()) engine.channelPressure(m.getChannelPressureValue());
    else if (m.isAftertouch()) engine.polyPressure(m.getNoteNumber(), m.getAfterTouchValue());
}

void PathogenProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    pullStrain();
    syncParams(); // engine ignores values that did not change
    if (const int t = pendingTestNote.exchange(-1); t >= 0) {
        if (t) engine.noteOn(60, 100);
        else engine.noteOff(60);
    }
    double beat = -1.0; // transport stopped: the arp free-runs
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition()) {
            if (auto bpm = pos->getBpm()) engine.setTempo((float)*bpm);
            if (pos->getIsPlaying())
                if (auto ppq = pos->getPpqPosition()) beat = juce::jmax(0.0, *ppq);
        }
    engine.setTransport(beat);

    const int numSamples = buffer.getNumSamples();
    const int numCh = buffer.getNumChannels();
    if (numCh == 0) return;
    float* L = buffer.getWritePointer(0);
    float* R = numCh > 1 ? buffer.getWritePointer(1) : nullptr;

    // Mono output: render the right channel into a scratch buffer and fold it in.
    float scratch[512];

    auto render = [&](int start, int len) {
        while (len > 0) {
            if (R) {
                engine.process(L + start, R + start, len);
                return;
            }
            const int n = len < 512 ? len : 512;
            engine.process(L + start, scratch, n);
            for (int i = 0; i < n; ++i) L[start + i] = 0.5f * (L[start + i] + scratch[i]);
            start += n;
            len -= n;
        }
    };

    int pos = 0;
    for (const auto meta : midi) {
        const int at = juce::jlimit(0, numSamples, meta.samplePosition);
        if (at > pos) {
            render(pos, at - pos);
            pos = at;
        }
        handleMidi(meta.getMessage());
    }
    if (pos < numSamples) render(pos, numSamples - pos);

    // Feed the editor's scope (cheap: one store per sample, no locks).
    int w = scopeWrite.load(std::memory_order_relaxed);
    for (int i = 0; i < numSamples; ++i) {
        scope[(size_t)w].store(R ? 0.5f * (L[i] + R[i]) : L[i], std::memory_order_relaxed);
        w = (w + 1) & (kScopeSize - 1);
    }
    scopeWrite.store(w, std::memory_order_release);
    voicesSounding.store(engine.activeVoices(), std::memory_order_relaxed);
    for (int ch = 2; ch < numCh; ++ch) buffer.clear(ch, 0, numSamples);
}

int PathogenProcessor::getNumPrograms() { return kNumPresets; }

const juce::String PathogenProcessor::getProgramName(int index) {
    return (index >= 0 && index < kNumPresets) ? juce::String(kPresets[index].name) : juce::String();
}

void PathogenProcessor::setCurrentProgram(int index) {
    if (index < 0 || index >= kNumPresets) return;
    currentProgram = index;
    setUserPresetName({});
    int values[kNumParams];
    presetValues(index, values);
    // Go through the parameters (not the engine) so the host and UI see the change.
    // Strain Source stays, as in the engine's applyPreset: a captured strain outlives presets.
    for (int i = 0; i < kNumParams; ++i)
        if (i != StrainSource) setParamValue(i, values[i]);
}

// ---------------------------------------------------------------------------
// Captured strain and user presets

void PathogenProcessor::setStrain(const int* values, const juce::String& name) {
    {
        const juce::ScopedLock sl(lock);
        hasStrain = values != nullptr;
        for (int i = 0; i < kNumParams; ++i)
            strainVals[(size_t)i] = values ? clampParam(i, values[i]) : kParamInfo[i].def;
        strainName = values ? name : juce::String();
        // Sequence lock: odd while writing, so the audio thread skips a half-written strain.
        const uint32_t seq = sharedSeq.load(std::memory_order_relaxed);
        sharedSeq.store(seq + 1, std::memory_order_relaxed);
        std::atomic_thread_fence(std::memory_order_release);
        for (int i = 0; i < kNumParams; ++i) shared[(size_t)i].store(strainVals[(size_t)i], std::memory_order_relaxed);
        sharedHas.store(hasStrain, std::memory_order_relaxed);
        sharedSeq.store(seq + 2, std::memory_order_release);
    }
    ++serial;
}

void PathogenProcessor::pullStrain() {
    const uint32_t seq = sharedSeq.load(std::memory_order_acquire);
    if (seq == strainSeen || (seq & 1u)) return;
    int values[kNumParams];
    for (int i = 0; i < kNumParams; ++i) values[i] = shared[(size_t)i].load(std::memory_order_relaxed);
    const bool has = sharedHas.load(std::memory_order_relaxed);
    std::atomic_thread_fence(std::memory_order_acquire);
    if (sharedSeq.load(std::memory_order_relaxed) != seq) return; // written meanwhile: next block
    engine.setCapturedStrain(has ? values : nullptr);
    strainSeen = seq;
}

juce::var PathogenProcessor::patchState() const {
    auto* o = new juce::DynamicObject();
    o->setProperty("_v", kPatchVersion);
    for (int i = 0; i < kNumParams; ++i) o->setProperty(kParamInfo[i].key, paramValue(i));
    o->setProperty("preset", currentProgram.load());
    const juce::ScopedLock sl(lock);
    if (hasStrain) {
        o->setProperty("strain", 1);
        for (int i = 0; i < kNumParams; ++i)
            o->setProperty(juce::String(kStrainKeyPrefix) + kParamInfo[i].key, strainVals[(size_t)i]);
        o->setProperty("strain_name", strainName); // plugin only; the Move ignores it
    }
    return juce::var(o);
}

namespace {
// A patch value as an int, or fallback when it is missing or not a number.
int patchInt(const juce::var& state, const juce::String& key, int fallback) {
    const auto& v = state[juce::Identifier(key)];
    return (v.isInt() || v.isInt64() || v.isDouble() || v.isBool()) ? (int)std::lround((double)v) : fallback;
}
} // namespace

void PathogenProcessor::applyPatchState(const juce::var& state) {
    if (!state.isObject()) return;
    const bool withStrain = patchInt(state, "strain", 0) == 1;
    if (withStrain) {
        int values[kNumParams];
        for (int i = 0; i < kNumParams; ++i)
            values[i] = patchInt(state, juce::String(kStrainKeyPrefix) + kParamInfo[i].key, kParamInfo[i].def);
        setStrain(values, state["strain_name"].toString());
    }
    for (int i = 0; i < kNumParams; ++i) {
        if (i == StrainSource && !withStrain) continue; // keep the current strain selected
        setParamValue(i, clampParam(i, patchInt(state, kParamInfo[i].key, kParamInfo[i].def)));
    }
    const int program = patchInt(state, "preset", -1);
    if (program >= 0 && program < kNumPresets) currentProgram = program;
}

juce::String PathogenProcessor::userPresetName() const {
    const juce::ScopedLock sl(lock);
    return userName;
}

void PathogenProcessor::setUserPresetName(const juce::String& name) {
    {
        const juce::ScopedLock sl(lock);
        if (userName == name) return;
        userName = name;
    }
    ++serial;
}

void PathogenProcessor::captureStrain() {
    int values[kNumParams];
    for (int i = 0; i < kNumParams; ++i) values[i] = paramValue(i);
    auto name = userPresetName();
    if (name.isEmpty()) name = getProgramName(currentProgram.load());
    setStrain(values, name);
    setParamValue(StrainSource, 1);
}

bool PathogenProcessor::setStrainFromPatch(const juce::var& state, const juce::String& name) {
    if (!state.isObject()) return false;
    int values[kNumParams];
    for (int i = 0; i < kNumParams; ++i)
        values[i] = clampParam(i, patchInt(state, kParamInfo[i].key, kParamInfo[i].def));
    setStrain(values, name);
    setParamValue(StrainSource, 1);
    return true;
}

juce::var PathogenProcessor::strainInfo() const {
    const juce::ScopedLock sl(lock);
    if (!hasStrain) return {};
    auto* values = new juce::DynamicObject();
    for (int i = 0; i < kNumParams; ++i) // enums as option indices, as the UI reads them
        values->setProperty(kParamInfo[i].key, strainVals[(size_t)i] -
                                                   (kParamInfo[i].kind == ParamKind::Choice ? kParamInfo[i].min : 0));
    auto* o = new juce::DynamicObject();
    o->setProperty("name", strainName);
    o->setProperty("values", juce::var(values));
    return juce::var(o);
}

void PathogenProcessor::readScope(float* dest, int count) const {
    count = juce::jmin(count, kScopeSize);
    const int end = scopeWrite.load(std::memory_order_acquire);
    for (int i = 0; i < count; ++i)
        dest[i] = scope[(size_t)((end - count + i) & (kScopeSize - 1))].load(std::memory_order_relaxed);
}

juce::AudioProcessorEditor* PathogenProcessor::createEditor() { return new PathogenEditor(*this); }

void PathogenProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    state.setProperty("program", currentProgram.load(), nullptr); // so the UI can name the sound
    {
        const juce::ScopedLock sl(lock);
        if (userName.isNotEmpty()) state.setProperty("userPreset", userName, nullptr);
        if (hasStrain) {
            juce::ValueTree strain{"STRAIN"};
            strain.setProperty("name", strainName, nullptr);
            for (int i = 0; i < kNumParams; ++i) strain.setProperty(kParamInfo[i].key, strainVals[(size_t)i], nullptr);
            state.appendChild(strain, nullptr);
        }
    }
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, destData);
}

void PathogenProcessor::setStateInformation(const void* data, int sizeInBytes) {
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
        if (xml->hasTagName(apvts.state.getType())) {
            auto state = juce::ValueTree::fromXml(*xml);
            currentProgram = juce::jlimit(0, kNumPresets - 1, (int)state.getProperty("program", 0));
            const auto user = state.getProperty("userPreset").toString();
            state.removeProperty("userPreset", nullptr);
            const auto strain = state.getChildWithName("STRAIN");
            if (strain.isValid()) {
                int values[kNumParams];
                for (int i = 0; i < kNumParams; ++i)
                    values[i] = (int)strain.getProperty(kParamInfo[i].key, kParamInfo[i].def);
                setStrain(values, strain.getProperty("name").toString());
                state.removeChild(strain, nullptr);
            } else {
                setStrain(nullptr, {});
            }
            apvts.replaceState(state);
            setUserPresetName(user);
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PathogenProcessor(); }
