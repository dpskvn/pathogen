include(FetchContent)
set(FETCHCONTENT_QUIET OFF)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 9.0.7
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(Pathogen
    COMPANY_NAME "Dino Paskvan"
    BUNDLE_ID eu.paskvan.Pathogen
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Dpsk
    PLUGIN_CODE Ptgn
    FORMATS AU VST3 Standalone
    NEEDS_WEBVIEW2 TRUE
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    VST3_CATEGORIES Instrument Synth
    ICON_BIG ${CMAKE_CURRENT_SOURCE_DIR}/icons/icon-1024.png
    PRODUCT_NAME "Pathogen")

# App icon. ICON_BIG makes JUCE add an icon to the bundles (Info.plist, the Windows resource
# file, the VST3 folder icon), but it would build that icon from one PNG and lose the
# hand-drawn small sizes. So the icon it generates at configure time is replaced here, in
# the same configure step, with the finished .icns / .ico from plugin/icons, unchanged.
get_target_property(_pathogen_generated Pathogen JUCE_GENERATED_SOURCES_DIRECTORY)
if(APPLE)
    configure_file(${CMAKE_CURRENT_SOURCE_DIR}/icons/Pathogen.icns ${_pathogen_generated}/AppIcon.icns COPYONLY)
elseif(WIN32)
    configure_file(${CMAKE_CURRENT_SOURCE_DIR}/icons/Pathogen.ico ${_pathogen_generated}/icon.ico COPYONLY)
endif()

# The UI (plugin/ui) plus JUCE's frontend helper, compiled in and served by
# PluginEditor::serve by file name, so every name must be unique.
file(GLOB PATHOGEN_UI_FILES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/ui/*.html ${CMAKE_CURRENT_SOURCE_DIR}/ui/*.css
    ${CMAKE_CURRENT_SOURCE_DIR}/ui/*.js ${CMAKE_CURRENT_SOURCE_DIR}/ui/fonts/*.woff)
list(APPEND PATHOGEN_UI_FILES ${juce_SOURCE_DIR}/modules/juce_gui_extra/native/typescript/webview-interop/dist/index.js)
set(_ui_names "")
foreach(f ${PATHOGEN_UI_FILES})
    get_filename_component(n ${f} NAME)
    if(n IN_LIST _ui_names)
        message(FATAL_ERROR "plugin UI file name used twice: ${n}")
    endif()
    list(APPEND _ui_names ${n})
endforeach()
juce_add_binary_data(PathogenUI SOURCES ${PATHOGEN_UI_FILES})

target_sources(Pathogen PRIVATE PluginProcessor.cpp PluginEditor.cpp UserPresets.cpp)
target_compile_definitions(Pathogen PUBLIC
    JUCE_WEB_BROWSER=1
    JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(Pathogen
    PRIVATE
        pathogen_core
        PathogenUI
        juce::juce_audio_utils
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
