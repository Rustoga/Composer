#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

//==============================================================================
class LevelMeterComponent  : public juce::Component
{
public:
    LevelMeterComponent() {}
    void setLevel (float level) { currentLevel = juce::jlimit (0.0f, 1.0f, level); repaint(); }
    void paint (juce::Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat();
        g.fillAll (juce::Colour (0xff1a1a2e));
        g.setColour (juce::Colour (0xff00ff88));
        auto fillHeight = bounds.getHeight() * currentLevel;
        g.fillRect (bounds.removeFromBottom (fillHeight));
        g.setColour (juce::Colour (0xff00aa66));
        g.drawRect (bounds, 1.0f);
    }
private:
    float currentLevel = 0.0f;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LevelMeterComponent)
};

//==============================================================================
class WaveformVisualizerComponent  : public juce::Component
{
public:
    WaveformVisualizerComponent() {}
    
    void setBuffer (const std::array<float, 512>& buffer, int writePos, int voiceCount, float peakDb)
    {
        for (int i = 0; i < 512; ++i)
        {
            int idx = (writePos + i) % 512;
            drawBuffer[i] = buffer[idx];
        }
        voiceCount_ = voiceCount;
        peakDb_ = peakDb;
        repaint();
    }
    
    void paint (juce::Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat().reduced (2.0f);
        
        g.fillAll (juce::Colour (0xff050810));
        
        g.setColour (juce::Colour (0xff00aa66));
        g.drawRect (bounds, 1.0f);
        
        g.setColour (juce::Colour (0xff004422));
        float centerY = bounds.getCentreY();
        g.drawLine (bounds.getX(), centerY, bounds.getRight(), centerY, 0.5f);
        
        g.setColour (juce::Colour (0xff00ff88));
        float midY = bounds.getCentreY();
        float scaleY = bounds.getHeight() * 0.45f;
        
        juce::Path waveform;
        waveform.startNewSubPath (bounds.getX(), midY - drawBuffer[0] * scaleY);
        
        for (int i = 1; i < 512; ++i)
        {
            float x = bounds.getX() + (float)i / 511.0f * bounds.getWidth();
            float y = midY - drawBuffer[i] * scaleY;
            waveform.lineTo (x, y);
        }
        
        g.strokePath (waveform, juce::PathStrokeType (1.5f));
        
        g.setColour (juce::Colour (0xff00ff88));
        g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
        g.drawText ("Voices: " + juce::String (voiceCount_) + "  Peak: " + juce::String (peakDb_, 1) + " dB",
                    bounds.getX() + 4, bounds.getY() + 2, bounds.getWidth() - 8, 14,
                    juce::Justification::centredLeft);
    }
    
private:
    float drawBuffer[512] = {0};
    int voiceCount_ = 0;
    float peakDb_ = -120.0f;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WaveformVisualizerComponent)
};

//==============================================================================
class OceanNoiseGeneratorAudioProcessorEditor  : public juce::AudioProcessorEditor,
                                                 private juce::Timer
{
public:
    OceanNoiseGeneratorAudioProcessorEditor (OceanNoiseGeneratorAudioProcessor&);
    ~OceanNoiseGeneratorAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;

private:
    OceanNoiseGeneratorAudioProcessor& audioProcessor;
    
    // Top bar
    juce::ComboBox modeSelector;
    juce::Label modeLabel;
    juce::ToggleButton droneButton;
    WaveformVisualizerComponent waveformVisualizer;
    
    // Mode 0: Surface Waves
    juce::Slider waveDepthSlider, swellRateSlider, swellDepthSlider;
    juce::Slider surfAmountSlider, sprayAmountSlider, stereoWidthSlider;
    juce::Label waveDepthValue, swellRateValue, swellDepthValue;
    juce::Label surfAmountValue, sprayAmountValue, stereoWidthValue;
    juce::Label waveDepthName, swellRateName, swellDepthName;
    juce::Label surfAmountName, sprayAmountName, stereoWidthName;
    
    // Mode 1: Deep Ocean
    juce::Slider brownMixSlider, subFreqSlider, subDepthSlider;
    juce::Slider resonanceQSlider, phaseDriftSlider;
    juce::Label brownMixValue, subFreqValue, subDepthValue;
    juce::Label resonanceQValue, phaseDriftValue;
    juce::Label brownMixName, subFreqName, subDepthName;
    juce::Label resonanceQName, phaseDriftName;
    
    // Mode 2: Underwater
    juce::Slider lpCutoffSlider, lpResonanceSlider;
    juce::Slider allpassDepthSlider, allpassRateSlider;
    juce::Slider bubbleRateSlider, bubbleAmountSlider;
    juce::Label lpCutoffValue, lpResonanceValue;
    juce::Label allpassDepthValue, allpassRateValue;
    juce::Label bubbleRateValue, bubbleAmountValue;
    juce::Label lpCutoffName, lpResonanceName;
    juce::Label allpassDepthName, allpassRateName;
    juce::Label bubbleRateName, bubbleAmountName;
    
    // Rain Modes
    juce::Slider dropletRateSlider, dropletDensitySlider, dropletFreqSlider, dropletDecaySlider;
    juce::Slider rainBedMixSlider, rainBedFreqSlider, rainBedWidthSlider;
    juce::Slider impactMixSlider, windGustRateSlider, windGustDepthSlider;
    juce::Label dropletRateValue, dropletDensityValue, dropletFreqValue, dropletDecayValue;
    juce::Label rainBedMixValue, rainBedFreqValue, rainBedWidthValue;
    juce::Label impactMixValue, windGustRateValue, windGustDepthValue;
    juce::Label dropletRateName, dropletDensityName, dropletFreqName, dropletDecayName;
    juce::Label rainBedMixName, rainBedFreqName, rainBedWidthName;
    juce::Label impactMixName, windGustRateName, windGustDepthName;
    
    // Global ADSR
    juce::Slider attackSlider, decaySlider, sustainSlider, releaseSlider;
    juce::Label attackValue, decayValue, sustainValue, releaseValue;
    juce::Label attackName, decayName, sustainName, releaseName;
    
    LevelMeterComponent meterL, meterR;
    
    juce::MidiKeyboardComponent midiKeyboard { audioProcessor.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard };

    // Space controls
    juce::ComboBox spaceSelector;
    juce::Label spaceLabel;
    juce::ToggleButton spaceEnabledButton;
    juce::Slider spaceMixSlider;
    juce::Label spaceMixName, spaceMixValue;

    // APVTS Attachments
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> droneAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> spaceSelectorAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> spaceEnabledAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> spaceMixAttachment;
    
    // Main rotaries
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> waveDepthAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> swellRateAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> swellDepthAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> surfAmountAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sprayAmountAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> stereoWidthAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> brownMixAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> subFreqAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> subDepthAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> resonanceQAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> phaseDriftAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> lpCutoffAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> lpResonanceAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> allpassDepthAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> allpassRateAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> bubbleRateAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> bubbleAmountAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> dropletRateAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> dropletDensityAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> dropletFreqAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> dropletDecayAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> rainBedMixAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> rainBedFreqAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> rainBedWidthAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> impactMixAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> windGustRateAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> windGustDepthAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attackAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> decayAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sustainAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> releaseAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OceanNoiseGeneratorAudioProcessorEditor)
};