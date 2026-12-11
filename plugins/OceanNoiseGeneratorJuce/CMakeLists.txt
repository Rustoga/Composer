cmake_minimum_required(VERSION 3.16)

project(OceanNoiseGenerator
    VERSION 1.0.0
    LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(JUCE_ROOT "/Users/shind/JUCE" CACHE PATH "Path to JUCE framework")

# Disable VST3/VST2 parameter ID conflict check - we only build VST3
add_compile_definitions(
    JUCE_IGNORE_VST3_MISMATCHED_PARAMETER_ID_WARNING=1
    JUCE_VST3_CAN_REPLACE_VST2=0
    JucePlugin_Build_VST2=0
)

# Include JUCE as a subdirectory
add_subdirectory (${JUCE_ROOT} ${CMAKE_BINARY_DIR}/JUCE EXCLUDE_FROM_ALL)

juce_add_plugin(OceanNoiseGenerator
    PLUGIN_NAME "Ocean Noise Generator"
    PLUGIN_MANUFACTURER_CODE "SYNJ"
    PLUGIN_CODE "ONGN"
    DESCRIPTION "Ocean noise generator instrument - analog circuit emulation"
    COMPANY_NAME "SyntherJack"
    BUNDLE_ID "com.syntherjack.OceanNoiseGenerator"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    PLUGIN_BUILD_VST2 0
    FORMATS VST3 AU Standalone
)

juce_generate_juce_header(OceanNoiseGenerator)

get_target_property(juce_gen_dir OceanNoiseGenerator JUCE_GENERATED_SOURCES_DIRECTORY)

target_sources(OceanNoiseGenerator PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/Source/PluginProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/PluginEditor.cpp
)

target_include_directories(OceanNoiseGenerator PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/Source
    ${juce_gen_dir}
)

target_link_libraries(OceanNoiseGenerator PRIVATE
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

target_compile_definitions(OceanNoiseGenerator PRIVATE
    JUCE_DONT_AUTO_ADD_VST2_PARAM_IDS=1
)

# Apply VST2 disable to VST3 client target as well
if (TARGET OceanNoiseGenerator_VST3)
    target_compile_definitions(OceanNoiseGenerator_VST3 PRIVATE JucePlugin_Build_VST2=0)
endif()
if (TARGET OceanNoiseGenerator_Standalone)
    target_compile_definitions(OceanNoiseGenerator_Standalone PRIVATE JucePlugin_Build_VST2=0)
endif()
if (TARGET OceanNoiseGenerator_AU)
    target_compile_definitions(OceanNoiseGenerator_AU PRIVATE JucePlugin_Build_VST2=0)
endif()
if (TARGET OceanNoiseGenerator_Standalone)
    target_compile_definitions(OceanNoiseGenerator_Standalone PRIVATE JucePlugin_Build_VST2=0)
endif()
if (TARGET OceanNoiseGenerator_AU)
    target_compile_definitions(OceanNoiseGenerator_AU PRIVATE JucePlugin_Build_VST2=0)
endif()
