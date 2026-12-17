cmake_minimum_required(VERSION 3.22)
# The one place the version lives (scripts/release.sh bumps it).
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" PATHOGEN_VERSION LIMIT_COUNT 1)
project(Pathogen VERSION ${PATHOGEN_VERSION} LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

option(PATHOGEN_BUILD_PLUGIN "Build the JUCE AU/VST3 plugin" ON)

# Windows: link the C runtime statically (no VC++ redistributable needed) and read sources as UTF-8.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
add_compile_options($<$<CXX_COMPILER_ID:MSVC>:/utf-8>)

# ---- Core (shared by the Move module, the plugin and the tools) ----
add_library(pathogen_core STATIC
    core/src/Params.cpp
    core/src/Voice.cpp
    core/src/Engine.cpp
    core/src/Patch.cpp
    core/src/Presets.cpp
    core/src/Effects.cpp
    core/src/Mutate.cpp
    core/src/Spectral.cpp)
target_include_directories(pathogen_core PUBLIC core/include)
set_target_properties(pathogen_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_compile_options(pathogen_core PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall -Wextra -fno-math-errno -ffp-contract=fast>)

# ---- Benchmark / demo renderer ----
add_executable(pathogen-bench tools/bench.cpp)
target_link_libraries(pathogen-bench PRIVATE pathogen_core)

# ---- AU / VST3 plugin ----
if(PATHOGEN_BUILD_PLUGIN)
    add_subdirectory(plugin)
endif()

# ---- Move module, built natively for testing with move-harness ----
# (The real aarch64 build is scripts/build-move.sh.) Needs dlopen, so not on Windows.
if(NOT WIN32)
    add_library(pathogen_move_native MODULE move/pathogen_move.cpp)
    target_link_libraries(pathogen_move_native PRIVATE pathogen_core)
    set_target_properties(pathogen_move_native PROPERTIES PREFIX "" OUTPUT_NAME "dsp" SUFFIX ".so"
        LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/move-native")
    add_executable(move-harness tools/move_harness.cpp)
    target_link_libraries(move-harness PRIVATE ${CMAKE_DL_LIBS})
    # Exported so the module's malloc/printf/... calls reach the realtime tripwire.
    set_target_properties(move-harness PROPERTIES ENABLE_EXPORTS ON)
endif()

# ---- Engine tests ----
add_executable(engine-tests tools/engine_tests.cpp)
target_link_libraries(engine-tests PRIVATE pathogen_core)

# Exports engine data (option names, Infect flags, strains) for the web UI.
add_executable(ui-data tools/ui_data.cpp)
target_link_libraries(ui-data PRIVATE pathogen_core)
