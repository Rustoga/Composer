cmake_minimum_required (VERSION 3.22)

project (OceanVoice VERSION 1.0.0 LANGUAGES C CXX)

# Path to JUCE installation
set (JUCE_ROOT "/Users/shind/JUCE" CACHE PATH "Path to JUCE framework")

# Include JUCE as a subdirectory
add_subdirectory (${JUCE_ROOT} ${CMAKE_BINARY_DIR}/JUCE EXCLUDE_FROM_ALL)

#------------------------------------------------------------------------------
# Plugin target using JUCE's built-in plugin wrapper
#------------------------------------------------------------------------------
juce_add_plugin (VocAbys
    PLUGIN_NAME "VocAbys"
    PLUGIN_DESC "Ultimate Vocal Ambient Workstation (MOOER Ocean Machine TDL3 inspired)"
    PLUGIN_COMPANY "RustogAudio"
    PLUGIN_VERSION "1.0.0"
    PLUGIN_MANUFACTURER_CODE Rust
    PLUGIN_CODE OVOV
    PLUGIN_CHANNEL_CONFIG 1-in 2-out
    PLUGIN_CHANNEL_CONFIG 2-in 2-out
    PLUGIN_IS_SYNTH 0
    PLUGIN_STANDALONE 1
    PLUGIN_AU 1
    PLUGIN_VST3 1
    FORMATS Standalone AU VST3
    FILES
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
)

target_sources (VocAbys PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/DSP/VocalPreProcessor.h
    Source/DSP/DelayEngine.h
    Source/DSP/RoutingMatrix.h
    Source/DSP/ShimmerReverb.h
    Source/DSP/StereoLooper.h
)

target_include_directories (VocAbys PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/Source
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/DSP
)

target_compile_definitions (VocAbys PUBLIC
    JUCE_STRICT_REFCOUNTEDPOINTER=0
    JUCE_IGNORE_VST3_MISMATCHED_PARAMETER_ID_WARNING=1
    JUCE_USE_MP3AUDIOFORMAT=1
)

target_link_libraries (VocAbys
    PRIVATE
        juce::juce_audio_devices
    PUBLIC
        juce::juce_dsp
        juce::juce_audio_utils
        juce::juce_audio_formats
)

if (APPLE)
    target_compile_options (VocAbys PRIVATE -Wall -Wextra)
endif ()
