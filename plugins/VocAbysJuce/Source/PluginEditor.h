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
        g.fillAll (juce::Colour (0xff0a0f1a));
        g.setColour (juce::Colour (0xff004422));
        g.drawRect (bounds, 1.5f);

        auto fillHeight = bounds.getHeight() * currentLevel;
        g.setColour (juce::Colour (0xff00ff88));
        g.fillRect (bounds.removeFromBottom (fillHeight).reduced (2.0f));

        g.setColour (juce::Colour (0xff00aa66));
        for (int i = 1; i < 10; ++i)
        {
            float y = bounds.getBottom() - bounds.getHeight() * i * 0.1f;
            g.drawLine (bounds.getX() + 2, y, bounds.getRight() - 2, y, 0.5f);
        }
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
class DragDropZone  : public juce::Component,
                      public juce::FileDragAndDropTarget
{
public:
    DragDropZone (VocAbysAudioProcessor& p) : processor (p) {}

    bool isInterestedInFileDrag (const juce::StringArray& files) override
    {
        for (const auto& file : files)
        {
            juce::File f (file);
            if (f.hasFileExtension (".wav") || f.hasFileExtension (".aiff") ||
                f.hasFileExtension (".aif") || f.hasFileExtension (".flac"))
                return true;
        }
        return false;
    }

    void filesDropped (const juce::StringArray& files, int, int) override
    {
        for (const auto& file : files)
        {
            juce::File f (file);
            if (f.hasFileExtension (".wav") || f.hasFileExtension (".aiff") ||
                f.hasFileExtension (".aif") || f.hasFileExtension (".flac"))
            {
                if (processor.audioFileHandler.loadFile (f))
                {
                    processor.sampleLoaded = true;
                    repaint();
                }
            }
        }
    }

    void paint (juce::Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat().reduced (4.0f);

        bool isOver = isInterestedInFileDrag (lastDragFiles);

        if (processor.sampleLoaded)
        {
            g.setColour (juce::Colour (0xff004422));
            g.fillRoundedRectangle (bounds, 8.0f);
            g.setColour (juce::Colour (0xff00ff88));

            juce::String name = processor.audioFileHandler.getFileName();
            if (name.length() > 30) name = name.substring (0, 27) + "...";

            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawText (name, bounds.reduced (10.0f), juce::Justification::centredLeft);

            float dur = processor.audioFileHandler.getDuration();
            juce::String durStr = juce::String (dur, 1) + "s";
            g.setFont (juce::FontOptions (10.0f));
            g.drawText (durStr, bounds.reduced (10.0f), juce::Justification::centredRight);
        }
        else
        {
            g.setColour (isOver ? juce::Colour (0xff003322) : juce::Colour (0xff0a1a2e));
            g.fillRoundedRectangle (bounds, 8.0f);

            g.setColour (isOver ? juce::Colour (0xff00ff88) : juce::Colour (0xff00aa66));
            g.drawDashedLine (juce::Line<float> (bounds.getX(), bounds.getCentreY(), bounds.getRight(), bounds.getCentreY()),
                             (const float[]) {4.0f, 4.0f}, 2, 1.0f);

            g.setColour (isOver ? juce::Colour (0xff00ff88) : juce::Colour (0xff008866));
            g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
            g.drawText (isOver ? "DROP AUDIO FILE HERE" : "DRAG & DROP WAV/AIFF/FLAC",
                       bounds.reduced (10.0f), juce::Justification::centred);
        }

        g.setColour (juce::Colour (0xff00aa66));
        g.drawRoundedRectangle (bounds, 8.0f, 2.0f);
    }

    void fileDragEnter (const juce::StringArray& files, int, int) override
    {
        lastDragFiles = files;
        repaint();
    }

    void fileDragExit (const juce::StringArray&) override
    {
        lastDragFiles.clear();
        repaint();
    }

private:
    VocAbysAudioProcessor& processor;
    juce::StringArray lastDragFiles;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DragDropZone)
};

//==============================================================================
class VocAbysAudioProcessorEditor  : public juce::AudioProcessorEditor,
                                      private juce::Timer
{
public:
    VocAbysAudioProcessorEditor (VocAbysAudioProcessor&);
    ~VocAbysAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;

private:
    VocAbysAudioProcessor& audioProcessor;

    // Top bar
    std::unique_ptr<juce::ComboBox> modeSelector;
    std::unique_ptr<juce::Label> modeLabel;
    std::unique_ptr<juce::ToggleButton> droneButton;
    std::unique_ptr<juce::ToggleButton> playButton;
    std::unique_ptr<juce::TextButton> resetButton;
    std::unique_ptr<WaveformVisualizerComponent> waveformVisualizer;
    std::unique_ptr<DragDropZone> dropZone;

    // Engine (Abyssal Waves) - 6 knobs
    std::unique_ptr<juce::Slider> waveDepthSlider;
    std::unique_ptr<juce::Slider> swellRateSlider;
    std::unique_ptr<juce::Slider> swellDepthSlider;
    std::unique_ptr<juce::Slider> surfAmountSlider;
    std::unique_ptr<juce::Slider> sprayAmountSlider;
    std::unique_ptr<juce::Slider> stereoWidthSlider;
    std::unique_ptr<juce::Label> waveDepthValue;
    std::unique_ptr<juce::Label> swellRateValue;
    std::unique_ptr<juce::Label> swellDepthValue;
    std::unique_ptr<juce::Label> surfAmountValue;
    std::unique_ptr<juce::Label> sprayAmountValue;
    std::unique_ptr<juce::Label> stereoWidthValue;
    std::unique_ptr<juce::Label> waveDepthName;
    std::unique_ptr<juce::Label> swellRateName;
    std::unique_ptr<juce::Label> swellDepthName;
    std::unique_ptr<juce::Label> surfAmountName;
    std::unique_ptr<juce::Label> sprayAmountName;
    std::unique_ptr<juce::Label> stereoWidthName;

    // Deep Trench - 5 knobs
    std::unique_ptr<juce::Slider> brownMixSlider;
    std::unique_ptr<juce::Slider> subFreqSlider;
    std::unique_ptr<juce::Slider> subDepthSlider;
    std::unique_ptr<juce::Slider> resonanceQSlider;
    std::unique_ptr<juce::Slider> phaseDriftSlider;
    std::unique_ptr<juce::Label> brownMixValue;
    std::unique_ptr<juce::Label> subFreqValue;
    std::unique_ptr<juce::Label> subDepthValue;
    std::unique_ptr<juce::Label> resonanceQValue;
    std::unique_ptr<juce::Label> phaseDriftValue;
    std::unique_ptr<juce::Label> brownMixName;
    std::unique_ptr<juce::Label> subFreqName;
    std::unique_ptr<juce::Label> subDepthName;
    std::unique_ptr<juce::Label> resonanceQName;
    std::unique_ptr<juce::Label> phaseDriftName;

    // Submerged - 6 knobs
    std::unique_ptr<juce::Slider> lpCutoffSlider;
    std::unique_ptr<juce::Slider> lpResonanceSlider;
    std::unique_ptr<juce::Slider> allpassDepthSlider;
    std::unique_ptr<juce::Slider> allpassRateSlider;
    std::unique_ptr<juce::Slider> bubbleRateSlider;
    std::unique_ptr<juce::Slider> bubbleAmountSlider;
    std::unique_ptr<juce::Label> lpCutoffValue;
    std::unique_ptr<juce::Label> lpResonanceValue;
    std::unique_ptr<juce::Label> allpassDepthValue;
    std::unique_ptr<juce::Label> allpassRateValue;
    std::unique_ptr<juce::Label> bubbleRateValue;
    std::unique_ptr<juce::Label> bubbleAmountValue;
    std::unique_ptr<juce::Label> lpCutoffName;
    std::unique_ptr<juce::Label> lpResonanceName;
    std::unique_ptr<juce::Label> allpassDepthName;
    std::unique_ptr<juce::Label> allpassRateName;
    std::unique_ptr<juce::Label> bubbleRateName;
    std::unique_ptr<juce::Label> bubbleAmountName;

    // Rain - 10 knobs (2 rows of 5)
    std::unique_ptr<juce::Slider> dropletRateSlider;
    std::unique_ptr<juce::Slider> dropletDensitySlider;
    std::unique_ptr<juce::Slider> dropletFreqSlider;
    std::unique_ptr<juce::Slider> dropletDecaySlider;
    std::unique_ptr<juce::Slider> rainBedMixSlider;
    std::unique_ptr<juce::Slider> rainBedFreqSlider;
    std::unique_ptr<juce::Slider> rainBedWidthSlider;
    std::unique_ptr<juce::Slider> impactMixSlider;
    std::unique_ptr<juce::Slider> windGustRateSlider;
    std::unique_ptr<juce::Slider> windGustDepthSlider;
    std::unique_ptr<juce::Label> dropletRateValue;
    std::unique_ptr<juce::Label> dropletDensityValue;
    std::unique_ptr<juce::Label> dropletFreqValue;
    std::unique_ptr<juce::Label> dropletDecayValue;
    std::unique_ptr<juce::Label> rainBedMixValue;
    std::unique_ptr<juce::Label> rainBedFreqValue;
    std::unique_ptr<juce::Label> rainBedWidthValue;
    std::unique_ptr<juce::Label> impactMixValue;
    std::unique_ptr<juce::Label> windGustRateValue;
    std::unique_ptr<juce::Label> windGustDepthValue;
    std::unique_ptr<juce::Label> dropletRateName;
    std::unique_ptr<juce::Label> dropletDensityName;
    std::unique_ptr<juce::Label> dropletFreqName;
    std::unique_ptr<juce::Label> dropletDecayName;
    std::unique_ptr<juce::Label> rainBedMixName;
    std::unique_ptr<juce::Label> rainBedFreqName;
    std::unique_ptr<juce::Label> rainBedWidthName;
    std::unique_ptr<juce::Label> impactMixName;
    std::unique_ptr<juce::Label> windGustRateName;
    std::unique_ptr<juce::Label> windGustDepthName;

    // ADSR (Linear) - 4 sliders
    std::unique_ptr<juce::Slider> attackSlider;
    std::unique_ptr<juce::Slider> decaySlider;
    std::unique_ptr<juce::Slider> sustainSlider;
    std::unique_ptr<juce::Slider> releaseSlider;
    std::unique_ptr<juce::Label> attackValue;
    std::unique_ptr<juce::Label> decayValue;
    std::unique_ptr<juce::Label> sustainValue;
    std::unique_ptr<juce::Label> releaseValue;
    std::unique_ptr<juce::Label> attackName;
    std::unique_ptr<juce::Label> decayName;
    std::unique_ptr<juce::Label> sustainName;
    std::unique_ptr<juce::Label> releaseName;

    // Space / Reverb
    std::unique_ptr<juce::ComboBox> spaceSelector;
    std::unique_ptr<juce::Label> spaceLabel;
    std::unique_ptr<juce::ToggleButton> spaceEnabledButton;
    std::unique_ptr<juce::Slider> spaceMixSlider;
    std::unique_ptr<juce::Label> spaceMixValue;
    std::unique_ptr<juce::Label> spaceMixName;

    // Effects
    std::unique_ptr<juce::ToggleButton> delayEnabledButton;
    std::unique_ptr<juce::Slider> delayMixSlider;
    std::unique_ptr<juce::Slider> delayTimeSlider;
    std::unique_ptr<juce::Slider> delayFeedbackSlider;
    std::unique_ptr<juce::Label> delayMixValue;
    std::unique_ptr<juce::Label> delayTimeValue;
    std::unique_ptr<juce::Label> delayFeedbackValue;
    std::unique_ptr<juce::Label> delayMixName;
    std::unique_ptr<juce::Label> delayTimeName;
    std::unique_ptr<juce::Label> delayFeedbackName;

    std::unique_ptr<juce::ToggleButton> distortionEnabledButton;
    std::unique_ptr<juce::Slider> distortionMixSlider;
    std::unique_ptr<juce::Slider> distortionDriveSlider;
    std::unique_ptr<juce::Slider> distortionToneSlider;
    std::unique_ptr<juce::Label> distortionMixValue;
    std::unique_ptr<juce::Label> distortionDriveValue;
    std::unique_ptr<juce::Label> distortionToneValue;
    std::unique_ptr<juce::Label> distortionMixName;
    std::unique_ptr<juce::Label> distortionDriveName;
    std::unique_ptr<juce::Label> distortionToneName;

    std::unique_ptr<juce::ToggleButton> chorusEnabledButton;
    std::unique_ptr<juce::Slider> chorusMixSlider;
    std::unique_ptr<juce::Slider> chorusRateSlider;
    std::unique_ptr<juce::Slider> chorusDepthSlider;
    std::unique_ptr<juce::Label> chorusMixValue;
    std::unique_ptr<juce::Label> chorusRateValue;
    std::unique_ptr<juce::Label> chorusDepthValue;
    std::unique_ptr<juce::Label> chorusMixName;
    std::unique_ptr<juce::Label> chorusRateName;
    std::unique_ptr<juce::Label> chorusDepthName;

    // Limiter / Master
    std::unique_ptr<juce::ToggleButton> limiterEnabledButton;
    std::unique_ptr<juce::Slider> limiterCeilingSlider;
    std::unique_ptr<juce::Label> limiterCeilingValue;
    std::unique_ptr<juce::Label> limiterCeilingName;
    std::unique_ptr<juce::Slider> masterVolumeSlider;
    std::unique_ptr<juce::Label> masterVolumeValue;
    std::unique_ptr<juce::Label> masterVolumeName;

    // Sample Player
    std::unique_ptr<juce::ToggleButton> sampleLoopButton;
    std::unique_ptr<juce::Slider> sampleGainSlider;
    std::unique_ptr<juce::Label> sampleGainValue;
    std::unique_ptr<juce::Label> sampleGainName;
    std::unique_ptr<juce::Label> sampleInfoLabel;

    // Meters
    std::unique_ptr<LevelMeterComponent> meterL;
    std::unique_ptr<LevelMeterComponent> meterR;
    std::unique_ptr<juce::MidiKeyboardComponent> midiKeyboard;

    // APVTS Attachments
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> droneAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> playAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> resetAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> spaceSelectorAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> spaceMixAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> delayEnabledAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> distortionEnabledAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> chorusEnabledAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> limiterEnabledAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> sampleLoopAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> spaceEnabledAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> masterVolumeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> delayMixAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> delayTimeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> delayFeedbackAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> distortionMixAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> distortionDriveAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> distortionToneAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> chorusMixAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> chorusRateAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> chorusDepthAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> limiterCeilingAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sampleGainAttachment;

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

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocAbysAudioProcessorEditor)
};