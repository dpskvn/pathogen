#include "PluginEditor.h"

#include "BinaryData.h"
#include "PluginProcessor.h"
#include "pathogen/Params.h"

using namespace pathogen;

namespace {

constexpr int kWidth = 1200, kHeight = 720; // the page's design size; it scales to fit

const char* mimeFor(const juce::String& file) {
    if (file.endsWith(".html")) return "text/html";
    if (file.endsWith(".css")) return "text/css";
    if (file.endsWith(".js")) return "text/javascript";
    if (file.endsWith(".json")) return "application/json";
    if (file.endsWith(".woff")) return "font/woff";
    if (file.endsWith(".woff2")) return "font/woff2";
    return "application/octet-stream";
}

} // namespace

PathogenEditor::Relays PathogenEditor::makeRelays() {
    Relays r;
    for (int i = 0; i < kNumParams; ++i) {
        if (kParamInfo[i].kind == ParamKind::Choice) r.combos.push_back(std::make_unique<juce::WebComboBoxRelay>(kParamInfo[i].key));
        else r.sliders.push_back(std::make_unique<juce::WebSliderRelay>(kParamInfo[i].key));
    }
    return r;
}

juce::WebBrowserComponent::Options PathogenEditor::makeOptions() {
    auto options = juce::WebBrowserComponent::Options{}
                       .withBackend(juce::WebBrowserComponent::Options::Backend::webview2)
                       .withWinWebView2Options(juce::WebBrowserComponent::Options::WinWebView2{}.withUserDataFolder(
                           juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("Pathogen")))
                       .withNativeIntegrationEnabled()
                       .withKeepPageLoadedWhenBrowserIsHidden()
                       .withResourceProvider([](const juce::String& path) { return serve(path); })
                       .withNativeFunction("mutate",
                                           [this](const juce::Array<juce::var>&, auto complete) {
                                               owner.mutate();
                                               complete({});
                                           })
                       .withNativeFunction("setPreset",
                                           [this](const juce::Array<juce::var>& args, auto complete) {
                                               if (!args.isEmpty()) owner.setCurrentProgram((int)args[0]);
                                               complete({});
                                           })
                       .withNativeFunction("getPreset",
                                           [this](const juce::Array<juce::var>&, auto complete) {
                                               complete(owner.getCurrentProgram());
                                           })
                       // The page reports script errors (and self-test results) here.
                       .withNativeFunction("log", [this](const juce::Array<juce::var>& args, auto complete) {
                           auto& apvts = owner.parameters();
                           const auto value = [&](const char* key) {
                               auto* p = apvts.getParameter(key);
                               return p ? juce::String(p->getCurrentValueAsText()) : juce::String("?");
                           };
                           juce::Logger::writeToLog("[Pathogen UI] " + args[0].toString() + "  | plugin: cutoff=" +
                                                    value("cutoff") + " route=" + value("filter_route") +
                                                    " program=" + juce::String(owner.getCurrentProgram()));
                           complete({});
                       });
    for (auto& s : relays.sliders) options = options.withOptionsFrom(*s);
    for (auto& c : relays.combos) options = options.withOptionsFrom(*c);
    return options;
}

PathogenEditor::PathogenEditor(PathogenProcessor& p)
    : AudioProcessorEditor(p), owner(p), relays(makeRelays()), browser(makeOptions()) {
    auto& apvts = owner.parameters();
    size_t s = 0, c = 0;
    for (int i = 0; i < kNumParams; ++i) {
        auto* param = apvts.getParameter(kParamInfo[i].key);
        jassert(param != nullptr);
        if (kParamInfo[i].kind == ParamKind::Choice)
            comboAttachments.push_back(std::make_unique<juce::WebComboBoxParameterAttachment>(*param, *relays.combos[c++]));
        else
            sliderAttachments.push_back(std::make_unique<juce::WebSliderParameterAttachment>(*param, *relays.sliders[s++]));
    }

    addAndMakeVisible(browser);
    // PATHOGEN_UI_SELFTEST=1 makes the page exercise the bridge and log what happened.
    const bool selfTest = juce::SystemStats::getEnvironmentVariable("PATHOGEN_UI_SELFTEST", {}).isNotEmpty();
    browser.goToURL(juce::WebBrowserComponent::getResourceProviderRoot() + (selfTest ? "index.html?selftest=1" : ""));

    setResizable(true, true);
    setResizeLimits(kWidth * 3 / 4, kHeight * 3 / 4, kWidth * 2, kHeight * 2);
    if (auto* constrainer = getConstrainer()) constrainer->setFixedAspectRatio((double)kWidth / kHeight);
    setSize(kWidth, kHeight);
    startTimerHz(15);
}

PathogenEditor::~PathogenEditor() { stopTimer(); }

void PathogenEditor::resized() { browser.setBounds(getLocalBounds()); }

void PathogenEditor::timerCallback() {
    const int program = owner.getCurrentProgram();
    if (program == shownProgram) return;
    shownProgram = program;
    browser.emitEventIfBrowserIsVisible("preset", program);
}

// Serves plugin/ui from binary data. Files are looked up by name: "/" is
// index.html and "/juce/index.js" is JUCE's frontend helper. Names are unique
// (checked by CMake), so the folder part of the path is not needed.
std::optional<juce::WebBrowserComponent::Resource> PathogenEditor::serve(const juce::String& path) {
    const auto clean = path.upToFirstOccurrenceOf("?", false, false);
    const auto file = clean == "/" ? juce::String("index.html") : clean.fromLastOccurrenceOf("/", false, false);
    for (int i = 0; i < BinaryData::namedResourceListSize; ++i) {
        if (file != BinaryData::originalFilenames[i]) continue;
        int size = 0;
        const char* data = BinaryData::getNamedResource(BinaryData::namedResourceList[i], size);
        if (data == nullptr) return std::nullopt;
        const auto* bytes = reinterpret_cast<const std::byte*>(data);
        return juce::WebBrowserComponent::Resource{std::vector<std::byte>(bytes, bytes + size), mimeFor(file)};
    }
    return std::nullopt;
}
