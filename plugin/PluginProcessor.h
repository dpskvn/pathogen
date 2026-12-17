// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <array>
#include <atomic>

#include <juce_audio_processors/juce_audio_processors.h>

#include "pathogen/Engine.h"

class PathogenProcessor final : public juce::AudioProcessor, private juce::Timer {
public:
    PathogenProcessor();

    void prepareToPlay(double sampleRate, int maxBlockSize) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Pathogen"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram.load(); }
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& parameters() { return apvts; }
    // Randomizes the patch by Mutation Depth, through the parameters so the host
    // records it. Returns the keys of the parameters it changed. Message thread only.
    juce::StringArray mutate();

    // Live scope: copies the most recent `count` output samples (mono, oldest
    // first) into dest. Any thread; the audio thread only ever writes.
    static constexpr int kScopeSize = 4096;
    static_assert((kScopeSize & (kScopeSize - 1)) == 0, "scope size must be a power of two");
    void readScope(float* dest, int count) const;
    int activeVoices() const { return voicesSounding.load(std::memory_order_relaxed); }
    int maxVoices() const { return engine.polyphony(); }

    // ---- User presets and the captured strain (message thread) ----
    // The current sound as a patch: the Move module's state format, so preset
    // files are interchangeable with Schwung's My Presets.
    juce::var patchState() const;
    // Loads a patch through the parameters (so the host records it). A patch
    // without a captured strain leaves the current strain and Strain Source alone.
    void applyPatchState(const juce::var& state);
    juce::String userPresetName() const;
    void setUserPresetName(const juce::String& name);
    // Makes the current sound (or a patch) the captured strain and selects it.
    void captureStrain();
    bool setStrainFromPatch(const juce::var& state, const juce::String& name);
    // null, or {name, values: {key: value}} with enums as option indices.
    juce::var strainInfo() const;
    // Changes whenever the user preset name or the strain changes (for the editor).
    int presetSerial() const { return serial.load(); }

    // UI self-test only: holds or releases middle C from any thread.
    void testNote(bool on) { pendingTestNote.store(on ? 1 : 0); }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void syncParams();
    void handleMidi(const juce::MidiMessage& m);
    void timerCallback() override; // polls the Mutate button on the message thread
    void setParamValue(int id, int value);
    int paramValue(int id) const; // the saved value (Choice: table value, not index)
    void setStrain(const int* values, const juce::String& name); // nullptr clears
    void pullStrain(); // audio thread: hands a changed strain to the engine

    juce::AudioProcessorValueTreeState apvts;
    std::array<std::atomic<float>*, pathogen::kNumParams> raw{};
    pathogen::Engine engine;
    std::atomic<int> currentProgram{0};
    std::atomic<float>* mutateButton = nullptr;
    // Scope ring buffer. Relaxed atomics: a frame can mix two blocks, which a
    // scope can live with, and the audio thread never waits.
    std::array<std::atomic<float>, kScopeSize> scope{};
    std::atomic<int> scopeWrite{0};
    std::atomic<int> voicesSounding{0};
    std::atomic<int> pendingTestNote{-1};
    uint32_t mutateSeed = 0x51ED270Bu;

    // Captured strain. The message thread owns strainVals/strainName/userName
    // (under `lock`, as hosts may save state from another thread); the audio
    // thread reads `shared` through a sequence lock and never waits.
    juce::CriticalSection lock;
    std::array<int, pathogen::kNumParams> strainVals{};
    bool hasStrain = false;
    juce::String strainName, userName;
    std::array<std::atomic<int>, pathogen::kNumParams> shared{};
    std::atomic<bool> sharedHas{false};
    std::atomic<uint32_t> sharedSeq{0}; // odd while being written
    uint32_t strainSeen = 0;            // audio thread
    std::atomic<int> serial{0};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PathogenProcessor)
};
