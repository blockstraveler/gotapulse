cmake_minimum_required(VERSION 3.22)

project(GotaPulse VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")
endif()

# ---------------------------------------------------------------------------
# JUCE: use -DJUCE_DIR=/path/to/JUCE for a local checkout, otherwise fetch it.
# ---------------------------------------------------------------------------
set(JUCE_DIR "" CACHE PATH "Path to a local JUCE checkout (optional)")
if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} ${CMAKE_BINARY_DIR}/JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

if(APPLE)
    set(GP_FORMATS AU VST3 Standalone)
else()
    set(GP_FORMATS VST3 Standalone)
endif()

juce_add_plugin(GotaPulse
    COMPANY_NAME "GotaPulse"
    BUNDLE_ID "studio.gotapulse.p23"
    PLUGIN_MANUFACTURER_CODE Gtap
    PLUGIN_CODE Gp23
    FORMATS ${GP_FORMATS}
    PRODUCT_NAME "GotaPulse"
    DESCRIPTION "Organismic semi-modular drum machine (Pulsar-23 model)"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Drum Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    AU_SANDBOX_SAFE TRUE
    HARDENED_RUNTIME_ENABLED TRUE)

set(GP_ENGINE_SOURCES
    Source/engine/Engine.cpp
    Source/engine/Fx.cpp
    Source/engine/Looper.cpp
    Source/engine/PinTable.cpp
    Source/engine/Params.cpp)

target_sources(GotaPulse PRIVATE
    ${GP_ENGINE_SOURCES}
    Source/PatchFormat.cpp
    Source/PanelLayout.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/gui/PanelComponent.cpp
    Source/gui/Controls.cpp)

target_include_directories(GotaPulse PRIVATE Source)

target_compile_definitions(GotaPulse PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(GotaPulse
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------------------
# Headless tests: engine render + editor-JSON round trip.
# ---------------------------------------------------------------------------
option(GP_BUILD_TESTS "Build the headless test runner" ON)
if(GP_BUILD_TESTS)
    juce_add_console_app(GotaPulseTests PRODUCT_NAME "GotaPulseTests")
    target_sources(GotaPulseTests PRIVATE
        tests/TestMain.cpp
        ${GP_ENGINE_SOURCES}
        Source/PatchFormat.cpp
        Source/PanelLayout.cpp)
    target_include_directories(GotaPulseTests PRIVATE Source)
    target_compile_definitions(GotaPulseTests PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        GP_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(GotaPulseTests PRIVATE juce::juce_core juce::juce_data_structures
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()
