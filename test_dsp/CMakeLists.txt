cmake_minimum_required(VERSION 3.22)
project(OceanVoiceTest)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find JUCE
set(JUCE_DIR "/Users/shind/JUCE")
list(APPEND CMAKE_MODULE_PATH "${JUCE_DIR}/cmake/modules")
find_package(JUCE REQUIRED COMPONENTS juce_audio_basics juce_audio_formats juce_dsp juce_core)

add_executable(OceanVoiceTest test_dsp.cpp)
target_link_libraries(OceanVoiceTest PRIVATE juce::juce_audio_basics juce::juce_audio_formats juce::juce_dsp juce::juce_core)
target_include_directories(OceanVoiceTest PRIVATE ${CMAKE_SOURCE_DIR}/Source ${CMAKE_SOURCE_DIR}/Source/DSP)