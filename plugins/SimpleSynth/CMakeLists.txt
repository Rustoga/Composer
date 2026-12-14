cmake_minimum_required(VERSION 3.16)

project(SimpleSynth
    VERSION 1.0.0
    LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(JUCE_ROOT "/Users/shind/JUCE" CACHE PATH "Path to JUCE framework")

add_compile_definitions(
    JUCE_IGNORE_VST3_MISMATCHED_PARAMETER_ID_WARNING=1
    JUCE_VST3_CAN_REPLACE_VST2=0
    JucePlugin_Build_VST2=0
)

add_subdirectory (${JUCE_ROOT} ${CMAKE_BINARY_DIR}/JUCE EXCLUDE_FROM_ALL)

juce_add_plugin(SimpleSynth
    PLUGIN_NAME "SimpleSynth"
    PLUGIN_MANUFACTURER_CODE "SSYN"
    PLUGIN_CODE "SS10"
    DESCRIPTION "A small, clean two-oscillator subtractive synthesizer"
    COMPANY_NAME "Composer"
    BUNDLE_ID "com.composer.SimpleSynth"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    PLUGIN_BUILD_VST2 0
    FORMATS VST3 AU Standalone
)

juce_generate_juce_header(SimpleSynth)

get_target_property(juce_gen_dir SimpleSynth JUCE_GENERATED_SOURCES_DIRECTORY)

target_sources(SimpleSynth PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/Source/SimpleSynthPluginProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/SimpleSynthPluginEditor.cpp
)

target_include_directories(SimpleSynth PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/Source
    ${juce_gen_dir}
)

target_link_libraries(SimpleSynth PRIVATE
    juce::juce_core
    juce::juce_audio_basics
    juce::juce_audio_processors
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_events
    juce::juce_graphics
    juce::juce_gui_basics
    juce::juce_gui_extra
)

target_compile_definitions(SimpleSynth PRIVATE
    JUCE_DONT_AUTO_ADD_VST2_PARAM_IDS=1
)
