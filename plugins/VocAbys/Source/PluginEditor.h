#pragma once

#include "PluginProcessor.h"

//==============================================================================
class VocAbysAudioProcessorEditor  : public juce::AudioProcessorEditor
{
public:
    VocAbysAudioProcessorEditor (VocAbysAudioProcessor&);
    ~VocAbysAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    VocAbysAudioProcessor& audioProcessor;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocAbysAudioProcessorEditor)
};