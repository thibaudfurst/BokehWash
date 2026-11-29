cmake_minimum_required(VERSION 3.25)

project(BokehWash VERSION 0.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(BOKEHWASH_BUILD_TESTS "Build the BokehWash unit tests" ON)

add_subdirectory(external/JUCE EXCLUDE_FROM_ALL)

# ---------------------------------------------------------------------------
# DSP core: plain C++20, no JUCE dependency, shared by the plugin and the tests.
# ---------------------------------------------------------------------------
add_library(BokehWashDsp STATIC
    Source/dsp/BokehWashChain.cpp
    Source/dsp/Compressor.cpp
    Source/dsp/FdnReverb.cpp
    Source/dsp/StereoDelay.cpp
    Source/dsp/SvfEq.cpp
    Source/dsp/Symphonic.cpp)

target_include_directories(BokehWashDsp PUBLIC Source)
target_compile_features(BokehWashDsp PUBLIC cxx_std_20)
target_compile_options(BokehWashDsp PRIVATE
    $<$<CXX_COMPILER_ID:MSVC>:/W4 /permissive->
    $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -Wpedantic -Wshadow -Wconversion>)
set_target_properties(BokehWashDsp PROPERTIES POSITION_INDEPENDENT_CODE ON)

# UI logic with no JUCE (readout text, graph maths): plain C++20 as well, so the tests can link it.
add_library(BokehWashUiText STATIC Source/ui/ValueText.cpp Source/ui/GraphMath.cpp Source/ui/PanelController.cpp)
target_include_directories(BokehWashUiText PUBLIC Source)
target_link_libraries(BokehWashUiText PUBLIC BokehWashDsp)
target_compile_features(BokehWashUiText PUBLIC cxx_std_20)
target_compile_options(BokehWashUiText PRIVATE
    $<$<CXX_COMPILER_ID:MSVC>:/W4 /permissive->
    $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -Wpedantic -Wshadow -Wconversion>)
set_target_properties(BokehWashUiText PROPERTIES POSITION_INDEPENDENT_CODE ON)

# ---------------------------------------------------------------------------
# Plugin
# ---------------------------------------------------------------------------
# VST3 + Standalone everywhere, plus the native format of each platform: AU on macOS, LV2 on Linux.
set(BOKEHWASH_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND BOKEHWASH_FORMATS AU)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    list(APPEND BOKEHWASH_FORMATS LV2)
endif()

juce_add_plugin(BokehWash
    PRODUCT_NAME "BokehWash"
    COMPANY_NAME "Thibaud Furst"
    BUNDLE_ID "me.thibaudfurst.bokehwash"
    PLUGIN_MANUFACTURER_CODE Tfur
    PLUGIN_CODE Bkwh
    FORMATS ${BOKEHWASH_FORMATS}
    AU_MAIN_TYPE kAudioUnitType_Effect
    LV2URI "https://github.com/thibaudfurst/BokehWash"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Reverb Modulation)

target_sources(BokehWash PRIVATE
    Source/Parameters.cpp
    Source/PluginEditor.cpp
    Source/PluginProcessor.cpp
    Source/ProgramStore.cpp
    Source/ui/AboutPanel.cpp
    Source/ui/BlockDiagram.cpp
    Source/ui/BlockSwitch.cpp
    Source/ui/BokehWashLookAndFeel.cpp
    Source/ui/Drawer.cpp
    Source/ui/DrawerHandle.cpp
    Source/ui/EffectGraphs.cpp
    Source/ui/EffectSection.cpp
    Source/ui/Fonts.cpp
    Source/ui/FrontPanel.cpp
    Source/ui/KnobCell.cpp
    Source/ui/LedBar.cpp
    Source/ui/PanelWidgets.cpp
    Source/ui/ParameterInfo.cpp
    Source/ui/RackComponent.cpp
    Source/ui/RackKnob.cpp
    Source/ui/Surfaces.cpp
    Source/ui/UiState.cpp
    Source/ui/ValueReadout.cpp
    Source/ui/Wordmark.cpp)

target_include_directories(BokehWash PRIVATE Source)

# Fonts (SIL OFL 1.1, licences next to them in Resources/Fonts) embedded as binary data.
juce_add_binary_data(BokehWashFonts
    HEADER_NAME BokehWashFonts.h
    NAMESPACE fonts
    SOURCES
        Resources/Fonts/BarlowCondensed-Medium.ttf
        Resources/Fonts/BarlowCondensed-SemiBold.ttf
        Resources/Fonts/BarlowCondensed-Bold.ttf
        Resources/Fonts/BarlowCondensed-ExtraBold.ttf
        Resources/Fonts/Orbitron-Black.ttf)
set_target_properties(BokehWashFonts PROPERTIES POSITION_INDEPENDENT_CODE ON)

# The AGPL v3 text, shown in full on the About screen so it works offline.
juce_add_binary_data(BokehWashDocs
    HEADER_NAME BokehWashDocs.h
    NAMESPACE docs
    SOURCES LICENSE)
set_target_properties(BokehWashDocs PROPERTIES POSITION_INDEPENDENT_CODE ON)

# JUCE_ASIO uses the ASIO SDK headers bundled with JUCE (GPLv3 option, AGPL-compatible).
# It only takes effect on Windows (JUCE compiles it inside its JUCE_WINDOWS block).
target_compile_definitions(BokehWash PUBLIC
    JUCE_ASIO=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(BokehWash
    PRIVATE
        BokehWashDsp
        BokehWashUiText
        BokehWashFonts
        BokehWashDocs
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------------------
# Tests
# ---------------------------------------------------------------------------
if(BOKEHWASH_BUILD_TESTS)
    enable_testing()
    add_subdirectory(external/Catch2 EXCLUDE_FROM_ALL)
    list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/external/Catch2/extras")
    add_subdirectory(Tests)
endif()
