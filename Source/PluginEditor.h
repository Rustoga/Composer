#pragma once

#include <juce_gui_extra/juce_gui_extra.h>
#include <map>
#include "PluginProcessor.h"

namespace OceanVoice {

//==============================================================================
// A rotary slider that resets to its stored default on double-click.
class ResetSlider : public juce::Slider
{
private:
    double defaultValue = 0.5;
    juce::String suffix;

public:
    ResetSlider() = default;

    void setDefaultValue (double v) { defaultValue = v; }
    void setDisplaySuffix (const juce::String& s) { suffix = s; }
    const juce::String& getDisplaySuffix() const noexcept { return suffix; }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        setValue (defaultValue, juce::sendNotification);
        juce::Slider::mouseDoubleClick (e);
    }
};

//==============================================================================
// Simple vertical level meter with peak hold
class LevelMeter : public juce::Component
{
public:
    LevelMeter() = default;

    void setLevel (float level01) { level = juce::jlimit (0.0f, 1.0f, level01); repaint(); }
    void setPeak (float peak01)   { peak = juce::jlimit (0.0f, 1.0f, peak01); repaint(); }

    void paint (juce::Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat().reduced (2.0f);
        const int segments = 12;
        const float segH = bounds.getHeight() / static_cast<float> (segments);

        // Background rail
        g.setColour (juce::Colour (0xff0A1A20));
        g.fillRoundedRectangle (bounds, 3.0f);

        // Meter segments
        const float fillLevel = level * static_cast<float> (segments);
        for (int i = 0; i < segments; ++i)
        {
            const float segTop = bounds.getBottom() - (i + 1) * segH;
            const bool lit = static_cast<float> (i) < fillLevel;

            juce::Colour segCol;
            if (!lit)
                segCol = juce::Colour (0xff1C3A44).withAlpha (0.5f);
            else if (i < segments * 0.6f)
                segCol = accent;
            else if (i < segments * 0.85f)
                segCol = juce::Colour (0xffFFB300);
            else
                segCol = freezeLed;

            g.setColour (lit ? segCol : segCol.withAlpha (0.3f));
            g.fillRoundedRectangle (bounds.removeFromBottom (segH - 1.0f), 2.0f);
            bounds = bounds.withBottom (bounds.getBottom() - segH);
        }

        // Peak marker
        const float peakY = bounds.getBottom() - peak * bounds.getHeight();
        g.setColour (iceWhite);
        g.drawLine (bounds.getX(), peakY, bounds.getRight(), peakY, 1.0f);
    }

private:
    float level = 0.0f, peak = 0.0f;
    static inline const juce::Colour accent   = juce::Colour (0xff4CE8FF);
    static inline const juce::Colour freezeLed = juce::Colour (0xffFF3B5C);
    static inline const juce::Colour iceWhite  = juce::Colour (0xffE8F7FA);
};

//==============================================================================
class KnobLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float /*rotaryStartAngle*/, float /*rotaryEndAngle*/,
                           juce::Slider& slider) override;
    juce::Font getLabelFont (juce::Label&) override;
};

//==============================================================================
class RoutingDisplay : public juce::Component
{
public:
    RoutingDisplay (PluginProcessor& p);
    void paint (juce::Graphics& g) override;
    void resized() override;
    void setOrder (BlockID s0, BlockID s1, BlockID s2, BlockID s3);
    void setParallel (bool p);
    void setActivity (float activity);          // 0..1 current signal activity
    void setBlockActive (BlockID id, bool active);
    void advanceAnimation (float deltaSeconds); // advance pulse + slot levels

private:
    PluginProcessor& processor;
    std::array<BlockID, 4> order { BlockID::DelayA, BlockID::DelayB, BlockID::Reverb, BlockID::Looper };
    bool parallelDelays = false;
    float pulsePos = 0.0f;                      // position along chain 0..4
    std::array<float, 4> slotLevels { 0.0f, 0.0f, 0.0f, 0.0f };
    std::array<bool, 4> blockActive { true, true, true, true };
    float activity = 0.0f;
    std::map<BlockID, juce::Colour> blockColours {
        { BlockID::DelayA, juce::Colour (0xff4CE8FF) },
        { BlockID::DelayB, juce::Colour (0xff38E4FF) },
        { BlockID::Reverb, juce::Colour (0xff00FF88) },
        { BlockID::Looper, juce::Colour (0xffFF3B5C) }
    };
    juce::String blockName (BlockID id) const;
};

//==============================================================================
class PluginEditor : public juce::AudioProcessorEditor,
                     public juce::Timer,
                     public juce::FileDragAndDropTarget
{
public:
    explicit PluginEditor (PluginProcessor& p);
    ~PluginEditor() override;

    void paint (juce::Graphics& g) override;
    void resized() override;
    void timerCallback() override;

private:
    PluginProcessor& processor;
    KnobLookAndFeel knobLnf;

    // ---------- Theme colours (WCAG AA >= 4.5:1 against dark bg) ----------
    static inline const juce::Colour bgStart   = juce::Colour (0xff0B3B46);
    static inline const juce::Colour bgEnd     = juce::Colour (0xff07262E);
    static inline const juce::Colour panel     = juce::Colour (0xff092229);
    static inline const juce::Colour border    = juce::Colour (0xff1C5D6B);
    static inline const juce::Colour accent    = juce::Colour (0xff4CE8FF);
    static inline const juce::Colour iceWhite  = juce::Colour (0xffE8F7FA);
    static inline const juce::Colour activeLed = juce::Colour (0xff00FF88);
    static inline const juce::Colour freezeLed = juce::Colour (0xffFF3B5C);

public:
    static inline const juce::Colour getBorderColour() { return border; }

private:
    // ---------- Macro layer (character centerpiece) ----------
    struct MacroTarget { juce::String paramId; float lo; float hi; };
    ResetSlider macroKnobs[5];
    juce::Label macroLabels[5];
    std::vector<MacroTarget> macroMap[5];
    void setupMacros();
    void macroChanged (int index);

    // ---------- Level meters ----------
    LevelMeter inputMeter, outputMeter;
    juce::Label inputMeterLabel, outputMeterLabel;

    // ---------- Sections ----------
    void layoutHeader   (juce::Rectangle<int> area, int fullW, int fullH);
    void layoutMacroRow (juce::Rectangle<int> area, int fullW, int fullH);
    void layoutRouting  (juce::Rectangle<int> area, int fullW, int fullH);
    void layoutDelayRow (juce::Rectangle<int> area, bool isDelayA, int fullW, int rowH);
    void layoutReverbRow(juce::Rectangle<int> area, int fullW, int rowH);
    void layoutRightCol (juce::Rectangle<int> area, int fullW, int fullH);
    void layoutFootswitches (juce::Rectangle<int> area, int fullW, int fullH);

    // ---------- Test & Safety Strip ----------
    juce::TextButton testBtn   { "CLAP (Drop WAV)" };
    juce::ToggleButton testLoopBtn { "LOOP" };
    juce::ToggleButton micBtn  { "MIC LIVE" };
    juce::Label limiterLedLabel;
    juce::Label signalLedLabel;
    juce::String testFileName;

    void filesDropped (const juce::StringArray& files, int /*x*/, int /*y*/) override;
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void layoutTestStrip (juce::Rectangle<int> area, int fullW, int fullH);

    // ---------- UI components ----------
    juce::ComboBox presetBox;
    juce::ToggleButton trailBtn, mergeBtn, killDryBtn, eqOnBtn;

    // Delay A row
    juce::ComboBox delayAModeBox, delayASubdivBox;
    ResetSlider delayATimeKnob, delayAFbKnob, delayAToneKnob, delayAMixKnob;
    juce::ToggleButton delayAPingPongBtn, delayAFreezeBtn, delayAToneHPBtn;
    ResetSlider delayAP1Knob, delayAP2Knob;
    juce::Label delayATimeLabel, delayAFbLabel, delayAToneLabel, delayAMixLabel;

    // Delay B row
    juce::ComboBox delayBModeBox, delayBSubdivBox;
    ResetSlider delayBTimeKnob, delayBFbKnob, delayBToneKnob, delayBMixKnob;
    juce::ToggleButton delayBPingPongBtn, delayBFreezeBtn, delayBToneHPBtn;
    ResetSlider delayBP1Knob, delayBP2Knob;
    juce::Label delayBTimeLabel, delayBFbLabel, delayBToneLabel, delayBMixLabel;

    // Reverb row
    juce::ComboBox reverbModeBox;
    ResetSlider reverbPreDelayKnob, reverbShimmerKnob, reverbDecayKnob, reverbToneKnob, reverbMixKnob;
    juce::ToggleButton reverbToneHPBtn, reverbFreezeBtn;
    ResetSlider reverbP1Knob, reverbP2Knob;

    // Vocal pre / Global / Ducker
    ResetSlider vocalHpfKnob, vocalCompKnob, vocalDeEssKnob;
    ResetSlider duckerAmtKnob, duckerRelKnob, masterMixKnob, inputTrimKnob, outputTrimKnob;
    juce::Label grMeterLabel;

    // Footswitches
    juce::ToggleButton fs1Btn, fs2Btn, fs3Btn;

    // Looper transport
    juce::ToggleButton looperPlayBtn, looperStopBtn, looperRecordBtn, looperClearBtn;
    juce::ToggleButton looperHalfSpeedBtn, looperReverseBtn;
    ResetSlider looperLevelKnob;
    juce::Label looperLevelLabel;

    // Routing
    RoutingDisplay routingDisplay;

    // Parameter attachments
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> sliderAttachments;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> comboAttachments;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> buttonAttachments;

    // Helpers
    void styleKnob (ResetSlider& s, float def);
    void styleCombo (juce::ComboBox& c);
    void styleToggle (juce::ToggleButton& b, const juce::String& text, juce::Colour led);
    void styleLabel (juce::Label& l, const juce::String& text, juce::Colour colour);
    void attachSlider (juce::Slider& s, const juce::String& id);
    void attachCombo  (juce::ComboBox& c, const juce::String& id);
    void attachButton (juce::ToggleButton& b, const juce::String& id);
    int timerIntervalMs { 100 };

    float inputPeakEnv  = 0.0f;
    float outputPeakEnv = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginEditor)
};

} // namespace OceanVoice
