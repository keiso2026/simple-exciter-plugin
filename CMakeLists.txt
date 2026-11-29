cmake_minimum_required(VERSION 3.22)

# Minimum macOS version: 10.13 (High Sierra) on Intel.
# The arm64 (Apple Silicon) slice automatically gets 11.0 as its minimum,
# because no Apple Silicon Mac runs an older macOS.
# This must be set before project().
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")

project(SimpleExciter VERSION 1.0.1)

# ---------------------------------------------------------------------------
# JUCE (fetched automatically by CMake; no need to install it manually)
# ---------------------------------------------------------------------------
include(FetchContent)

FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.10
    GIT_SHALLOW    TRUE
)

FetchContent_MakeAvailable(JUCE)

# ---------------------------------------------------------------------------
# Plugin target
#   Formats: VST3 + AU (macOS) + Standalone
#   Effect (not a synth): IS_SYNTH FALSE, no MIDI input needed.
#   On Linux the AU format is automatically skipped by JUCE.
# ---------------------------------------------------------------------------
juce_add_plugin(SimpleExciter
    COMPANY_NAME            "keiso"
    COMPANY_COPYRIGHT       "Copyright (c) 2026 keiso"
    BUNDLE_ID               "com.keiso.simpleexciter"
    PLUGIN_MANUFACTURER_CODE Keis
    PLUGIN_CODE             Smex
    FORMATS                 VST3 AU Standalone
    PRODUCT_NAME            "Simple Exciter"
    DESCRIPTION             "Primitive half-clip (half-wave rectification) exciter"
    IS_SYNTH                FALSE
    NEEDS_MIDI_INPUT        FALSE
    NEEDS_MIDI_OUTPUT       FALSE
    IS_MIDI_EFFECT          FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES         Fx Distortion
    AU_MAIN_TYPE            kAudioUnitType_Effect
)

juce_generate_juce_header(SimpleExciter)

target_sources(SimpleExciter
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
)

target_compile_definitions(SimpleExciter
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(SimpleExciter
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_dsp
        juce::juce_gui_basics
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
