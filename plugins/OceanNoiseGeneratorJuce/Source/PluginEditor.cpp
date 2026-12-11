#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <cmath>

//==============================================================================
// Helper functions for UI
//==============================================================================
static void setupRotary (juce::Slider& s, juce::Label& v, juce::Label& n,
                         const juce::String& name, const juce::String& unit,
                         float min, float max, float interval, float def,
                         juce::AudioProcessorValueTreeState& apvts,
                         const juce::String& paramId,
                         std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>& attachment)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 50, 16);
    s.setRange (min, max, interval);
    s.setValue (def);
    s.setColour (juce::Slider::rotarySliderFillColourId, juce::Colour (0xff00ff88));
    s.setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xff006644));
    s.setColour (juce::Slider::thumbColourId, juce::Colour (0xff00ff88));
    s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colour (0xff004422));
    s.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (0xff0a0f1a));
    s.setColour (juce::Slider::textBoxTextColourId, juce::Colour (0xff88ffcc));

    n.setText (name, juce::dontSendNotification);
    n.setJustificationType (juce::Justification::centred);
    n.setFont (juce::FontOptions (9.0f, juce::Font::bold));
    n.setColour (juce::Label::textColourId, juce::Colour (0xff00cc66));

    v.setJustificationType (juce::Justification::centred);
    v.setFont (juce::FontOptions (8.0f));
    v.setColour (juce::Label::textColourId, juce::Colour (0xff88ffcc));

    s.onValueChange = [&v, unit, &s]()
    {
        v.setText (juce::String (s.getValue(), 2) + unit, juce::dontSendNotification);
    };

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, paramId, s);
}

//==============================================================================
OceanNoiseGeneratorAudioProcessorEditor::OceanNoiseGeneratorAudioProcessorEditor (OceanNoiseGeneratorAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    setSize (1000, 700);
    setResizable (true, true);
    setResizeLimits (900, 600, 1400, 900);

    auto& apvts = audioProcessor.getParameterTree();

    // ---- Top Bar ----
    addAndMakeVisible (modeSelector);
    modeSelector.addItem ("0: Surface Waves", 1);
    modeSelector.addItem ("1: Deep Ocean", 2);
    modeSelector.addItem ("2: Underwater", 3);
    modeSelector.addItem ("3: Light Drizzle", 4);
    modeSelector.addItem ("4: Steady Rain", 5);
    modeSelector.addItem ("5: Heavy Downpour", 6);
    modeSelector.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff0a1d24));
    modeSelector.setColour (juce::ComboBox::textColourId, juce::Colour (0xff00ff88));
    modeSelector.setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff00ff88));
    modeSelector.setColour (juce::ComboBox::arrowColourId, juce::Colour (0xff00ff88));
    modeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (audioProcessor.getParameterTree(), "mode", modeSelector);

    modeLabel.setText ("MODE", juce::dontSendNotification);
    modeLabel.setJustificationType (juce::Justification::centred);
    modeLabel.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    modeLabel.setColour (juce::Label::textColourId, juce::Colour (0xff00ff88));
    addAndMakeVisible (modeLabel);

    addAndMakeVisible (droneButton);
    droneButton.setButtonText ("DRONE / HOLD");
    droneButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff003322));
    droneButton.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff00ff88));
    droneButton.setColour (juce::TextButton::textColourOffId, juce::Colour (0xff88ffcc));
    droneButton.setColour (juce::TextButton::textColourOnId, juce::Colour (0xffffff));
    droneButton.setClickingTogglesState (true);
    droneButton.setToggleState (true, juce::dontSendNotification);
    droneAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (audioProcessor.getParameterTree(), "droneMode", droneButton);

    addAndMakeVisible (waveformVisualizer);

    // ---- Main Rotaries ----
    auto setupRotary = [this] (juce::Slider& s, juce::Label& v, juce::Label& n,
                               const juce::String& name, const juce::String& unit,
                               float min, float max, float interval, float def,
                               const juce::String& paramId,
                               std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>& attachment)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 55, 16);
        s.setRange (min, max, interval);
        s.setDoubleClickReturnValue (true, (min + max) * 0.5f);
        s.setValue (def);
        s.setColour (juce::Slider::rotarySliderFillColourId, juce::Colour (0xff00ff88));
        s.setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xff006644));
        s.setColour (juce::Slider::thumbColourId, juce::Colour (0xff00ff88));
        s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colour (0xff004422));
        s.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (0xff0a0f1a));
        s.setColour (juce::Slider::textBoxTextColourId, juce::Colour (0xff88ffcc));

        n.setText (name, juce::dontSendNotification);
        n.setJustificationType (juce::Justification::centred);
        n.setFont (juce::FontOptions (9.0f, juce::Font::bold));
        n.setColour (juce::Label::textColourId, juce::Colour (0xff00cc66));

        v.setJustificationType (juce::Justification::centred);
        v.setFont (juce::FontOptions (8.0f));
        v.setColour (juce::Label::textColourId, juce::Colour (0xff88ffcc));

        s.onValueChange = [&v, &s]()
        {
            v.setText (juce::String (s.getValue(), 2), juce::dontSendNotification);
        };

        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.getParameterTree(), paramId, s);

        addAndMakeVisible (s);
        addAndMakeVisible (v);
        addAndMakeVisible (n);
    };

    // Mode 0: Surface Waves
    setupRotary (waveDepthSlider, waveDepthValue, waveDepthName, "WAVE DEPTH", "", 0.0f, 1.0f, 0.01f, 0.5f, "waveDepth", waveDepthAttachment);
    setupRotary (swellRateSlider, swellRateValue, swellRateName, "SWELL RATE", " Hz", 0.05f, 2.0f, 0.01f, 0.3f, "swellRate", swellRateAttachment);
    setupRotary (swellDepthSlider, swellDepthValue, swellDepthName, "SWELL DEPTH", "", 0.0f, 1.0f, 0.01f, 0.7f, "swellDepth", swellDepthAttachment);
    setupRotary (surfAmountSlider, surfAmountValue, surfAmountName, "SURF AMOUNT", "", 0.0f, 1.0f, 0.01f, 0.5f, "surfAmount", surfAmountAttachment);
    setupRotary (sprayAmountSlider, sprayAmountValue, sprayAmountName, "SPRAY AMOUNT", "", 0.0f, 1.0f, 0.01f, 0.3f, "sprayAmount", sprayAmountAttachment);
    setupRotary (stereoWidthSlider, stereoWidthValue, stereoWidthName, "STEREO WIDTH", "", 0.0f, 1.0f, 0.01f, 0.8f, "stereoWidth", stereoWidthAttachment);

    // Mode 1: Deep Ocean
    setupRotary (brownMixSlider, brownMixValue, brownMixName, "BROWN MIX", "", 0.0f, 1.0f, 0.01f, 0.7f, "brownMix", brownMixAttachment);
    setupRotary (subFreqSlider, subFreqValue, subFreqName, "SUB FREQ", " Hz", 30.0f, 250.0f, 1.0f, 80.0f, "subFreq", subFreqAttachment);
    setupRotary (subDepthSlider, subDepthValue, subDepthName, "SUB DEPTH", "", 0.0f, 1.0f, 0.01f, 0.5f, "subDepth", subDepthAttachment);
    setupRotary (resonanceQSlider, resonanceQValue, resonanceQName, "RES Q", "", 0.5f, 5.0f, 0.01f, 2.0f, "resonanceQ", resonanceQAttachment);
    setupRotary (phaseDriftSlider, phaseDriftValue, phaseDriftName, "PHASE DRIFT", "", 0.0f, 1.0f, 0.01f, 0.2f, "phaseDrift", phaseDriftAttachment);

    // Mode 2: Underwater
    setupRotary (lpCutoffSlider, lpCutoffValue, lpCutoffName, "LP CUTOFF", " Hz", 180.0f, 550.0f, 1.0f, 350.0f, "lpCutoff", lpCutoffAttachment);
    setupRotary (lpResonanceSlider, lpResonanceValue, lpResonanceName, "LP RES", "", 0.0f, 1.0f, 0.01f, 0.3f, "lpResonance", lpResonanceAttachment);
    setupRotary (allpassDepthSlider, allpassDepthValue, allpassDepthName, "AP DEPTH", "", 0.0f, 1.0f, 0.01f, 0.4f, "allpassDepth", allpassDepthAttachment);
    setupRotary (allpassRateSlider, allpassRateValue, allpassRateName, "AP RATE", " Hz", 0.01f, 1.0f, 0.01f, 0.15f, "allpassRate", allpassRateAttachment);
    setupRotary (bubbleRateSlider, bubbleRateValue, bubbleRateName, "BUBBLE RATE", " Hz", 0.1f, 5.0f, 0.01f, 0.5f, "bubbleRate", bubbleRateAttachment);
    setupRotary (bubbleAmountSlider, bubbleAmountValue, bubbleAmountName, "BUBBLE AMT", "", 0.0f, 1.0f, 0.01f, 0.3f, "bubbleAmount", bubbleAmountAttachment);

    // Rain Modes
    setupRotary (dropletRateSlider, dropletRateValue, dropletRateName, "DROP RATE", "/s", 1.0f, 100.0f, 0.1f, 15.0f, "dropletRate", dropletRateAttachment);
    setupRotary (dropletDensitySlider, dropletDensityValue, dropletDensityName, "DROP DENS", "", 0.0f, 1.0f, 0.01f, 0.5f, "dropletDensity", dropletDensityAttachment);
    setupRotary (dropletFreqSlider, dropletFreqValue, dropletFreqName, "DROP FREQ", " Hz", 500.0f, 8000.0f, 10.0f, 3000.0f, "dropletFreq", dropletFreqAttachment);
    setupRotary (dropletDecaySlider, dropletDecayValue, dropletDecayName, "DROP DECAY", " s", 0.001f, 0.1f, 0.001f, 0.015f, "dropletDecay", dropletDecayAttachment);
    setupRotary (rainBedMixSlider, rainBedMixValue, rainBedMixName, "BED MIX", "", 0.0f, 1.0f, 0.01f, 0.4f, "rainBedMix", rainBedMixAttachment);
    setupRotary (rainBedFreqSlider, rainBedFreqValue, rainBedFreqName, "BED FREQ", " Hz", 200.0f, 5000.0f, 10.0f, 1500.0f, "rainBedFreq", rainBedFreqAttachment);
    setupRotary (rainBedWidthSlider, rainBedWidthValue, rainBedWidthName, "BED WIDTH", "", 0.0f, 1.0f, 0.01f, 0.5f, "rainBedWidth", rainBedWidthAttachment);
    setupRotary (impactMixSlider, impactMixValue, impactMixName, "IMPACT MIX", "", 0.0f, 1.0f, 0.01f, 0.3f, "impactMix", impactMixAttachment);
    setupRotary (windGustRateSlider, windGustRateValue, windGustRateName, "WIND RATE", " Hz", 0.01f, 0.5f, 0.001f, 0.05f, "windGustRate", windGustRateAttachment);
    setupRotary (windGustDepthSlider, windGustDepthValue, windGustDepthName, "WIND DEPTH", "", 0.0f, 1.0f, 0.01f, 0.3f, "windGustDepth", windGustDepthAttachment);

    // Global ADSR (Linear)
    auto setupLinear = [this] (juce::Slider& s, juce::Label& v, juce::Label& n,
                               const juce::String& name, const juce::String& unit,
                               float min, float max, float interval, float def,
                               const juce::String& paramId,
                               std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>& attachment)
    {
        s.setSliderStyle (juce::Slider::LinearHorizontal);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 55, 16);
        s.setRange (min, max, interval);
        s.setDoubleClickReturnValue (true, (min + max) * 0.5f);
        s.setValue (def);
        s.setColour (juce::Slider::trackColourId, juce::Colour (0xff00ff88));
        s.setColour (juce::Slider::backgroundColourId, juce::Colour (0xff0a0f1a));
        s.setColour (juce::Slider::thumbColourId, juce::Colour (0xff00ff88));
        s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colour (0xff004422));
        s.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (0xff0a0f1a));
        s.setColour (juce::Slider::textBoxTextColourId, juce::Colour (0xff88ffcc));

        n.setText (name, juce::dontSendNotification);
        n.setJustificationType (juce::Justification::centred);
        n.setFont (juce::FontOptions (9.0f, juce::Font::bold));
        n.setColour (juce::Label::textColourId, juce::Colour (0xff00cc66));

        v.setJustificationType (juce::Justification::centred);
        v.setFont (juce::FontOptions (8.0f));
        v.setColour (juce::Label::textColourId, juce::Colour (0xff88ffcc));

        s.onValueChange = [&v, &s]()
        {
            v.setText (juce::String (s.getValue(), 2), juce::dontSendNotification);
        };

        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.getParameterTree(), paramId, s);

        addAndMakeVisible (s);
        addAndMakeVisible (v);
        addAndMakeVisible (n);
    };

    setupLinear (attackSlider, attackValue, attackName, "ATTACK", " s", 0.001f, 5.0f, 0.001f, 0.05f, "attack", attackAttachment);
    setupLinear (decaySlider, decayValue, decayName, "DECAY", " s", 0.001f, 5.0f, 0.001f, 0.2f, "decay", decayAttachment);
    setupLinear (sustainSlider, sustainValue, sustainName, "SUSTAIN", "", 0.0f, 1.0f, 0.01f, 0.6f, "sustain", sustainAttachment);
    setupLinear (releaseSlider, releaseValue, releaseName, "RELEASE", " s", 0.001f, 10.0f, 0.001f, 0.5f, "release", releaseAttachment);

    // Space controls
    addAndMakeVisible (spaceSelector);
    spaceSelector.addItem ("None", 1);
    spaceSelector.addItem ("Small Room", 2);
    spaceSelector.addItem ("Medium Room", 3);
    spaceSelector.addItem ("Large Hall", 4);
    spaceSelector.addItem ("Cathedral", 5);
    spaceSelector.addItem ("Cave", 6);
    spaceSelector.addItem ("Abyss", 7);
    spaceSelector.addItem ("Plate", 8);
    spaceSelector.addItem ("Spring", 9);
    spaceSelectorAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (audioProcessor.getParameterTree(), "spaceType", spaceSelector);

    spaceLabel.setText ("SPACE", juce::dontSendNotification);
    spaceLabel.setJustificationType (juce::Justification::centred);
    spaceLabel.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    spaceLabel.setColour (juce::Label::textColourId, juce::Colour (0xff00ff88));
    addAndMakeVisible (spaceLabel);

    addAndMakeVisible (spaceEnabledButton);
    spaceEnabledButton.setButtonText ("SPACE ON");
    spaceEnabledButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff003322));
    spaceEnabledButton.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff00ff88));
    spaceEnabledButton.setClickingTogglesState (true);
    spaceEnabledAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (audioProcessor.getParameterTree(), "spaceEnabled", spaceEnabledButton);

    spaceMixSlider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    spaceMixSlider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 55, 16);
    spaceMixSlider.setRange (0.0f, 1.0f, 0.01f);
    spaceMixSlider.setValue (0.0f);
    spaceMixSlider.setColour (juce::Slider::rotarySliderFillColourId, juce::Colour (0xff00ff88));
    spaceMixSlider.setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xff006644));
    spaceMixSlider.setColour (juce::Slider::thumbColourId, juce::Colour (0xff00ff88));
    spaceMixSlider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colour (0xff004422));
    spaceMixSlider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (0xff0a0f1a));
    spaceMixSlider.setColour (juce::Slider::textBoxTextColourId, juce::Colour (0xff88ffcc));

    spaceMixName.setText ("SPACE MIX", juce::dontSendNotification);
    spaceMixName.setJustificationType (juce::Justification::centred);
    spaceMixName.setFont (juce::FontOptions (9.0f, juce::Font::bold));
    spaceMixName.setColour (juce::Label::textColourId, juce::Colour (0xff00cc66));

    spaceMixValue.setJustificationType (juce::Justification::centred);
    spaceMixValue.setFont (juce::FontOptions (8.0f));
    spaceMixValue.setColour (juce::Label::textColourId, juce::Colour (0xff88ffcc));

    spaceMixSlider.onValueChange = [&]()
    {
        spaceMixValue.setText (juce::String (spaceMixSlider.getValue(), 2), juce::dontSendNotification);
    };

    spaceMixAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.getParameterTree(), "spaceMix", spaceMixSlider);

    addAndMakeVisible (spaceMixSlider);
    addAndMakeVisible (spaceMixName);
    addAndMakeVisible (spaceMixValue);

    // Meters
    addAndMakeVisible (meterL);
    addAndMakeVisible (meterR);

    // Midi Keyboard
    addAndMakeVisible (midiKeyboard);
    midiKeyboard.setAvailableRange (36, 72);
    midiKeyboard.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xff1a1a2e));
    midiKeyboard.setColour (juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour (0xff0a0f1a));
    midiKeyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, juce::Colour (0xff00ff88));
    midiKeyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, juce::Colour (0xff00aa66));
    midiKeyboard.setColour (juce::MidiKeyboardComponent::textLabelColourId, juce::Colour (0xff88ffcc));

    startTimerHz (30);
}

OceanNoiseGeneratorAudioProcessorEditor::~OceanNoiseGeneratorAudioProcessorEditor() {}

void OceanNoiseGeneratorAudioProcessorEditor::paint (juce::Graphics& g)
{
    // Dark ocean background
    g.fillAll (juce::Colour (0xff080c14));

    juce::ColourGradient grad (juce::Colour (0xff0a0f1a), 0, 0,
                               juce::Colour (0xff050810), 0, getHeight(), false);
    g.setGradientFill (grad);
    g.fillAll();

    // Title bar
    g.setColour (juce::Colour (0xff0a0f1a));
    g.fillRect (0, 0, getWidth(), 48);

    // Title
    g.setColour (juce::Colour (0xff00ff88));
    g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    g.drawText ("OCEAN NOISE GENERATOR", 14, 8, 300, 32, juce::Justification::centredLeft);

    // Mode indicator
    g.setColour (juce::Colour (0xff00ff88));
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    juce::String modeNames[] = { "SURFACE WAVES", "DEEP OCEAN", "UNDERWATER", "LIGHT DRIZZLE", "STEADY RAIN", "HEAVY DOWNPOUR" };
    int modeIdx = audioProcessor.getParameterTree().getRawParameterValue ("mode")->load();
    g.drawText (modeNames[juce::jlimit (0, 5, modeIdx)], getWidth() / 2 - 100, 8, 200, 32, juce::Justification::centred);

    // Section headers
    g.setColour (juce::Colour (0xff0a0f1a).withAlpha (0.6f));
    
    // Left column
    int leftColX = 14;
    g.fillRect (leftColX, 58, 480, 24); // Engine
    g.fillRect (leftColX, 260, 480, 24); // Rain
    g.fillRect (leftColX, 430, 480, 24); // Master
    
    // Right column
    g.fillRect (510, 58, 480, 24); // Space
    g.fillRect (510, 260, 480, 24); // Effects
    g.fillRect (510, 430, 480, 24); // Limiter/Master

    g.setColour (juce::Colour (0xff00cc66));
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText ("ENGINE", 24, 58, 200, 24, juce::Justification::centredLeft);
    g.drawText ("RAIN", 24, 260, 200, 24, juce::Justification::centredLeft);
    g.drawText ("ADSR", 24, 430, 200, 24, juce::Justification::centredLeft);
    g.drawText ("SPACE", 520, 58, 200, 24, juce::Justification::centredLeft);
    g.drawText ("EFFECTS", 520, 260, 200, 24, juce::Justification::centredLeft);
    g.drawText ("LIMITER / MASTER", 520, 430, 250, 24, juce::Justification::centredLeft);
}

void OceanNoiseGeneratorAudioProcessorEditor::resized()
{
    auto bounds = getLocalBounds().reduced (8);

    // ---- Top bar (48px) ----
    auto topBar = bounds.removeFromTop (48);

    // Title on left
    topBar.removeFromLeft (200);
    topBar.removeFromLeft (10);

    // Mode selector + dropdown in center-left
    auto modeControlArea = topBar.removeFromLeft (220);
    modeSelector.setBounds (modeControlArea.removeFromLeft (150).withY (10).withHeight (28));
    modeLabel.setBounds (modeControlArea.withY (10).withHeight (28));

    topBar.removeFromLeft (10);

    // Drone/Hold toggle in center-right
    auto droneControlArea = topBar.removeFromLeft (150);
    droneButton.setBounds (droneControlArea.withY (8).withHeight (32));

    topBar.removeFromLeft (10);

    // Waveform visualizer on right
    waveformVisualizer.setBounds (topBar.withY (7).withHeight (34));

    // ---- Main Content ----
    bounds.removeFromTop (4); // gap

    const int colGap = 16;
    const int totalW = bounds.getWidth();
    const int leftColW = (totalW - colGap) / 2;
    const int rightColW = totalW - leftColW - colGap;

    auto leftCol = bounds.removeFromLeft (leftColW);
    bounds.removeFromLeft (colGap);
    auto rightCol = bounds;

    // ========== LEFT COLUMN ==========
    // ENGINE (6 knobs in 2 rows of 3)
    {
        auto col = leftCol.removeFromTop (150);
        auto section = col.removeFromTop (26); // section header space
        col.removeFromTop (2); // gap

        const int knobD = 70;
        const int knobH = 105;
        const int labelH = 14;
        const int valH = 12;
        const int gapX = 10;

        // Row 1
        auto r1 = col.removeFromTop (knobH);
        waveDepthName.setBounds   (r1.removeFromLeft (knobD).removeFromTop (10));
        waveDepthSlider.setBounds (r1.removeFromLeft (knobD).removeFromTop (0));
        waveDepthValue.setBounds  (r1.removeFromLeft (knobD).removeFromTop (0));

        // Row 2
        auto r2 = section.removeFromTop (knobH);
        surfAmountName.setBounds  (r2.removeFromLeft (knobD).removeFromTop (10));
        surfAmountSlider.setBounds(r2.removeFromLeft (knobD).removeFromTop (0));
        surfAmountValue.setBounds (r2.removeFromLeft (knobD).removeFromTop (0));

        sprayAmountName.setBounds (r2.removeFromLeft (knobD + gapX).removeFromTop (10));
        sprayAmountSlider.setBounds(r2.removeFromLeft (knobD + gapX).removeFromTop (0));
        sprayAmountValue.setBounds (r2.removeFromLeft (knobD + gapX).removeFromTop (0));

        stereoWidthName.setBounds (r2.removeFromLeft (knobD + gapX).removeFromTop (10));
        stereoWidthSlider.setBounds(r2.removeFromLeft (knobD + gapX).removeFromTop (0));
        stereoWidthValue.setBounds(r2.removeFromLeft (knobD + gapX).removeFromTop (0));

        // Labels under knobs
        auto lblCol = leftCol.removeFromTop (labelH + valH + 6);
        waveDepthName.setBounds (lblCol.removeFromLeft (knobD));
        swellRateName.setBounds (lblCol.removeFromLeft (knobD + gapX));
        swellDepthName.setBounds (lblCol.removeFromLeft (knobD + gapX));
        waveDepthValue.setBounds (lblCol.removeFromLeft (knobD));
        swellRateValue.setBounds (lblCol.removeFromLeft (knobD + gapX));
        swellDepthValue.setBounds (lblCol.removeFromLeft (knobD + gapX));

        // Labels row 2
        auto lblCol2 = leftCol.removeFromTop (labelH + valH);
        surfAmountName.setBounds (lblCol2.removeFromLeft (knobD));
        sprayAmountName.setBounds (lblCol2.removeFromLeft (knobD + gapX));
        stereoWidthName.setBounds (lblCol2.removeFromLeft (knobD + gapX));
        surfAmountValue.setBounds (lblCol2.removeFromLeft (knobD));
        sprayAmountValue.setBounds (lblCol2.removeFromLeft (knobD + gapX));
        stereoWidthValue.setBounds (lblCol2.removeFromLeft (knobD + gapX));
    }

    leftCol.removeFromTop (12); // gap

    // RAIN (10 knobs in 2 rows of 5)
    {
        auto section = leftCol.removeFromTop (170);
        section.removeFromTop (20); // section header space
        section.removeFromTop (4);

        const int knobD = 42;      // knob diameter
        const int knobColH = knobD + 24;
        const int gapX = 6;

        // Row 1
        auto r1 = section.removeFromTop (knobColH);
        dropletRateName.setBounds   (r1.removeFromLeft (knobD).removeFromTop (10));
        dropletRateSlider.setBounds   (r1.removeFromLeft (knobD).removeFromTop (0));
        dropletRateValue.setBounds   (r1.removeFromLeft (knobD).removeFromTop (0));

        dropletDensityName.setBounds(r1.removeFromLeft (knobD + gapX).removeFromTop (10));
        dropletDensitySlider.setBounds(r1.removeFromLeft (knobD + gapX).removeFromTop (0));
        dropletDensityValue.setBounds(r1.removeFromLeft (knobD + gapX).removeFromTop (0));

        dropletFreqName.setBounds   (r1.removeFromLeft (knobD + gapX).removeFromTop (10));
        dropletFreqSlider.setBounds   (r1.removeFromLeft (knobD + gapX).removeFromTop (0));
        dropletFreqValue.setBounds   (r1.removeFromLeft (knobD + gapX).removeFromTop (0));

        dropletDecayName.setBounds  (r1.removeFromLeft (knobD + gapX).removeFromTop (10));
        dropletDecaySlider.setBounds  (r1.removeFromLeft (knobD + gapX).removeFromTop (0));
        dropletDecayValue.setBounds  (r1.removeFromLeft (knobD + gapX).removeFromTop (0));

        rainBedMixName.setBounds    (r1.removeFromLeft (knobD + gapX).removeFromTop (10));
        rainBedMixSlider.setBounds    (r1.removeFromLeft (knobD + gapX).removeFromTop (0));
        rainBedMixValue.setBounds    (r1.removeFromLeft (knobD + gapX).removeFromTop (0));

        // Row 2
        auto r2 = section.removeFromTop (knobColH);
        rainBedFreqName.setBounds   (r2.removeFromLeft (knobD).removeFromTop (10));
        rainBedFreqSlider.setBounds   (r2.removeFromLeft (knobD).removeFromTop (0));
        rainBedFreqValue.setBounds   (r2.removeFromLeft (knobD).removeFromTop (0));

        rainBedWidthName.setBounds  (r2.removeFromLeft (knobD + gapX).removeFromTop (10));
        rainBedWidthSlider.setBounds  (r2.removeFromLeft (knobD + gapX).removeFromTop (0));
        rainBedWidthValue.setBounds  (r2.removeFromLeft (knobD + gapX).removeFromTop (0));

        impactMixName.setBounds     (r2.removeFromLeft (knobD + gapX).removeFromTop (10));
        impactMixSlider.setBounds     (r2.removeFromLeft (knobD + gapX).removeFromTop (0));
        impactMixValue.setBounds     (r2.removeFromLeft (knobD + gapX).removeFromTop (0));

        windGustRateName.setBounds  (r2.removeFromLeft (knobD + gapX).removeFromTop (10));
        windGustRateSlider.setBounds  (r2.removeFromLeft (knobD + gapX).removeFromTop (0));
        windGustRateValue.setBounds  (r2.removeFromLeft (knobD + gapX).removeFromTop (0));

        windGustDepthName.setBounds (r2.removeFromLeft (knobD + gapX).removeFromTop (10));
        windGustDepthSlider.setBounds (r2.removeFromLeft (knobD + gapX).removeFromTop (0));
        windGustDepthValue.setBounds (r2.removeFromLeft (knobD + gapX).removeFromTop (0));

        // Labels
        auto lblCol = leftCol.removeFromTop (14 + 12 + 6);
        dropletRateName.setBounds   (lblCol.removeFromLeft (knobD));
        dropletDensityName.setBounds(lblCol.removeFromLeft (knobD + gapX));
        dropletFreqName.setBounds   (lblCol.removeFromLeft (knobD + gapX));
        dropletDecayName.setBounds  (lblCol.removeFromLeft (knobD + gapX));
        rainBedMixName.setBounds    (lblCol.removeFromLeft (knobD + gapX));
        dropletRateValue.setBounds   (lblCol.removeFromLeft (knobD));
        dropletDensityValue.setBounds(lblCol.removeFromLeft (knobD + gapX));
        dropletFreqValue.setBounds   (lblCol.removeFromLeft (knobD + gapX));
        dropletDecayValue.setBounds  (lblCol.removeFromLeft (knobD + gapX));
        rainBedMixValue.setBounds    (lblCol.removeFromLeft (knobD + gapX));

        auto lblCol2 = leftCol.removeFromTop (14 + 12);
        rainBedFreqName.setBounds   (lblCol2.removeFromLeft (knobD));
        rainBedWidthName.setBounds  (lblCol2.removeFromLeft (knobD + gapX));
        impactMixName.setBounds     (lblCol2.removeFromLeft (knobD + gapX));
        windGustRateName.setBounds  (lblCol2.removeFromLeft (knobD + gapX));
        windGustDepthName.setBounds (lblCol2.removeFromLeft (knobD + gapX));
        rainBedFreqValue.setBounds   (lblCol2.removeFromLeft (knobD));
        rainBedWidthValue.setBounds  (lblCol2.removeFromLeft (knobD + gapX));
        impactMixValue.setBounds     (lblCol2.removeFromLeft (knobD + gapX));
        windGustRateValue.setBounds  (lblCol2.removeFromLeft (knobD + gapX));
        windGustDepthValue.setBounds (lblCol2.removeFromLeft (knobD + gapX));
    }

    leftCol.removeFromTop (12); // gap

    // ADSR (4 linear sliders)
    {
        auto section = leftCol.removeFromTop (90);
        section.removeFromTop (20); // section header
        section.removeFromTop (2);

        const int sliderW = (section.getWidth() - 3 * 8) / 4;
        const int sliderH = 40;

        auto row = section.removeFromTop (sliderH);
        attackName.setBounds  (row.removeFromLeft (sliderW).removeFromTop (10));
        attackSlider.setBounds  (row.removeFromLeft (sliderW).removeFromTop (0));
        attackValue.setBounds  (row.removeFromLeft (sliderW).removeFromTop (0));

        decayName.setBounds   (row.removeFromLeft (sliderW + 8).removeFromTop (10));
        decaySlider.setBounds   (row.removeFromLeft (sliderW + 8).removeFromTop (0));
        decayValue.setBounds   (row.removeFromLeft (sliderW + 8).removeFromTop (0));

        sustainName.setBounds (row.removeFromLeft (sliderW + 8).removeFromTop (10));
        sustainSlider.setBounds (row.removeFromLeft (sliderW + 8).removeFromTop (0));
        sustainValue.setBounds (row.removeFromLeft (sliderW + 8).removeFromTop (0));

        releaseName.setBounds (row.removeFromLeft (sliderW + 8).removeFromTop (10));
        releaseSlider.setBounds (row.removeFromLeft (sliderW + 8).removeFromTop (0));
        releaseValue.setBounds (row.removeFromLeft (sliderW + 8).removeFromTop (0));
    }

    // ========== RIGHT COLUMN ==========
    {
        auto col = rightCol;

        // SPACE section
        col.removeFromTop (26); // section header
        col.removeFromTop (2);

        spaceSelector.setBounds (col.removeFromTop (28).reduced (0, 2));
        spaceLabel.setBounds (col.removeFromTop (16).reduced (0, 2));
        spaceEnabledButton.setBounds (col.removeFromTop (32).reduced (0, 2));
        // Space Mix slider knob column
        {
            auto mixCol = col.removeFromTop (64);
            spaceMixName.setBounds (mixCol.removeFromLeft (50).removeFromTop (10));
            spaceMixSlider.setBounds (mixCol.removeFromLeft (50).removeFromTop (0));
            spaceMixValue.setBounds (mixCol.removeFromLeft (50).removeFromTop (0));
        }

        col.removeFromTop (12); // gap

        // EFFECTS placeholder
        col.removeFromTop (100);
    }

    // ---- KEYBOARD ----
    auto keyboardArea = bounds.removeFromBottom (130).reduced (8);
    midiKeyboard.setBounds (keyboardArea);

    // ---- METERS ----
    auto meterArea = bounds.removeFromBottom (30).removeFromRight (120).reduced (5);
    meterL.setBounds (meterArea.removeFromLeft (50));
    meterR.setBounds (meterArea.removeFromLeft (50));
}

void OceanNoiseGeneratorAudioProcessorEditor::timerCallback()
{
    float peak = audioProcessor.getPeakLevel();
    meterL.setLevel (peak);
    meterR.setLevel (peak);

    float peakDb = audioProcessor.getPeakLevelDb();
    if (peakDb <= -100.0f)
        peakDb = -100.0f;

    waveformVisualizer.setBuffer (audioProcessor.scopeBuffer, 
                                   audioProcessor.scopeWritePos.load(),
                                   audioProcessor.getActiveVoiceCount(),
                                   peakDb);
}