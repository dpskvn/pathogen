// SPDX-License-Identifier: AGPL-3.0-only
#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <algorithm>
#include <cmath>

#include "pathogen/Mutate.h"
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

void PathogenProcessor::timerCallback() {
    // "Mutate" is a momentary button: mutate the patch, then pop it back up.
    if (mutateButton->load() < 0.5f) return;
    mutate();
    if (auto* b = apvts.getParameter("mutate")) b->setValueNotifyingHost(0.f);
}

juce::StringArray PathogenProcessor::mutate() {
    int values[kNumParams];
    for (int i = 0; i < kNumParams; ++i) {
        const int v = (int)std::lround(raw[(size_t)i]->load());
        values[i] = kParamInfo[i].kind == ParamKind::Choice ? v + kParamInfo[i].min : v;
    }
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
    int values[kNumParams];
    presetValues(index, values);
    // Go through the parameters (not the engine) so the host and UI see the change.
    for (int i = 0; i < kNumParams; ++i) setParamValue(i, values[i]);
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
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, destData);
}

void PathogenProcessor::setStateInformation(const void* data, int sizeInBytes) {
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
        if (xml->hasTagName(apvts.state.getType())) {
            auto state = juce::ValueTree::fromXml(*xml);
            currentProgram = juce::jlimit(0, kNumPresets - 1, (int)state.getProperty("program", 0));
            apvts.replaceState(state);
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PathogenProcessor(); }
