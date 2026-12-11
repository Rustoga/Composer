#include "PluginProcessor.h"
#include "PluginEditor.h"

VocAbysAudioProcessorEditor::VocAbysAudioProcessorEditor (VocAbysAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    setSize (800, 600);
}

VocAbysAudioProcessorEditor::~VocAbysAudioProcessorEditor() {}

void VocAbysAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black);
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (24.0f, juce::Font::bold));
    g.drawText ("VocAbys", getLocalBounds(), juce::Justification::centred, true);
}

void VocAbysAudioProcessorEditor::resized()
{
}