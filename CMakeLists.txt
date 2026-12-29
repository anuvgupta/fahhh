cmake_minimum_required(VERSION 3.22)

set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS architectures")
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")

project(Fahhh VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Pass -DFETCHCONTENT_SOURCE_DIR_JUCE=<path> to build against a local JUCE checkout.
include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 9.0.7
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

option(FAHHH_INSTALL_PLUGINS "Copy built plugins into the user plugin folders" ON)
set(FAHHH_DEFAULT_SAMPLE "${CMAKE_CURRENT_SOURCE_DIR}/Resources/fahhh.wav" CACHE FILEPATH
    "Audio file embedded as the sample the plugin opens with; empty to embed none")

juce_add_plugin(Fahhh
    PRODUCT_NAME "Fahhh"
    COMPANY_NAME "anuvgupta"
    BUNDLE_ID com.anuvgupta.fahhh
    PLUGIN_MANUFACTURER_CODE Anuv
    PLUGIN_CODE Fahh
    FORMATS AU VST3 Standalone
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    VST3_CATEGORIES Instrument Sampler
    HARDENED_RUNTIME_ENABLED TRUE
    COPY_PLUGIN_AFTER_BUILD ${FAHHH_INSTALL_PLUGINS}
    NEEDS_WEB_BROWSER FALSE
    NEEDS_CURL FALSE)

target_sources(Fahhh
    PRIVATE
        Source/DemoPiano.cpp
        Source/DemoPlayer.cpp
        Source/DemoRoll.cpp
        Source/PeakLimiter.cpp
        Source/PluginEditor.cpp
        Source/PluginProcessor.cpp
        Source/SampleVoice.cpp)

target_compile_definitions(Fahhh
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(Fahhh
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(FAHHH_DEFAULT_SAMPLE)
    juce_add_binary_data(FahhhData
        HEADER_NAME FahhhData.h
        NAMESPACE FahhhData
        SOURCES "${FAHHH_DEFAULT_SAMPLE}")
    target_link_libraries(Fahhh PRIVATE FahhhData)
    target_compile_definitions(Fahhh PRIVATE FAHHH_HAS_DEFAULT_SAMPLE=1)
endif()
