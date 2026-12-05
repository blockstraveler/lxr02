# Tincture - drum synthesizer plugin built on the open-source LXR-02 firmware sound engine.
# SPDX-License-Identifier: GPL-3.0-only
cmake_minimum_required(VERSION 3.22)

set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")
project(Tincture VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Identity. Override on the command line, e.g. -DPLUGIN_COMPANY="Your Name".
set(PLUGIN_COMPANY       "Tincture Audio"       CACHE STRING "Company / manufacturer name shown in hosts")
set(PLUGIN_BUNDLE_ID     "org.tincture.drumsynth" CACHE STRING "macOS bundle identifier")
set(PLUGIN_MANUFACTURER  "Tnct"                 CACHE STRING "4-char manufacturer code (one upper-case letter at least)")
set(PLUGIN_CODE          "Tnc1"                 CACHE STRING "4-char plugin code")
set(PLUGIN_FORMATS VST3 AU Standalone CACHE STRING "Plugin formats to build")

add_subdirectory(external/JUCE)

set(LXR_ENGINE_TESTS ON CACHE BOOL "")
add_subdirectory(engine)

juce_add_plugin(Tincture
    PRODUCT_NAME                "Tincture"
    COMPANY_NAME                "${PLUGIN_COMPANY}"
    BUNDLE_ID                   "${PLUGIN_BUNDLE_ID}"
    PLUGIN_MANUFACTURER_CODE    "${PLUGIN_MANUFACTURER}"
    PLUGIN_CODE                 "${PLUGIN_CODE}"
    FORMATS                     ${PLUGIN_FORMATS}
    IS_SYNTH                    TRUE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    HARDENED_RUNTIME_ENABLED    TRUE
    VST3_CATEGORIES             Instrument Drum
    AU_MAIN_TYPE                kAudioUnitType_MusicDevice
    DESCRIPTION                 "Six-voice drum synthesizer")

target_sources(Tincture PRIVATE
    plugin/Source/PluginProcessor.cpp
    plugin/Source/PluginEditor.cpp
    plugin/Source/EngineHost.cpp)

target_include_directories(Tincture PRIVATE plugin/Source)

target_compile_definitions(Tincture PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Tincture
    PRIVATE
        lxr_engine
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

# LTO only where the toolchain's linker handles LLVM bitcode in static
# archives out of the box (Apple ld64). GNU ld on Linux does not.
if(APPLE)
    target_link_libraries(Tincture PUBLIC juce::juce_recommended_lto_flags)
endif()

# ---- tests -------------------------------------------------------------------
option(TINCTURE_TESTS "Build the headless plugin tests" ON)
if(TINCTURE_TESTS)
    enable_testing()
    juce_add_console_app(TinctureTests PRODUCT_NAME "TinctureTests")
    target_sources(TinctureTests PRIVATE plugin/Tests/PluginTests.cpp)
    target_include_directories(TinctureTests PRIVATE plugin/Source)
    target_compile_definitions(TinctureTests PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(TinctureTests PRIVATE Tincture juce::juce_audio_utils
        juce::juce_recommended_config_flags)
    add_test(NAME plugin_tests COMMAND TinctureTests)
endif()
