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
    s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    s.setRange (min, max, interval);
    s.setDoubleClickReturnValue (true, (min + max) * 0.5f);
    s.setValue (def);
    s.setColour (juce::Slider::rotarySliderFillColourId, juce::Colour (0xff00ff88));
    s.setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xff006644));
    s.setColour (juce::Slider::thumbColourId, juce::Colour (0xff00ff88));

    n.setText (name, juce::dontSendNotification);
    n.setJustificationType (juce::Justification::centred);
    n.setFont (juce::Font (9.0f, juce::Font::bold));
    n.setColour (juce::Label::textColourId, juce::Colour (0xff00cc66));

    v.setJustificationType (juce::Justification::centred);
    v.setFont (juce::Font (8.0f));
    v.setColour (juce::Label::textColourId, juce::Colour (0xff88ffcc));

    s.onValueChange = [&v, &s, unit]()
    {
        v.setText (juce::String (s.getValue(), 2) + unit, juce::dontSendNotification);
    };

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, paramId, s);
}

static void setupLinear (juce::Slider& s, juce::Label& v, juce::Label& n,
                         const juce::String& name, const juce::String& unit,
                         float min, float max, float interval, float def,
                         juce::AudioProcessorValueTreeState& apvts,
                         const juce::String& paramId,
                         std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>& attachment)
{
    s.setSliderStyle (juce::Slider::LinearHorizontal);
    s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    s.setRange (min, max, interval);
    s.setDoubleClickReturnValue (true, (min + max) * 0.5f);
    s.setValue (def);
    s.setColour (juce::Slider::trackColourId, juce::Colour (0xff00ff88));
    s.setColour (juce::Slider::backgroundColourId, juce::Colour (0xff0a0f1a));
    s.setColour (juce::Slider::thumbColourId, juce::Colour (0xff00ff88));

    n.setText (name, juce::dontSendNotification);
    n.setJustificationType (juce::Justification::centred);
    n.setFont (juce::Font (9.0f, juce::Font::bold));
    n.setColour (juce::Label::textColourId, juce::Colour (0xff00cc66));

    v.setJustificationType (juce::Justification::centred);
    v.setFont (juce::Font (8.0f));
    v.setColour (juce::Label::textColourId, juce::Colour (0xff88ffcc));

    s.onValueChange = [&v, &s, unit]()
    {
        v.setText (juce::String (s.getValue(), 2) + unit, juce::dontSendNotification);
    };

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, paramId, s);
}

//==============================================================================
VocAbysAudioProcessorEditor::VocAbysAudioProcessorEditor (VocAbysAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    setSize (1200, 850);
    setResizable (true, true);
    setResizeLimits (1100, 800, 1600, 1000);

    auto& apvts = audioProcessor.getParameterTree();

    // ---- Top Bar Components ----
    modeSelector = std::make_unique<juce::ComboBox>();
    modeLabel = std::make_unique<juce::Label>();
    droneButton = std::make_unique<juce::ToggleButton>();
    playButton = std::make_unique<juce::ToggleButton>();
    resetButton = std::make_unique<juce::TextButton>();
    waveformVisualizer = std::make_unique<WaveformVisualizerComponent>();
    dropZone = std::make_unique<DragDropZone> (audioProcessor);

    // ---- Main Rotaries (Left Column) ----
    // Engine (Mode 0: Abyssal Waves) - 6 knobs
    waveDepthSlider = std::make_unique<juce::Slider>();  waveDepthValue = std::make_unique<juce::Label>();  waveDepthName = std::make_unique<juce::Label>();
    swellRateSlider = std::make_unique<juce::Slider>();  swellRateValue = std::make_unique<juce::Label>();  swellRateName = std::make_unique<juce::Label>();
    swellDepthSlider = std::make_unique<juce::Slider>(); swellDepthValue = std::make_unique<juce::Label>(); swellDepthName = std::make_unique<juce::Label>();
    surfAmountSlider = std::make_unique<juce::Slider>(); surfAmountValue = std::make_unique<juce::Label>(); surfAmountName = std::make_unique<juce::Label>();
    sprayAmountSlider = std::make_unique<juce::Slider>(); sprayAmountValue = std::make_unique<juce::Label>(); sprayAmountName = std::make_unique<juce::Label>();
    stereoWidthSlider = std::make_unique<juce::Slider>(); stereoWidthValue = std::make_unique<juce::Label>(); stereoWidthName = std::make_unique<juce::Label>();

    // Deep Trench (Mode 1) - 5 knobs
    brownMixSlider = std::make_unique<juce::Slider>(); brownMixValue = std::make_unique<juce::Label>(); brownMixName = std::make_unique<juce::Label>();
    subFreqSlider = std::make_unique<juce::Slider>(); subFreqValue = std::make_unique<juce::Label>(); subFreqName = std::make_unique<juce::Label>();
    subDepthSlider = std::make_unique<juce::Slider>(); subDepthValue = std::make_unique<juce::Label>(); subDepthName = std::make_unique<juce::Label>();
    resonanceQSlider = std::make_unique<juce::Slider>(); resonanceQValue = std::make_unique<juce::Label>(); resonanceQName = std::make_unique<juce::Label>();
    phaseDriftSlider = std::make_unique<juce::Slider>(); phaseDriftValue = std::make_unique<juce::Label>(); phaseDriftName = std::make_unique<juce::Label>();

    // Submerged (Mode 2) - 6 knobs
    lpCutoffSlider = std::make_unique<juce::Slider>(); lpCutoffValue = std::make_unique<juce::Label>(); lpCutoffName = std::make_unique<juce::Label>();
    lpResonanceSlider = std::make_unique<juce::Slider>(); lpResonanceValue = std::make_unique<juce::Label>(); lpResonanceName = std::make_unique<juce::Label>();
    allpassDepthSlider = std::make_unique<juce::Slider>(); allpassDepthValue = std::make_unique<juce::Label>(); allpassDepthName = std::make_unique<juce::Label>();
    allpassRateSlider = std::make_unique<juce::Slider>(); allpassRateValue = std::make_unique<juce::Label>(); allpassRateName = std::make_unique<juce::Label>();
    bubbleRateSlider = std::make_unique<juce::Slider>(); bubbleRateValue = std::make_unique<juce::Label>(); bubbleRateName = std::make_unique<juce::Label>();
    bubbleAmountSlider = std::make_unique<juce::Slider>(); bubbleAmountValue = std::make_unique<juce::Label>(); bubbleAmountName = std::make_unique<juce::Label>();

    // Rain - 10 knobs (2 rows of 5)
    dropletRateSlider = std::make_unique<juce::Slider>(); dropletRateValue = std::make_unique<juce::Label>(); dropletRateName = std::make_unique<juce::Label>();
    dropletDensitySlider = std::make_unique<juce::Slider>(); dropletDensityValue = std::make_unique<juce::Label>(); dropletDensityName = std::make_unique<juce::Label>();
    dropletFreqSlider = std::make_unique<juce::Slider>(); dropletFreqValue = std::make_unique<juce::Label>(); dropletFreqName = std::make_unique<juce::Label>();
    dropletDecaySlider = std::make_unique<juce::Slider>(); dropletDecayValue = std::make_unique<juce::Label>(); dropletDecayName = std::make_unique<juce::Label>();
    rainBedMixSlider = std::make_unique<juce::Slider>(); rainBedMixValue = std::make_unique<juce::Label>(); rainBedMixName = std::make_unique<juce::Label>();
    rainBedFreqSlider = std::make_unique<juce::Slider>(); rainBedFreqValue = std::make_unique<juce::Label>(); rainBedFreqName = std::make_unique<juce::Label>();
    rainBedWidthSlider = std::make_unique<juce::Slider>(); rainBedWidthValue = std::make_unique<juce::Label>(); rainBedWidthName = std::make_unique<juce::Label>();
    impactMixSlider = std::make_unique<juce::Slider>(); impactMixValue = std::make_unique<juce::Label>(); impactMixName = std::make_unique<juce::Label>();
    windGustRateSlider = std::make_unique<juce::Slider>(); windGustRateValue = std::make_unique<juce::Label>(); windGustRateName = std::make_unique<juce::Label>();
    windGustDepthSlider = std::make_unique<juce::Slider>(); windGustDepthValue = std::make_unique<juce::Label>(); windGustDepthName = std::make_unique<juce::Label>();

    // Global ADSR (Linear) - 4 sliders
    attackSlider = std::make_unique<juce::Slider>(); attackValue = std::make_unique<juce::Label>(); attackName = std::make_unique<juce::Label>();
    decaySlider = std::make_unique<juce::Slider>(); decayValue = std::make_unique<juce::Label>(); decayName = std::make_unique<juce::Label>();
    sustainSlider = std::make_unique<juce::Slider>(); sustainValue = std::make_unique<juce::Label>(); sustainName = std::make_unique<juce::Label>();
    releaseSlider = std::make_unique<juce::Slider>(); releaseValue = std::make_unique<juce::Label>(); releaseName = std::make_unique<juce::Label>();

    // ---- Right Column Components ----
    // Space
    spaceSelector = std::make_unique<juce::ComboBox>();
    spaceLabel = std::make_unique<juce::Label>();
    spaceEnabledButton = std::make_unique<juce::ToggleButton>();
    spaceMixSlider = std::make_unique<juce::Slider>(); spaceMixValue = std::make_unique<juce::Label>(); spaceMixName = std::make_unique<juce::Label>();

    // Effects
    delayEnabledButton = std::make_unique<juce::ToggleButton>();
    delayMixSlider = std::make_unique<juce::Slider>(); delayMixValue = std::make_unique<juce::Label>(); delayMixName = std::make_unique<juce::Label>();
    delayTimeSlider = std::make_unique<juce::Slider>(); delayTimeValue = std::make_unique<juce::Label>(); delayTimeName = std::make_unique<juce::Label>();
    delayFeedbackSlider = std::make_unique<juce::Slider>(); delayFeedbackValue = std::make_unique<juce::Label>(); delayFeedbackName = std::make_unique<juce::Label>();

    distortionEnabledButton = std::make_unique<juce::ToggleButton>();
    distortionMixSlider = std::make_unique<juce::Slider>(); distortionMixValue = std::make_unique<juce::Label>(); distortionMixName = std::make_unique<juce::Label>();
    distortionDriveSlider = std::make_unique<juce::Slider>(); distortionDriveValue = std::make_unique<juce::Label>(); distortionDriveName = std::make_unique<juce::Label>();
    distortionToneSlider = std::make_unique<juce::Slider>(); distortionToneValue = std::make_unique<juce::Label>(); distortionToneName = std::make_unique<juce::Label>();

    chorusEnabledButton = std::make_unique<juce::ToggleButton>();
    chorusMixSlider = std::make_unique<juce::Slider>(); chorusMixValue = std::make_unique<juce::Label>(); chorusMixName = std::make_unique<juce::Label>();
    chorusRateSlider = std::make_unique<juce::Slider>(); chorusRateValue = std::make_unique<juce::Label>(); chorusRateName = std::make_unique<juce::Label>();
    chorusDepthSlider = std::make_unique<juce::Slider>(); chorusDepthValue = std::make_unique<juce::Label>(); chorusDepthName = std::make_unique<juce::Label>();

    // Limiter / Master
    limiterEnabledButton = std::make_unique<juce::ToggleButton>();
    limiterCeilingSlider = std::make_unique<juce::Slider>(); limiterCeilingValue = std::make_unique<juce::Label>(); limiterCeilingName = std::make_unique<juce::Label>();
    masterVolumeSlider = std::make_unique<juce::Slider>(); masterVolumeValue = std::make_unique<juce::Label>(); masterVolumeName = std::make_unique<juce::Label>();

    // Sample Player
    sampleLoopButton = std::make_unique<juce::ToggleButton>();
    sampleGainSlider = std::make_unique<juce::Slider>(); sampleGainValue = std::make_unique<juce::Label>(); sampleGainName = std::make_unique<juce::Label>();
    sampleInfoLabel = std::make_unique<juce::Label>();

    // Meters
    meterL = std::make_unique<LevelMeterComponent>();
    meterR = std::make_unique<LevelMeterComponent>();
    midiKeyboard = std::make_unique<juce::MidiKeyboardComponent> (audioProcessor.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard);

    // ---- Setup Components ----
    // Top Bar
    addAndMakeVisible (modeSelector.get());
    modeSelector->addItem ("Abyssal Waves", 1);
    modeSelector->addItem ("Deep Trench", 2);
    modeSelector->addItem ("Submerged", 3);
    modeSelector->addItem ("Light Mist", 4);
    modeSelector->addItem ("Steady Rain", 5);
    modeSelector->addItem ("Storm Surge", 6);
    modeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, "mode", *modeSelector);

    modeLabel->setText ("MODE", juce::dontSendNotification);
    modeLabel->setJustificationType (juce::Justification::centred);
    modeLabel->setFont (juce::Font (11.0f, juce::Font::bold));
    modeLabel->setColour (juce::Label::textColourId, juce::Colour (0xff00ff88));
    addAndMakeVisible (modeLabel.get());

    addAndMakeVisible (droneButton.get());
    droneButton->setButtonText ("DRONE / HOLD");
    droneButton->setColour (juce::TextButton::buttonColourId, juce::Colour (0xff003322));
    droneButton->setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff00ff88));
    droneButton->setColour (juce::TextButton::textColourOffId, juce::Colour (0xff88ffcc));
    droneButton->setColour (juce::TextButton::textColourOnId, juce::Colour (0xff001100));
    droneButton->setClickingTogglesState (true);
    droneAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, "droneMode", *droneButton);

    addAndMakeVisible (playButton.get());
    playButton->setButtonText ("PLAY");
    playButton->setColour (juce::TextButton::buttonColourId, juce::Colour (0xff003322));
    playButton->setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff00ff88));
    playButton->setClickingTogglesState (true);

    addAndMakeVisible (resetButton.get());
    resetButton->setButtonText ("RESET");
    resetButton->setColour (juce::TextButton::buttonColourId, juce::Colour (0xff332200));
    resetButton->setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffff8800));
    resetButton->onClick = [this] { audioProcessor.resetToDefaults(); };

    addAndMakeVisible (waveformVisualizer.get());
    addAndMakeVisible (dropZone.get());

    // Setup all rotaries using helper lambdas
    auto setupRotary = [this, &apvts] (juce::Slider& s, juce::Label& v, juce::Label& n,
                                        const juce::String& name, const juce::String& unit,
                                        float min, float max, float interval, float def,
                                        const juce::String& paramId,
                                        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>& attachment)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setRange (min, max, interval);
        s.setDoubleClickReturnValue (true, (min + max) * 0.5f);
        s.setValue (def);
        s.setColour (juce::Slider::rotarySliderFillColourId, juce::Colour (0xff00ff88));
        s.setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xff006644));
        s.setColour (juce::Slider::thumbColourId, juce::Colour (0xff00ff88));

        n.setText (name, juce::dontSendNotification);
        n.setJustificationType (juce::Justification::centred);
        n.setFont (juce::Font (9.0f, juce::Font::bold));
        n.setColour (juce::Label::textColourId, juce::Colour (0xff00cc66));

        v.setJustificationType (juce::Justification::centred);
        v.setFont (juce::Font (8.0f));
        v.setColour (juce::Label::textColourId, juce::Colour (0xff88ffcc));

        s.onValueChange = [&v, &s, unit]()
        {
            v.setText (juce::String (s.getValue(), 2) + unit, juce::dontSendNotification);
        };

        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, paramId, s);

        addAndMakeVisible (&s);
        addAndMakeVisible (&v);
        addAndMakeVisible (&n);
    };

    auto setupLinear = [this, &apvts] (juce::Slider& s, juce::Label& v, juce::Label& n,
                                        const juce::String& name, const juce::String& unit,
                                        float min, float max, float interval, float def,
                                        const juce::String& paramId,
                                        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>& attachment)
    {
        s.setSliderStyle (juce::Slider::LinearHorizontal);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setRange (min, max, interval);
        s.setDoubleClickReturnValue (true, (min + max) * 0.5f);
        s.setValue (def);
        s.setColour (juce::Slider::trackColourId, juce::Colour (0xff00ff88));
        s.setColour (juce::Slider::backgroundColourId, juce::Colour (0xff0a0f1a));
        s.setColour (juce::Slider::thumbColourId, juce::Colour (0xff00ff88));

        n.setText (name, juce::dontSendNotification);
        n.setJustificationType (juce::Justification::centred);
        n.setFont (juce::Font (9.0f, juce::Font::bold));
        n.setColour (juce::Label::textColourId, juce::Colour (0xff00cc66));

        v.setJustificationType (juce::Justification::centred);
        v.setFont (juce::Font (8.0f));
        v.setColour (juce::Label::textColourId, juce::Colour (0xff88ffcc));

        s.onValueChange = [&v, &s, unit]()
        {
            v.setText (juce::String (s.getValue(), 2) + unit, juce::dontSendNotification);
        };

        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, paramId, s);

        addAndMakeVisible (&s);
        addAndMakeVisible (&v);
        addAndMakeVisible (&n);
    };

    // ---- Engine (Abyssal Waves) ----
    setupRotary (*waveDepthSlider, *waveDepthValue, *waveDepthName, "WAVE DEPTH", "", 0.0f, 1.0f, 0.01f, 0.5f, "waveDepth", waveDepthAttachment);
    setupRotary (*swellRateSlider, *swellRateValue, *swellRateName, "SWELL RATE", " Hz", 0.05f, 2.0f, 0.01f, 0.3f, "swellRate", swellRateAttachment);
    setupRotary (*swellDepthSlider, *swellDepthValue, *swellDepthName, "SWELL DEPTH", "", 0.0f, 1.0f, 0.01f, 0.7f, "swellDepth", swellDepthAttachment);
    setupRotary (*surfAmountSlider, *surfAmountValue, *surfAmountName, "SURF AMOUNT", "", 0.0f, 1.0f, 0.01f, 0.5f, "surfAmount", surfAmountAttachment);
    setupRotary (*sprayAmountSlider, *sprayAmountValue, *sprayAmountName, "SPRAY AMOUNT", "", 0.0f, 1.0f, 0.01f, 0.3f, "sprayAmount", sprayAmountAttachment);
    setupRotary (*stereoWidthSlider, *stereoWidthValue, *stereoWidthName, "STEREO WIDTH", "", 0.0f, 1.0f, 0.01f, 0.8f, "stereoWidth", stereoWidthAttachment);

    // ---- Deep Trench ----
    setupRotary (*brownMixSlider, *brownMixValue, *brownMixName, "BROWN MIX", "", 0.0f, 1.0f, 0.01f, 0.7f, "brownMix", brownMixAttachment);
    setupRotary (*subFreqSlider, *subFreqValue, *subFreqName, "SUB FREQ", " Hz", 30.0f, 250.0f, 1.0f, 80.0f, "subFreq", subFreqAttachment);
    setupRotary (*subDepthSlider, *subDepthValue, *subDepthName, "SUB DEPTH", "", 0.0f, 1.0f, 0.01f, 0.5f, "subDepth", subDepthAttachment);
    setupRotary (*resonanceQSlider, *resonanceQValue, *resonanceQName, "RES Q", "", 0.5f, 5.0f, 0.01f, 2.0f, "resonanceQ", resonanceQAttachment);
    setupRotary (*phaseDriftSlider, *phaseDriftValue, *phaseDriftName, "PHASE DRIFT", "", 0.0f, 1.0f, 0.01f, 0.2f, "phaseDrift", phaseDriftAttachment);

    // ---- Submerged ----
    setupRotary (*lpCutoffSlider, *lpCutoffValue, *lpCutoffName, "LP CUTOFF", " Hz", 180.0f, 550.0f, 1.0f, 350.0f, "lpCutoff", lpCutoffAttachment);
    setupRotary (*lpResonanceSlider, *lpResonanceValue, *lpResonanceName, "LP RES", "", 0.0f, 1.0f, 0.01f, 0.3f, "lpResonance", lpResonanceAttachment);
    setupRotary (*allpassDepthSlider, *allpassDepthValue, *allpassDepthName, "AP DEPTH", "", 0.0f, 1.0f, 0.01f, 0.4f, "allpassDepth", allpassDepthAttachment);
    setupRotary (*allpassRateSlider, *allpassRateValue, *allpassRateName, "AP RATE", " Hz", 0.01f, 1.0f, 0.01f, 0.15f, "allpassRate", allpassRateAttachment);
    setupRotary (*bubbleRateSlider, *bubbleRateValue, *bubbleRateName, "BUBBLE RATE", " Hz", 0.1f, 5.0f, 0.01f, 0.5f, "bubbleRate", bubbleRateAttachment);
    setupRotary (*bubbleAmountSlider, *bubbleAmountValue, *bubbleAmountName, "BUBBLE AMT", "", 0.0f, 1.0f, 0.01f, 0.3f, "bubbleAmount", bubbleAmountAttachment);

    // ---- Rain (2 rows of 5) ----
    setupRotary (*dropletRateSlider, *dropletRateValue, *dropletRateName, "DROP RATE", "/s", 1.0f, 100.0f, 0.1f, 15.0f, "dropletRate", dropletRateAttachment);
    setupRotary (*dropletDensitySlider, *dropletDensityValue, *dropletDensityName, "DROP DENS", "", 0.0f, 1.0f, 0.01f, 0.5f, "dropletDensity", dropletDensityAttachment);
    setupRotary (*dropletFreqSlider, *dropletFreqValue, *dropletFreqName, "DROP FREQ", " Hz", 500.0f, 8000.0f, 10.0f, 3000.0f, "dropletFreq", dropletFreqAttachment);
    setupRotary (*dropletDecaySlider, *dropletDecayValue, *dropletDecayName, "DROP DECAY", " s", 0.001f, 0.1f, 0.001f, 0.015f, "dropletDecay", dropletDecayAttachment);
    setupRotary (*rainBedMixSlider, *rainBedMixValue, *rainBedMixName, "BED MIX", "", 0.0f, 1.0f, 0.01f, 0.4f, "rainBedMix", rainBedMixAttachment);

    setupRotary (*rainBedFreqSlider, *rainBedFreqValue, *rainBedFreqName, "BED FREQ", " Hz", 200.0f, 5000.0f, 10.0f, 1500.0f, "rainBedFreq", rainBedFreqAttachment);
    setupRotary (*rainBedWidthSlider, *rainBedWidthValue, *rainBedWidthName, "BED WIDTH", "", 0.0f, 1.0f, 0.01f, 0.5f, "rainBedWidth", rainBedWidthAttachment);
    setupRotary (*impactMixSlider, *impactMixValue, *impactMixName, "IMPACT MIX", "", 0.0f, 1.0f, 0.01f, 0.3f, "impactMix", impactMixAttachment);
    setupRotary (*windGustRateSlider, *windGustRateValue, *windGustRateName, "WIND RATE", " Hz", 0.01f, 0.5f, 0.001f, 0.05f, "windGustRate", windGustRateAttachment);
    setupRotary (*windGustDepthSlider, *windGustDepthValue, *windGustDepthName, "WIND DEPTH", "", 0.0f, 1.0f, 0.01f, 0.3f, "windGustDepth", windGustDepthAttachment);

    // ---- Global ADSR (Linear) ----
    setupLinear (*attackSlider, *attackValue, *attackName, "ATTACK", " s", 0.001f, 5.0f, 0.001f, 0.05f, "attack", attackAttachment);
    setupLinear (*decaySlider, *decayValue, *decayName, "DECAY", " s", 0.001f, 5.0f, 0.001f, 0.2f, "decay", decayAttachment);
    setupLinear (*sustainSlider, *sustainValue, *sustainName, "SUSTAIN", "", 0.0f, 1.0f, 0.01f, 0.6f, "sustain", sustainAttachment);
    setupLinear (*releaseSlider, *releaseValue, *releaseName, "RELEASE", " s", 0.001f, 10.0f, 0.001f, 0.5f, "release", releaseAttachment);

    // ---- Space ----
    spaceSelector = std::make_unique<juce::ComboBox>();
    spaceSelector->addItem ("None", 1);
    spaceSelector->addItem ("Small Room", 2);
    spaceSelector->addItem ("Medium Room", 3);
    spaceSelector->addItem ("Large Hall", 4);
    spaceSelector->addItem ("Cathedral", 5);
    spaceSelector->addItem ("Cave", 6);
    spaceSelector->addItem ("Abyss", 7);
    spaceSelector->addItem ("Plate", 8);
    spaceSelector->addItem ("Spring", 9);
    spaceSelectorAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, "spaceType", *spaceSelector);

    spaceLabel->setText ("SPACE", juce::dontSendNotification);
    spaceLabel->setJustificationType (juce::Justification::centred);
    spaceLabel->setFont (juce::Font (11.0f, juce::Font::bold));
    spaceLabel->setColour (juce::Label::textColourId, juce::Colour (0xff00ff88));
    addAndMakeVisible (spaceLabel.get());

    setupRotary (*spaceMixSlider, *spaceMixValue, *spaceMixName, "SPACE MIX", "", 0.0f, 1.0f, 0.01f, 0.0f, "spaceMix", spaceMixAttachment);

    spaceEnabledButton = std::make_unique<juce::ToggleButton>();
    spaceEnabledButton->setButtonText ("SPACE ON");
    spaceEnabledButton->setColour (juce::TextButton::buttonColourId, juce::Colour (0xff003322));
    spaceEnabledButton->setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff00ff88));
    spaceEnabledButton->setClickingTogglesState (true);
    spaceEnabledAttachment2 = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, "spaceEnabled", *spaceEnabledButton);
    addAndMakeVisible (spaceEnabledButton.get());

    // ---- Effects ----
    // Delay
    addAndMakeVisible (delayEnabledButton.get());
    delayEnabledButton->setButtonText ("DELAY");
    delayEnabledButton->setColour (juce::TextButton::buttonColourId, juce::Colour (0xff003322));
    delayEnabledButton->setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff00ff88));
    delayEnabledButton->setClickingTogglesState (true);
    delayEnabledAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, "delayEnabled", *delayEnabledButton);

    setupRotary (*delayMixSlider, *delayMixValue, *delayMixName, "DELAY MIX", "", 0.0f, 1.0f, 0.01f, 0.3f, "delayMix", delayMixAttachment);
    setupRotary (*delayTimeSlider, *delayTimeValue, *delayTimeName, "DELAY TIME", "", 0.0f, 1.0f, 0.01f, 0.3f, "delayTime", delayTimeAttachment);
    setupRotary (*delayFeedbackSlider, *delayFeedbackValue, *delayFeedbackName, "FEEDBACK", "", 0.0f, 1.0f, 0.01f, 0.3f, "delayFeedback", delayFeedbackAttachment);

    // Distortion
    addAndMakeVisible (distortionEnabledButton.get());
    distortionEnabledButton->setButtonText ("DISTORTION");
    distortionEnabledButton->setColour (juce::TextButton::buttonColourId, juce::Colour (0xff332200));
    distortionEnabledButton->setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffff8800));
    distortionEnabledButton->setClickingTogglesState (true);
    distortionEnabledAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, "distortionEnabled", *distortionEnabledButton);

    setupRotary (*distortionMixSlider, *distortionMixValue, *distortionMixName, "DIST MIX", "", 0.0f, 1.0f, 0.01f, 0.3f, "distortionMix", distortionMixAttachment);
    setupRotary (*distortionDriveSlider, *distortionDriveValue, *distortionDriveName, "DRIVE", "", 0.0f, 1.0f, 0.01f, 0.3f, "distortionDrive", distortionDriveAttachment);
    setupRotary (*distortionToneSlider, *distortionToneValue, *distortionToneName, "TONE", "", 0.0f, 1.0f, 0.01f, 0.5f, "distortionTone", distortionToneAttachment);

    // Chorus
    addAndMakeVisible (chorusEnabledButton.get());
    chorusEnabledButton->setButtonText ("CHORUS");
    chorusEnabledButton->setColour (juce::TextButton::buttonColourId, juce::Colour (0xff002233));
    chorusEnabledButton->setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff00aaff));
    chorusEnabledButton->setClickingTogglesState (true);
    chorusEnabledAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, "chorusEnabled", *chorusEnabledButton);

    setupRotary (*chorusMixSlider, *chorusMixValue, *chorusMixName, "CHORUS MIX", "", 0.0f, 1.0f, 0.01f, 0.3f, "chorusMix", chorusMixAttachment);
    setupRotary (*chorusRateSlider, *chorusRateValue, *chorusRateName, "CHORUS RATE", "", 0.0f, 1.0f, 0.01f, 0.5f, "chorusRate", chorusRateAttachment);
    setupRotary (*chorusDepthSlider, *chorusDepthValue, *chorusDepthName, "DEPTH", "", 0.0f, 1.0f, 0.01f, 0.5f, "chorusDepth", chorusDepthAttachment);

    // ---- Limiter / Master ----
    addAndMakeVisible (limiterEnabledButton.get());
    limiterEnabledButton->setButtonText ("LIMITER");
    limiterEnabledButton->setColour (juce::TextButton::buttonColourId, juce::Colour (0xff220011));  // Darker base for contrast
    limiterEnabledButton->setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffff33aa));  // Bright pink when on
    limiterEnabledButton->setColour (juce::TextButton::textColourOffId, juce::Colour (0xffff88cc));  // Light text when off
    limiterEnabledButton->setColour (juce::TextButton::textColourOnId, juce::Colour (0xff110000));
    limiterEnabledButton->setClickingTogglesState (true);
    limiterEnabledAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, "limiterEnabled", *limiterEnabledButton);

    setupRotary (*limiterCeilingSlider, *limiterCeilingValue, *limiterCeilingName, "CEILING", " dB", -6.0f, 0.0f, 0.1f, -0.3f, "limiterCeiling", limiterCeilingAttachment);

    setupRotary (*masterVolumeSlider, *masterVolumeValue, *masterVolumeName, "MASTER", "", 0.0f, 1.0f, 0.01f, 1.0f, "masterVolume", masterVolumeAttachment);

    // ---- Sample Player ----
    addAndMakeVisible (sampleLoopButton.get());
    sampleLoopButton->setButtonText ("LOOP");
    sampleLoopButton->setClickingTogglesState (true);
    sampleLoopAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, "sampleLoop", *sampleLoopButton);

    setupRotary (*sampleGainSlider, *sampleGainValue, *sampleGainName, "SAMPLE GAIN", "", 0.0f, 1.0f, 0.01f, 0.5f, "sampleGain", sampleGainAttachment);

    sampleInfoLabel->setText ("NO SAMPLE LOADED", juce::dontSendNotification);
    sampleInfoLabel->setJustificationType (juce::Justification::centred);
    sampleInfoLabel->setFont (juce::Font (10.0f, juce::Font::bold));
    sampleInfoLabel->setColour (juce::Label::textColourId, juce::Colour (0xff88ffcc));
    addAndMakeVisible (sampleInfoLabel.get());

    // Meters
    addAndMakeVisible (meterL.get());
    addAndMakeVisible (meterR.get());

    // Midi Keyboard
    addAndMakeVisible (midiKeyboard.get());
    midiKeyboard->setAvailableRange (36, 72);
    midiKeyboard->setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xff1a1a2e));
    midiKeyboard->setColour (juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour (0xff0a0f1a));
    midiKeyboard->setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, juce::Colour (0xff00ff88));
    midiKeyboard->setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, juce::Colour (0xff00aa66));
    midiKeyboard->setColour (juce::MidiKeyboardComponent::textLabelColourId, juce::Colour (0xff88ffcc));

    // Drag Drop Zone
    addAndMakeVisible (dropZone.get());

    startTimerHz (30);
}

VocAbysAudioProcessorEditor::~VocAbysAudioProcessorEditor() {}

void VocAbysAudioProcessorEditor::paint (juce::Graphics& g)
{
    // Dark abyssal background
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
    g.setFont (juce::Font (16.0f, juce::Font::bold));
    g.drawText ("VOCABYS", 14, 8, 150, 32, juce::Justification::centredLeft);

    // Company badge
    g.setColour (juce::Colour (0xff00cc66));
    g.setFont (juce::Font (10.0f, juce::Font::bold));
    g.drawText ("RUSTOGAUDIO", getWidth() - 160, 8, 150, 32, juce::Justification::centredRight);

    // Mode indicator
    g.setColour (juce::Colour (0xff00ff88));
    g.setFont (juce::Font (11.0f, juce::Font::bold));
    juce::String modeNames[] = { "ABYSSAL WAVES", "DEEP TRENCH", "SUBMERGED", "LIGHT MIST", "STEADY RAIN", "STORM SURGE" };
    int modeIdx = audioProcessor.getParameterTree().getRawParameterValue ("mode")->load();
    g.drawText (modeNames[juce::jlimit (0, 5, modeIdx)], getWidth() / 2 - 100, 8, 200, 32, juce::Justification::centred);

    // Section header backgrounds
    g.setColour (juce::Colour (0xff0a0f1a).withAlpha (0.6f));

    // Left column sections
    int leftColX = 14;
    int leftColW = 540;
    g.fillRect (leftColX, 58, leftColW, 24); // Engine
    g.fillRect (leftColX, 190, leftColW, 24); // Deep Trench
    g.fillRect (leftColX, 322, leftColW, 24); // Submerged
    g.fillRect (leftColX, 454, leftColW, 24); // Rain
    g.fillRect (leftColX, 586, leftColW, 24); // ADSR / Master

    // Right column sections
    int rightColX = 570;
    int rightColW = 565;
    g.fillRect (rightColX, 58, rightColW, 24); // Space
    g.fillRect (rightColX, 190, rightColW, 24); // Effects
    g.fillRect (rightColX, 454, rightColW, 24); // Limiter / Master

    // Section header text
    g.setColour (juce::Colour (0xff00cc66));
    g.setFont (juce::Font (11.0f, juce::Font::bold));
    g.drawText ("ENGINE (ABYSSAL WAVES)", 24, 58, 300, 24, juce::Justification::centredLeft);
    g.drawText ("DEEP TRENCH", 24, 190, 200, 24, juce::Justification::centredLeft);
    g.drawText ("SUBMERGED", 24, 322, 200, 24, juce::Justification::centredLeft);
    g.drawText ("RAIN", 24, 454, 200, 24, juce::Justification::centredLeft);
    g.drawText ("ADSR / MASTER", 24, 586, 250, 24, juce::Justification::centredLeft);
    g.drawText ("SPACE / REVERB", 580, 58, 200, 24, juce::Justification::centredLeft);
    g.drawText ("EFFECTS", 580, 190, 200, 24, juce::Justification::centredLeft);
    g.drawText ("LIMITER / MASTER", 580, 454, 250, 24, juce::Justification::centredLeft);

    // Routing matrix indicator (top-right, clean ASCII)
    g.setColour (juce::Colour (0xff006644));
    g.setFont (juce::Font (9.0f, juce::Font::bold));
    g.drawText ("VOCABYS -- ROUTING MATRIX", getWidth() - 280, 58, 260, 24, juce::Justification::centredRight);
    g.setColour (juce::Colour (0xff004433));
    g.setFont (juce::Font (8.0f));
    g.drawText ("ENGINE -> DEEP -> SUB -> RAIN -> SPACE -> FX -> LIMITER", getWidth() - 520, 80, 500, 16, juce::Justification::centredRight);
}

void VocAbysAudioProcessorEditor::resized()
{
    auto bounds = getLocalBounds();

    // ---- Top Bar (48px) ----
    auto topBar = bounds.removeFromTop (48);

    auto titleArea = topBar.removeFromLeft (160);

    topBar.removeFromLeft (10);
    auto modeArea = topBar.removeFromLeft (200);
    modeSelector->setBounds (modeArea.removeFromLeft (170).withY (10).withHeight (28));
    modeLabel->setBounds (modeArea.withY (10).withHeight (28));

    topBar.removeFromLeft (10);
    auto droneArea = topBar.removeFromLeft (130);
    droneButton->setBounds (droneArea.reduced (4).withY (8).withHeight (32));

    topBar.removeFromLeft (10);
    auto playArea = topBar.removeFromLeft (80);
    playButton->setBounds (playArea.reduced (4).withY (8).withHeight (32));

    topBar.removeFromLeft (10);
    auto resetArea = topBar.removeFromLeft (80);
    resetButton->setBounds (resetArea.reduced (4).withY (8).withHeight (32));

    topBar.removeFromLeft (10);
    auto visualizerArea = topBar.removeFromLeft (250);
    waveformVisualizer->setBounds (visualizerArea.withY (7).withHeight (34));

    // ---- Main Content Area ----
    const int contentY = 48;
    const int bottomReserved = 140; // keyboard + meters
    auto contentArea = juce::Rectangle<int> (14, contentY, getWidth() - 28, getHeight() - contentY - bottomReserved);

    // Split into left/right columns
    const int colGap = 16;
    const int leftColW = 540;
    const int rightColW = 565;

    auto leftCol = contentArea.removeFromLeft (leftColW);
    contentArea.removeFromLeft (colGap);
    auto rightCol = contentArea;

    // Layout constants
    const int sectionHeaderH = 24;
    const int sectionGap = 6;
    const int knobD = 76;        // Knob diameter
    const int knobH = 105;       // Knob height (including value label space)
    const int nameLabelH = 14;   // Name label height
    const int valueLabelH = 14;  // Value label height
    const int rowGap = 8;        // Gap between knob rows
    const int colGap2 = 8;       // Horizontal gap between knobs
    const int startX = 0;

    // ========== LEFT COLUMN ==========
    int yL = 0;

    auto layoutKnobRow = [&] (juce::Rectangle<int>& area, int numKnobs,
                              juce::Slider* sliders[], juce::Label* names[], juce::Label* values[],
                              int yOffset)
    {
        auto rowArea = area.removeFromTop (knobH);
        int totalW = numKnobs * knobD + (numKnobs - 1) * colGap2;
        int xStart = (rowArea.getWidth() - totalW) / 2;
        if (xStart < 0) xStart = 0;

        for (int i = 0; i < numKnobs; ++i)
        {
            int x = xStart + i * (knobD + colGap2);
            // Knob centered in its column
            sliders[i]->setBounds (x, yOffset + 0, knobD, knobD - valueLabelH - 4);
            // Name label above knob
            names[i]->setBounds (x, yOffset + knobD - valueLabelH - 4 - nameLabelH, knobD, nameLabelH);
            // Value label below knob
            values[i]->setBounds (x, yOffset + knobD - valueLabelH, knobD, valueLabelH);
        }
    };

    // ---- ENGINE (6 knobs) ----
    leftCol.removeFromTop (sectionHeaderH);
    yL += sectionHeaderH + sectionGap;

    juce::Slider* engineSliders[6] = { waveDepthSlider.get(), swellRateSlider.get(), swellDepthSlider.get(),
                                        surfAmountSlider.get(), sprayAmountSlider.get(), stereoWidthSlider.get() };
    juce::Label* engineNames[6] = { waveDepthName.get(), swellRateName.get(), swellDepthName.get(),
                                     surfAmountName.get(), sprayAmountName.get(), stereoWidthName.get() };
    juce::Label* engineValues[6] = { waveDepthValue.get(), swellRateValue.get(), swellDepthValue.get(),
                                      surfAmountValue.get(), sprayAmountValue.get(), stereoWidthValue.get() };
    layoutKnobRow (leftCol, 6, engineSliders, engineNames, engineValues, yL);
    yL += knobH + rowGap;
    leftCol.removeFromTop (knobH + rowGap);

    // ---- DEEP TRENCH (5 knobs) ----
    leftCol.removeFromTop (sectionHeaderH);
    yL += sectionHeaderH + sectionGap;

    juce::Slider* deepSliders[5] = { brownMixSlider.get(), subFreqSlider.get(), subDepthSlider.get(),
                                      resonanceQSlider.get(), phaseDriftSlider.get() };
    juce::Label* deepNames[5] = { brownMixName.get(), subFreqName.get(), subDepthName.get(),
                                   resonanceQName.get(), phaseDriftName.get() };
    juce::Label* deepValues[5] = { brownMixValue.get(), subFreqValue.get(), subDepthValue.get(),
                                    resonanceQValue.get(), phaseDriftValue.get() };
    layoutKnobRow (leftCol, 5, deepSliders, deepNames, deepValues, yL);
    yL += knobH + rowGap;
    leftCol.removeFromTop (knobH + rowGap);

    // ---- SUBMERGED (6 knobs) ----
    leftCol.removeFromTop (sectionHeaderH);
    yL += sectionHeaderH + sectionGap;

    juce::Slider* subSliders[6] = { lpCutoffSlider.get(), lpResonanceSlider.get(), allpassDepthSlider.get(),
                                     allpassRateSlider.get(), bubbleRateSlider.get(), bubbleAmountSlider.get() };
    juce::Label* subNames[6] = { lpCutoffName.get(), lpResonanceName.get(), allpassDepthName.get(),
                                  allpassRateName.get(), bubbleRateName.get(), bubbleAmountName.get() };
    juce::Label* subValues[6] = { lpCutoffValue.get(), lpResonanceValue.get(), allpassDepthValue.get(),
                                   allpassRateValue.get(), bubbleRateValue.get(), bubbleAmountValue.get() };
    layoutKnobRow (leftCol, 6, subSliders, subNames, subValues, yL);
    yL += knobH + rowGap;
    leftCol.removeFromTop (knobH + rowGap);

    // ---- RAIN (10 knobs in 2 rows of 5) ----
    leftCol.removeFromTop (sectionHeaderH);
    yL += sectionHeaderH + sectionGap;

    // Row 1
    juce::Slider* rainSliders1[5] = { dropletRateSlider.get(), dropletDensitySlider.get(), dropletFreqSlider.get(),
                                       dropletDecaySlider.get(), rainBedMixSlider.get() };
    juce::Label* rainNames1[5] = { dropletRateName.get(), dropletDensityName.get(), dropletFreqName.get(),
                                    dropletDecayName.get(), rainBedMixName.get() };
    juce::Label* rainValues1[5] = { dropletRateValue.get(), dropletDensityValue.get(), dropletFreqValue.get(),
                                     dropletDecayValue.get(), rainBedMixValue.get() };
    layoutKnobRow (leftCol, 5, rainSliders1, rainNames1, rainValues1, yL);
    yL += knobH + rowGap;
    leftCol.removeFromTop (knobH + rowGap);

    // Row 2
    leftCol.removeFromTop (sectionHeaderH); // Extra small header space
    yL += sectionHeaderH;

    juce::Slider* rainSliders2[5] = { rainBedFreqSlider.get(), rainBedWidthSlider.get(), impactMixSlider.get(),
                                       windGustRateSlider.get(), windGustDepthSlider.get() };
    juce::Label* rainNames2[5] = { rainBedFreqName.get(), rainBedWidthName.get(), impactMixName.get(),
                                    windGustRateName.get(), windGustDepthName.get() };
    juce::Label* rainValues2[5] = { rainBedFreqValue.get(), rainBedWidthValue.get(), impactMixValue.get(),
                                     windGustRateValue.get(), windGustDepthValue.get() };
    layoutKnobRow (leftCol, 5, rainSliders2, rainNames2, rainValues2, yL);
    yL += knobH + rowGap;
    leftCol.removeFromTop (knobH + rowGap);

    // ---- ADSR / MASTER (4 linear sliders) ----
    leftCol.removeFromTop (sectionHeaderH);
    yL += sectionHeaderH + sectionGap;

    const int sliderW = (leftCol.getWidth() - 3 * colGap2) / 4;
    const int sliderH = 90;

    auto adsrRow = leftCol.removeFromTop (sliderH);
    auto adsrLabels = leftCol.removeFromTop (nameLabelH + valueLabelH + 4);

    attackSlider->setBounds (adsrRow.removeFromLeft (sliderW).withY (0));
    decaySlider->setBounds (adsrRow.removeFromLeft (sliderW + colGap2).withY (0));
    sustainSlider->setBounds (adsrRow.removeFromLeft (sliderW + colGap2).withY (0));
    releaseSlider->setBounds (adsrRow.removeFromLeft (sliderW + colGap2).withY (0));

    attackName->setBounds (adsrLabels.removeFromLeft (sliderW));
    decayName->setBounds (adsrLabels.removeFromLeft (sliderW + colGap2));
    sustainName->setBounds (adsrLabels.removeFromLeft (sliderW + colGap2));
    releaseName->setBounds (adsrLabels.removeFromLeft (sliderW + colGap2));

    attackValue->setBounds (adsrLabels.removeFromLeft (sliderW).withY (nameLabelH + 2));
    decayValue->setBounds (adsrLabels.removeFromLeft (sliderW + colGap2).withY (nameLabelH + 2));
    sustainValue->setBounds (adsrLabels.removeFromLeft (sliderW + colGap2).withY (nameLabelH + 2));
    releaseValue->setBounds (adsrLabels.removeFromLeft (sliderW + colGap2).withY (nameLabelH + 2));

    // ========== RIGHT COLUMN ==========
    int ry = 0;
    auto rightColArea = rightCol;

    // ---- SPACE / REVERB ----
    rightColArea.removeFromTop (sectionHeaderH);
    ry += sectionHeaderH + sectionGap;

    // Space selector dropdown
    spaceSelector->setBounds (rightColArea.removeFromTop (28).reduced (0, 2));
    spaceLabel->setBounds (rightColArea.removeFromTop (16).reduced (0, 2));
    spaceEnabledButton->setBounds (rightColArea.removeFromTop (32).reduced (0, 2));

    // Space Mix knob (single, centered)
    {
        auto knobArea = rightColArea.removeFromTop (knobH);
        int x = (knobArea.getWidth() - knobD) / 2;
        spaceMixSlider->setBounds (x, 0, knobD, knobD - valueLabelH - 4);
        spaceMixName->setBounds (x, knobD - valueLabelH - 4 - nameLabelH, knobD, nameLabelH);
        spaceMixValue->setBounds (x, knobD - valueLabelH, knobD, valueLabelH);
    }
    ry += knobH + rowGap;
    rightColArea.removeFromTop (knobH + rowGap);

    // ---- EFFECTS ----
    rightColArea.removeFromTop (sectionHeaderH);
    ry += sectionHeaderH + sectionGap;

    auto effectsArea = rightColArea;

    // Delay section (3 knobs + enable button)
    delayEnabledButton->setBounds (effectsArea.removeFromTop (28).reduced (0, 2));

    {
        auto knobArea = effectsArea.removeFromTop (knobH);
        int totalW = 3 * knobD + 2 * colGap2;
        int xStart = (knobArea.getWidth() - totalW) / 2;
        if (xStart < 0) xStart = 0;

        delayMixSlider->setBounds (xStart + 0 * (knobD + colGap2), 0, knobD, knobD - valueLabelH - 4);
        delayMixName->setBounds (xStart + 0 * (knobD + colGap2), knobD - valueLabelH - 4 - nameLabelH, knobD, nameLabelH);
        delayMixValue->setBounds (xStart + 0 * (knobD + colGap2), knobD - valueLabelH, knobD, valueLabelH);

        delayTimeSlider->setBounds (xStart + 1 * (knobD + colGap2), 0, knobD, knobD - valueLabelH - 4);
        delayTimeName->setBounds (xStart + 1 * (knobD + colGap2), knobD - valueLabelH - 4 - nameLabelH, knobD, nameLabelH);
        delayTimeValue->setBounds (xStart + 1 * (knobD + colGap2), knobD - valueLabelH, knobD, valueLabelH);

        delayFeedbackSlider->setBounds (xStart + 2 * (knobD + colGap2), 0, knobD, knobD - valueLabelH - 4);
        delayFeedbackName->setBounds (xStart + 2 * (knobD + colGap2), knobD - valueLabelH - 4 - nameLabelH, knobD, nameLabelH);
        delayFeedbackValue->setBounds (xStart + 2 * (knobD + colGap2), knobD - valueLabelH, knobD, valueLabelH);
    }
    effectsArea.removeFromTop (knobH + rowGap);

    // Distortion section (3 knobs + enable button)
    distortionEnabledButton->setBounds (effectsArea.removeFromTop (28).reduced (0, 2));

    {
        auto knobArea = effectsArea.removeFromTop (knobH);
        int totalW = 3 * knobD + 2 * colGap2;
        int xStart = (knobArea.getWidth() - totalW) / 2;
        if (xStart < 0) xStart = 0;

        distortionMixSlider->setBounds (xStart + 0 * (knobD + colGap2), 0, knobD, knobD - valueLabelH - 4);
        distortionMixName->setBounds (xStart + 0 * (knobD + colGap2), knobD - valueLabelH - 4 - nameLabelH, knobD, nameLabelH);
        distortionMixValue->setBounds (xStart + 0 * (knobD + colGap2), knobD - valueLabelH, knobD, valueLabelH);

        distortionDriveSlider->setBounds (xStart + 1 * (knobD + colGap2), 0, knobD, knobD - valueLabelH - 4);
        distortionDriveName->setBounds (xStart + 1 * (knobD + colGap2), knobD - valueLabelH - 4 - nameLabelH, knobD, nameLabelH);
        distortionDriveValue->setBounds (xStart + 1 * (knobD + colGap2), knobD - valueLabelH, knobD, valueLabelH);

        distortionToneSlider->setBounds (xStart + 2 * (knobD + colGap2), 0, knobD, knobD - valueLabelH - 4);
        distortionToneName->setBounds (xStart + 2 * (knobD + colGap2), knobD - valueLabelH - 4 - nameLabelH, knobD, nameLabelH);
        distortionToneValue->setBounds (xStart + 2 * (knobD + colGap2), knobD - valueLabelH, knobD, valueLabelH);
    }
    effectsArea.removeFromTop (knobH + rowGap);

    // Chorus section (3 knobs + enable button)
    chorusEnabledButton->setBounds (effectsArea.removeFromTop (28).reduced (0, 2));

    {
        auto knobArea = effectsArea.removeFromTop (knobH);
        int totalW = 3 * knobD + 2 * colGap2;
        int xStart = (knobArea.getWidth() - totalW) / 2;
        if (xStart < 0) xStart = 0;

        chorusMixSlider->setBounds (xStart + 0 * (knobD + colGap2), 0, knobD, knobD - valueLabelH - 4);
        chorusMixName->setBounds (xStart + 0 * (knobD + colGap2), knobD - valueLabelH - 4 - nameLabelH, knobD, nameLabelH);
        chorusMixValue->setBounds (xStart + 0 * (knobD + colGap2), knobD - valueLabelH, knobD, valueLabelH);

        chorusRateSlider->setBounds (xStart + 1 * (knobD + colGap2), 0, knobD, knobD - valueLabelH - 4);
        chorusRateName->setBounds (xStart + 1 * (knobD + colGap2), knobD - valueLabelH - 4 - nameLabelH, knobD, nameLabelH);
        chorusRateValue->setBounds (xStart + 1 * (knobD + colGap2), knobD - valueLabelH, knobD, valueLabelH);

        chorusDepthSlider->setBounds (xStart + 2 * (knobD + colGap2), 0, knobD, knobD - valueLabelH - 4);
        chorusDepthName->setBounds (xStart + 2 * (knobD + colGap2), knobD - valueLabelH - 4 - nameLabelH, knobD, nameLabelH);
        chorusDepthValue->setBounds (xStart + 2 * (knobD + colGap2), knobD - valueLabelH, knobD, valueLabelH);
    }
    effectsArea.removeFromTop (knobH + rowGap);

    // ---- LIMITER / MASTER ----
    rightColArea.removeFromTop (sectionHeaderH);
    ry += sectionHeaderH + sectionGap;

    auto limiterArea = rightColArea;
    limiterEnabledButton->setBounds (limiterArea.removeFromTop (28).reduced (0, 2));

    {
        auto knobArea = limiterArea.removeFromTop (knobH);
        int totalW = 2 * knobD + colGap2;
        int xStart = (knobArea.getWidth() - totalW) / 2;
        if (xStart < 0) xStart = 0;

        limiterCeilingSlider->setBounds (xStart + 0 * (knobD + colGap2), 0, knobD, knobD - valueLabelH - 4);
        limiterCeilingName->setBounds (xStart + 0 * (knobD + colGap2), knobD - valueLabelH - 4 - nameLabelH, knobD, nameLabelH);
        limiterCeilingValue->setBounds (xStart + 0 * (knobD + colGap2), knobD - valueLabelH, knobD, valueLabelH);

        masterVolumeSlider->setBounds (xStart + 1 * (knobD + colGap2), 0, knobD, knobD - valueLabelH - 4);
        masterVolumeName->setBounds (xStart + 1 * (knobD + colGap2), knobD - valueLabelH - 4 - nameLabelH, knobD, nameLabelH);
        masterVolumeValue->setBounds (xStart + 1 * (knobD + colGap2), knobD - valueLabelH, knobD, valueLabelH);
    }
    limiterArea.removeFromTop (knobH + rowGap);

    // Sample player
    sampleLoopButton->setBounds (limiterArea.removeFromTop (28).reduced (0, 2));

    {
        auto knobArea = limiterArea.removeFromTop (knobH);
        int x = (knobArea.getWidth() - knobD) / 2;
        sampleGainSlider->setBounds (x, 0, knobD, knobD - valueLabelH - 4);
        sampleGainName->setBounds (x, knobD - valueLabelH - 4 - nameLabelH, knobD, nameLabelH);
        sampleGainValue->setBounds (x, knobD - valueLabelH, knobD, valueLabelH);
    }
    limiterArea.removeFromTop (knobH + rowGap);

    sampleInfoLabel->setBounds (limiterArea.removeFromTop (20));

    // Drop zone at bottom of right column
    dropZone->setBounds (limiterArea.removeFromTop (50));

    // ---- MIDI KEYBOARD ----
    auto keyboardArea = bounds.removeFromBottom (130).reduced (14);
    midiKeyboard->setBounds (keyboardArea);

    // ---- METERS (bottom right) ----
    auto meterArea = bounds.removeFromBottom (140).removeFromRight (140).reduced (10);
    meterL->setBounds (meterArea.removeFromLeft (55));
    meterR->setBounds (meterArea.removeFromLeft (55));
}

void VocAbysAudioProcessorEditor::timerCallback()
{
    float peak = audioProcessor.getPeakLevel();
    meterL->setLevel (peak);
    meterR->setLevel (peak);

    waveformVisualizer->setBuffer (audioProcessor.scopeBuffer,
                                   audioProcessor.scopeWritePos.load(),
                                   audioProcessor.getActiveVoiceCount(),
                                   audioProcessor.getPeakLevelDb());

    // Update sample info
    if (audioProcessor.sampleLoaded)
    {
        juce::String name = audioProcessor.audioFileHandler.getFileName();
        if (name.length() > 30) name = name.substring (0, 27) + "...";
        float dur = audioProcessor.audioFileHandler.getDuration();
        sampleInfoLabel->setText (name + "  |  " + juce::String (dur, 1) + "s", juce::dontSendNotification);
        sampleInfoLabel->setColour (juce::Label::textColourId, juce::Colour (0xff00ff88));
    }
    else
    {
        sampleInfoLabel->setText ("NO SAMPLE LOADED", juce::dontSendNotification);
        sampleInfoLabel->setColour (juce::Label::textColourId, juce::Colour (0xff88ffcc));
    }
}