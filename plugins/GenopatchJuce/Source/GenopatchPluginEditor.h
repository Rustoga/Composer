#pragma once

#include <JuceHeader.h>
#include "GenopatchPluginProcessor.h"

//==============================================================================
// Small waveform thumbnail for the reference sample.
class ReferenceWaveformComponent  : public juce::Component
{
public:
    ReferenceWaveformComponent() {}
    void setBuffer (const juce::AudioBuffer<float>& buffer)
    {
        const int n = buffer.getNumSamples();
        const float* ch = buffer.getReadPointer (0);
        const int w = 400;
        thumb.clear();
        if (n <= 1) { repaint(); return; }
        const int step = std::max (1, n / w);
        thumb.resize (w);
        for (int i = 0; i < w; ++i)
        {
            float peak = 0.0f;
            for (int s = 0; s < step && i * step + s < n; ++s)
                peak = juce::jmax (peak, std::abs (ch[i * step + s]));
            thumb[i] = peak;
        }
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat().reduced (2.0f);
        g.fillAll (juce::Colour (0xff0a0f1a));
        g.setColour (juce::Colour (0xff1a1a2e));
        g.drawRect (bounds, 1.0f);
        if (thumb.empty()) return;
        g.setColour (juce::Colour (0xff00ff88));
        float midY = bounds.getCentreY();
        float scaleY = bounds.getHeight() * 0.45f;
        juce::Path p;
        p.startNewSubPath (bounds.getX(), midY - thumb[0] * scaleY);
        for (int i = 1; i < (int)thumb.size(); ++i)
        {
            float x = bounds.getX() + (float)i / (float)(thumb.size() - 1) * bounds.getWidth();
            float y = midY - thumb[i] * scaleY;
            p.lineTo (x, y);
        }
        g.strokePath (p, juce::PathStrokeType (1.5f));
    }

private:
    std::vector<float> thumb;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ReferenceWaveformComponent)
};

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
class GenopatchAudioProcessorEditor  : public juce::AudioProcessorEditor,
                                       private juce::Timer
{
public:
    GenopatchAudioProcessorEditor (GenopatchAudioProcessor&);
    ~GenopatchAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;

private:
    GenopatchAudioProcessor& audioProcessor;

    // Top controls
    juce::TextButton loadButton { "Load Reference…" };
    juce::ToggleButton learnButton { "Learn / Evolve" };
    juce::TextButton applyButton { "Apply Best → Synth" };
    juce::TextButton testNoteButton { "Test Note" };

    // GA controls
    juce::Slider generationsSlider, populationSlider, mutationSlider;
    juce::Label generationsValue, populationValue, mutationValue;
    juce::Label generationsName, populationName, mutationName;

    // Status
    juce::Label generationLabel, fitnessLabel;

    // Best params (read-only display)
    juce::Label geneFreq, geneCutoff, geneAttack, geneDecay, geneSustain, geneRelease, geneAmp;
    juce::Label geneFreqName, geneCutoffName, geneAttackName, geneDecayName, geneSustainName, geneReleaseName, geneAmpName;

    // Reference
    ReferenceWaveformComponent referenceWaveform;
    juce::Label referenceInfo;

    // Meters
    LevelMeterComponent meterL, meterR;

    // APVTS attachments
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> learnAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> generationsAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> populationAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> mutationAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> oscTypeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> freqAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> detuneAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attackAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> decayAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sustainAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> releaseAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> cutoffAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> resonanceAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> amplitudeAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GenopatchAudioProcessorEditor)
};
