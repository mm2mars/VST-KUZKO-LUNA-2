cmake_minimum_required(VERSION 3.22)
project(KuzkoLuna VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(KUZKO_COPY_AFTER_BUILD "Copier le VST3 dans le dossier VST3 système après compilation (admin requis)" OFF)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.6
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(KuzkoLuna
    COMPANY_NAME "Kuzko"
    PLUGIN_MANUFACTURER_CODE Kzko
    PLUGIN_CODE Klna
    FORMATS VST3
    PRODUCT_NAME "Kuzko Luna"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    VST3_CATEGORIES Fx Reverb
    COPY_PLUGIN_AFTER_BUILD ${KUZKO_COPY_AFTER_BUILD})

target_sources(KuzkoLuna PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_include_directories(KuzkoLuna PRIVATE Source)

target_compile_definitions(KuzkoLuna PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(KuzkoLuna
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
