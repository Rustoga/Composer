cmake_minimum_required(VERSION 3.16)

project(VocAbys
    VERSION 1.0.0
    LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Disable VST3/VST2 parameter ID conflict check - we only build VST3
add_compile_definitions(
    JUCE_IGNORE_VST3_MISMATCHED_PARAMETER_ID_WARNING=1
    JUCE_VST3_CAN_REPLACE_VST2=0
    JucePlugin_Build_VST2=0
)

add_subdirectory(/Users/shind/JUCE extras)

juce_add_plugin(VocAbys
    PLUGIN_NAME "VocAbys"
    PLUGIN_MANUFACTURER_CODE "RSTG"
    PLUGIN_CODE "VCAB"
    DESCRIPTION "VocAbys - Deep oceanic textures & ambient spaces"
    COMPANY_NAME "RustogAudio"
    BUNDLE_ID "com.rustogaudio.VocAbys"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    PLUGIN_BUILD_VST2 0
    FORMATS VST3 AU Standalone
)

juce_generate_juce_header(VocAbys)

get_target_property(juce_gen_dir VocAbys JUCE_GENERATED_SOURCES_DIRECTORY)

target_sources(VocAbys PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/Source/PluginProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/PluginEditor.cpp
)

target_include_directories(VocAbys PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/Source
    ${juce_gen_dir}
)

target_link_libraries(VocAbys PRIVATE
    juce::juce_core
    juce::juce_audio_basics
    juce::juce_audio_devices
    juce::juce_audio_formats
    juce::juce_audio_processors
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_events
    juce::juce_graphics
    juce::juce_gui_basics
    juce::juce_gui_extra
)

target_compile_definitions(VocAbys PRIVATE
    JUCE_DONT_AUTO_ADD_VST2_PARAM_IDS=1
)

# Apply VST2 disable to VST3 client target as well
if (TARGET VocAbys_VST3)
    target_compile_definitions(VocAbys_VST3 PRIVATE JucePlugin_Build_VST2=0)
endif()
if (TARGET VocAbys_Standalone)
    target_compile_definitions(VocAbys_Standalone PRIVATE JucePlugin_Build_VST2=0)
endif()
if (TARGET VocAbys_AU)
    target_compile_definitions(VocAbys_AU PRIVATE JucePlugin_Build_VST2=0)
endif()
if (TARGET VocAbys_Standalone)
    target_compile_definitions(VocAbys_Standalone PRIVATE JucePlugin_Build_VST2=0)
endif()
if (TARGET VocAbys_AU)
    target_compile_definitions(VocAbys_AU PRIVATE JucePlugin_Build_VST2=0)
endif()