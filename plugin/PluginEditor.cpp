// SPDX-License-Identifier: AGPL-3.0-only
#include "PluginEditor.h"

#include <cmath>

#include "BinaryData.h"
#include "PluginProcessor.h"
#include "UserPresets.h"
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

static bool selfTestRequested() {
    return juce::SystemStats::getEnvironmentVariable("PATHOGEN_UI_SELFTEST", {}).isNotEmpty();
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
                                               juce::Array<juce::var> keys; // what changed, for the page to flash
                                               for (const auto& k : owner.mutate()) keys.add(k);
                                               complete(keys);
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
                       // User presets (files in Schwung's My Presets format) and the captured strain.
                       .withNativeFunction("userPresets",
                                           [this](const juce::Array<juce::var>&, auto complete) {
                                               juce::Array<juce::var> names;
                                               for (const auto& n : userpresets::list()) names.add(n);
                                               auto* o = new juce::DynamicObject();
                                               o->setProperty("names", names);
                                               o->setProperty("current", owner.userPresetName());
                                               complete(juce::var(o));
                                           })
                       .withNativeFunction("loadUserPreset",
                                           [this](const juce::Array<juce::var>& args, auto complete) {
                                               const auto name = args.isEmpty() ? juce::String() : args[0].toString();
                                               const auto state = userpresets::load(name);
                                               if (state.isObject()) {
                                                   owner.applyPatchState(state);
                                                   owner.setUserPresetName(name);
                                               }
                                               complete(state.isObject());
                                           })
                       .withNativeFunction("saveUserPreset",
                                           [this](const juce::Array<juce::var>& args, auto complete) {
                                               // args: name, replace. Answers {ok, name} or {exists} or {error}.
                                               const auto name = userpresets::cleanName(args.isEmpty() ? juce::String() : args[0].toString());
                                               const bool replace = args.size() > 1 && (bool)args[1];
                                               auto* o = new juce::DynamicObject();
                                               if (!replace && userpresets::exists(name)) {
                                                   o->setProperty("exists", true);
                                               } else if (const auto r = userpresets::save(name, owner.patchState()); r.failed()) {
                                                   o->setProperty("error", r.getErrorMessage());
                                               } else {
                                                   owner.setUserPresetName(name);
                                                   o->setProperty("ok", true);
                                               }
                                               o->setProperty("name", name);
                                               complete(juce::var(o));
                                           })
                       .withNativeFunction("deleteUserPreset",
                                           [this](const juce::Array<juce::var>& args, auto complete) {
                                               const auto name = args.isEmpty() ? juce::String() : args[0].toString();
                                               const bool ok = userpresets::remove(name);
                                               if (ok && owner.userPresetName().equalsIgnoreCase(name)) owner.setUserPresetName({});
                                               complete(ok);
                                           })
                       .withNativeFunction("showPresetFolder",
                                           [](const juce::Array<juce::var>&, auto complete) {
                                               userpresets::folder().startAsProcess();
                                               complete({});
                                           })
                       .withNativeFunction("captureStrain",
                                           [this](const juce::Array<juce::var>&, auto complete) {
                                               owner.captureStrain();
                                               complete(owner.strainInfo());
                                           })
                       .withNativeFunction("strainFromPreset",
                                           [this](const juce::Array<juce::var>& args, auto complete) {
                                               const auto name = args.isEmpty() ? juce::String() : args[0].toString();
                                               owner.setStrainFromPatch(userpresets::load(name), name);
                                               complete(owner.strainInfo());
                                           })
                       .withNativeFunction("getStrain",
                                           [this](const juce::Array<juce::var>&, auto complete) {
                                               complete(owner.strainInfo());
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
    if (selfTestRequested())
        options = options.withNativeFunction("testNote", [this](const juce::Array<juce::var>& args, auto complete) {
            owner.testNote(!args.isEmpty() && (bool)args[0]);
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
    const bool selfTest = selfTestRequested();
    browser.goToURL(juce::WebBrowserComponent::getResourceProviderRoot() + (selfTest ? "index.html?selftest=1" : ""));

    setResizable(true, true);
    // At least 1000 px wide keeps the smallest labels (11.5 px at full size) above 9.5 px.
    setResizeLimits(1000, 600, kWidth * 2, kHeight * 2);
    if (auto* constrainer = getConstrainer()) constrainer->setFixedAspectRatio((double)kWidth / kHeight);
    setSize(kWidth, kHeight);
    startTimerHz(30); // scope frames, program, user preset and strain changes
}

PathogenEditor::~PathogenEditor() { stopTimer(); }

void PathogenEditor::resized() { browser.setBounds(getLocalBounds()); }

void PathogenEditor::timerCallback() {
    const int program = owner.getCurrentProgram();
    if (program != shownProgram) {
        shownProgram = program;
        browser.emitEventIfBrowserIsVisible("preset", program);
    }
    if (const int serial = owner.presetSerial(); serial != shownSerial) {
        shownSerial = serial;
        browser.emitEventIfBrowserIsVisible("userPreset", owner.userPresetName());
        browser.emitEventIfBrowserIsVisible("strain", owner.strainInfo());
    }
    sendScope();
}

// Sends {w: [256 samples], v: voices sounding, max: polyphony}. The
// window starts at a rising zero crossing so a steady note stands still.
void PathogenEditor::sendScope() {
    constexpr int kWindow = 1024, kPoints = 256, kSearch = 1024;
    float buf[kWindow + kSearch];
    owner.readScope(buf, kWindow + kSearch);

    int start = 0;
    for (int i = 1; i < kSearch; ++i)
        if (buf[i - 1] <= 0.f && buf[i] > 0.f) start = i; // the latest crossing that leaves a full window
    float peak = 0.f;
    for (int i = 0; i < kWindow; ++i) peak = juce::jmax(peak, std::abs(buf[start + i]));

    const int voices = owner.activeVoices();
    const bool silent = peak < 1.0e-4f;
    if (silent && scopeWasSilent && voices == shownVoices) return; // nothing new to draw
    scopeWasSilent = silent;
    shownVoices = voices;

    juce::Array<juce::var> points;
    points.ensureStorageAllocated(kPoints);
    for (int i = 0; i < kPoints; ++i) {
        const float v = buf[start + i * (kWindow / kPoints)];
        points.add(std::round(v * 1000.f) / 1000.f); // 3 decimals keeps the message small
    }
    auto* frame = new juce::DynamicObject();
    frame->setProperty("w", points);
    frame->setProperty("v", voices);
    frame->setProperty("max", owner.maxVoices());
    browser.emitEventIfBrowserIsVisible("scope", juce::var(frame));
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
