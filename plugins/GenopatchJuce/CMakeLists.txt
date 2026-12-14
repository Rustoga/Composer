cmake_minimum_required(VERSION 3.16)

project(Genopatch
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

juce_add_plugin(Genopatch
    PLUGIN_NAME "Genopatch"
    PLUGIN_MANUFACTURER_CODE "GNP "
    PLUGIN_CODE "GNPT"
    DESCRIPTION "Genetic synth patch matcher - analyzes a reference sample and evolves synth parameters to recreate it"
    COMPANY_NAME "Composer"
    BUNDLE_ID "com.composer.Genopatch"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    PLUGIN_BUILD_VST2 0
    FORMATS VST3 AU Standalone
)

juce_generate_juce_header(Genopatch)

get_target_property(juce_gen_dir Genopatch JUCE_GENERATED_SOURCES_DIRECTORY)

target_sources(Genopatch PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/Source/GenopatchPluginProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/GenopatchPluginEditor.cpp
)

target_include_directories(Genopatch PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/Source
    ${juce_gen_dir}
)

target_link_libraries(Genopatch PRIVATE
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

target_compile_definitions(Genopatch PRIVATE
    JUCE_DONT_AUTO_ADD_VST2_PARAM_IDS=1
)

if (APPLE)
    target_compile_options (Genopatch PRIVATE -Wall -Wextra)
endif ()
