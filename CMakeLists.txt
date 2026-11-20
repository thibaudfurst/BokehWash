cmake_minimum_required(VERSION 3.25)

project(BokehWash VERSION 0.1.0 LANGUAGES C CXX)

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

# ---------------------------------------------------------------------------
# Plugin
# ---------------------------------------------------------------------------
juce_add_plugin(BokehWash
    PRODUCT_NAME "BokehWash"
    COMPANY_NAME "Thibaud Furst"
    BUNDLE_ID "me.thibaudfurst.bokehwash"
    PLUGIN_MANUFACTURER_CODE Tfur
    PLUGIN_CODE Bkwh
    FORMATS VST3 Standalone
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
    Source/PluginProcessor.cpp)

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
