// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <memory>
#include <optional>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>

class PathogenProcessor;

// The plugin UI: the web page in plugin/ui (compiled in as binary data) in a
// WebBrowserComponent, with one relay per parameter.
class PathogenEditor final : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit PathogenEditor(PathogenProcessor&);
    ~PathogenEditor() override;

    void resized() override;

private:
    struct Relays {
        std::vector<std::unique_ptr<juce::WebSliderRelay>> sliders;
        std::vector<std::unique_ptr<juce::WebComboBoxRelay>> combos;
    };
    static Relays makeRelays();
    juce::WebBrowserComponent::Options makeOptions();
    static std::optional<juce::WebBrowserComponent::Resource> serve(const juce::String& path);
    void timerCallback() override; // program changes and scope frames
    void sendScope();

    PathogenProcessor& owner;
    Relays relays; // must exist before the browser, which registers them
    juce::WebBrowserComponent browser;
    std::vector<std::unique_ptr<juce::WebSliderParameterAttachment>> sliderAttachments;
    std::vector<std::unique_ptr<juce::WebComboBoxParameterAttachment>> comboAttachments;
    int shownProgram = -1;
    int shownSerial = -1;
    int shownVoices = -1;
    bool scopeWasSilent = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PathogenEditor)
};
