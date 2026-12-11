cmake_minimum_required (VERSION 3.22)
project (OceanVoiceTest LANGUAGES C CXX)

set (JUCE_ROOT "/Users/shind/JUCE" CACHE PATH "Path to JUCE framework")
add_subdirectory (${JUCE_ROOT} ${CMAKE_BINARY_DIR}/JUCE_TEST EXCLUDE_FROM_ALL)

add_executable (OceanVoiceTest
    OceanVoiceTest.cpp
    ../Source/PluginProcessor.cpp
    ../Source/PluginEditor.cpp
)

target_include_directories (OceanVoiceTest PRIVATE
    ../Source
    ../Source/DSP
    ${JUCE_ROOT}/modules
)

target_compile_definitions (OceanVoiceTest PUBLIC
    JUCE_STRICT_REFCOUNTEDPOINTER=0
    JUCE_IGNORE_VST3_MISMATCHED_PARAMETER_ID_WARNING=1
)

target_link_libraries (OceanVoiceTest
    PRIVATE
        juce::juce_audio_devices
    PUBLIC
        juce::juce_dsp
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_core
)

if (APPLE)
    target_compile_options (OceanVoiceTest PRIVATE -Wall -Wextra)
endif ()
