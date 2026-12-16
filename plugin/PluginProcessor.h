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

    // UI self-test only: holds or releases middle C from any thread.
    void testNote(bool on) { pendingTestNote.store(on ? 1 : 0); }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void syncParams();
    void handleMidi(const juce::MidiMessage& m);
    void timerCallback() override; // polls the Mutate button on the message thread
    void setParamValue(int id, int value);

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

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PathogenProcessor)
};
