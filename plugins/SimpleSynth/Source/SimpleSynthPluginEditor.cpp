#include "SimpleSynthPluginEditor.h"

//==============================================================================
SimpleSynthAudioProcessorEditor::SimpleSynthAudioProcessorEditor (SimpleSynthAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    setSize (700, 460);

    auto& apvts = audioProcessor.getParameterTree();

    auto setupSlider = [this] (juce::Slider& slider, juce::Label& nameLabel, juce::Label& valueLabel,
                               const juce::String& name, float min, float max, float interval, float def,
                               const juce::String& paramId,
                               std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>& attachment)
    {
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 60, 18);
        slider.setRange (min, max, interval);
        slider.setValue (def);
        slider.setColour (juce::Slider::rotarySliderFillColourId, juce::Colour (0xff1db954));
        slider.setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xff2a2a2a));
        slider.setColour (juce::Slider::thumbColourId, juce::Colour (0xff1db954));
        slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colour (0xff1a1a1a));
        slider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (0xff121212));
        slider.setColour (juce::Slider::textBoxTextColourId, juce::Colour (0xff1db954));

        nameLabel.setText (name, juce::dontSendNotification);
        nameLabel.setJustificationType (juce::Justification::centred);
        nameLabel.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        nameLabel.setColour (juce::Label::textColourId, juce::Colour (0xffaaaaaa));

        valueLabel.setJustificationType (juce::Justification::centred);
        valueLabel.setFont (juce::FontOptions (10.0f));
        valueLabel.setColour (juce::Label::textColourId, juce::Colour (0xff1db954));

        slider.onValueChange = [&slider, &valueLabel]()
        {
            valueLabel.setText (juce::String (slider.getValue(), 2), juce::dontSendNotification);
        };

        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, paramId, slider);

        addAndMakeVisible (slider);
        addAndMakeVisible (nameLabel);
        addAndMakeVisible (valueLabel);
    };

    // Waveform (special - integer)
    waveformSlider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    waveformSlider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 60, 18);
    waveformSlider.setRange (0.0, 3.0, 1.0);
    waveformSlider.setValue (1.0);
    waveformSlider.setColour (juce::Slider::rotarySliderFillColourId, juce::Colour (0xff1db954));
    waveformSlider.setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xff2a2a2a));
    waveformSlider.setColour (juce::Slider::thumbColourId, juce::Colour (0xff1db954));
    waveformSlider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colour (0xff1a1a1a));
    waveformSlider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (0xff121212));
    waveformSlider.setColour (juce::Slider::textBoxTextColourId, juce::Colour (0xff1db954));

    waveformName.setText ("WAVEFORM", juce::dontSendNotification);
    waveformName.setJustificationType (juce::Justification::centred);
    waveformName.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    waveformName.setColour (juce::Label::textColourId, juce::Colour (0xffaaaaaa));

    waveformValue.setJustificationType (juce::Justification::centred);
    waveformValue.setFont (juce::FontOptions (10.0f));
    waveformValue.setColour (juce::Label::textColourId, juce::Colour (0xff1db954));
    waveformValue.setText ("Saw", juce::dontSendNotification);

    waveformSlider.onValueChange = [this]()
    {
        const int w = (int) waveformSlider.getValue();
        const juce::String names[] = { "Sine", "Saw", "Square", "Triangle" };
        waveformValue.setText (w >= 0 && w <= 3 ? names[w] : "Saw", juce::dontSendNotification);
    };

    waveformAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "waveform", waveformSlider);

    addAndMakeVisible (waveformSlider);
    addAndMakeVisible (waveformName);
    addAndMakeVisible (waveformValue);

    // Rest of sliders
    setupSlider (osc1LevelSlider, osc1LevelName, osc1LevelValue, "OSC 1", 0.0f, 1.0f, 0.01f, 0.7f, "osc1Level", osc1LevelAttachment);
    setupSlider (osc2LevelSlider, osc2LevelName, osc2LevelValue, "OSC 2", 0.0f, 1.0f, 0.01f, 0.3f, "osc2Level", osc2LevelAttachment);
    setupSlider (detuneSlider, detuneName, detuneValue, "DETUNE", -24.0f, 24.0f, 0.1f, 7.0f, "detune", detuneAttachment);
    setupSlider (filterCutoffSlider, filterCutoffName, filterCutoffValue, "CUTOFF", 50.0f, 8000.0f, 1.0f, 2000.0f, "filterCutoff", filterCutoffAttachment);
    setupSlider (filterResonanceSlider, filterResonanceName, filterResonanceValue, "RESONANCE", 0.1f, 5.0f, 0.01f, 0.7f, "filterResonance", filterResonanceAttachment);
    setupSlider (attackSlider, attackName, attackValue, "ATTACK", 0.001f, 2.0f, 0.001f, 0.05f, "attack", attackAttachment);
    setupSlider (decaySlider, decayName, decayValue, "DECAY", 0.001f, 2.0f, 0.001f, 0.2f, "decay", decayAttachment);
    setupSlider (sustainSlider, sustainName, sustainValue, "SUSTAIN", 0.0f, 1.0f, 0.01f, 0.6f, "sustain", sustainAttachment);
    setupSlider (releaseSlider, releaseName, releaseValue, "RELEASE", 0.001f, 2.0f, 0.001f, 0.4f, "release", releaseAttachment);
    setupSlider (volumeSlider, volumeName, volumeValue, "VOLUME", 0.0f, 1.0f, 0.01f, 0.5f, "volume", volumeAttachment);
}

SimpleSynthAudioProcessorEditor::~SimpleSynthAudioProcessorEditor() {}

void SimpleSynthAudioProcessorEditor::paint (juce::Graphics& g)
{
    // Dark background with subtle gradient
    g.fillAll (juce::Colour (0xff0f0f0f));

    juce::ColourGradient grad (juce::Colour (0xff1a1a1a), 0.0f, 0.0f,
                               juce::Colour (0xff0f0f0f), 0.0f, (float) getHeight(), false);
    g.setGradientFill (grad);
    g.fillAll();

    // Title
    g.setColour (juce::Colour (0xff1db954));
    g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
    g.drawText ("SimpleSynth", 16, 10, 300, 32, juce::Justification::centredLeft);

    g.setColour (juce::Colour (0xff666666));
    g.setFont (juce::FontOptions (11.0f));
    g.drawText ("Two-oscillator subtractive synth", 16, 38, 300, 20, juce::Justification::centredLeft);

    // Section header lines
    g.setColour (juce::Colour (0xff2a2a2a));
    g.fillRect (14, 68, getWidth() - 28, 1);

    g.setColour (juce::Colour (0xff1db954));
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText ("OSCILLATORS", 24, 76, 140, 20, juce::Justification::centredLeft);

    g.setColour (juce::Colour (0xff1db954));
    g.drawText ("FILTER", 340, 76, 100, 20, juce::Justification::centredLeft);

    g.setColour (juce::Colour (0xff1db954));
    g.drawText ("ENVELOPE", 620, 76, 100, 20, juce::Justification::centredLeft);
}

void SimpleSynthAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (10);
    area.removeFromTop (72); // title + section headers

    const int knobD = 80;
    const int knobH = 130;
    const int labelH = 16;
    const int gap = 14;

    auto placeColumn = [&] (juce::Slider& slider, juce::Label& name, juce::Label& value)
    {
        auto col = area.removeFromLeft (knobD);
        name.setBounds (col.removeFromTop (labelH));
        slider.setBounds (col.removeFromTop (knobH));
        value.setBounds (col.removeFromTop (labelH));
        area.removeFromLeft (gap);
    };

    // Oscillators section
    placeColumn (waveformSlider, waveformName, waveformValue);
    placeColumn (osc1LevelSlider, osc1LevelName, osc1LevelValue);
    placeColumn (osc2LevelSlider, osc2LevelName, osc2LevelValue);
    placeColumn (detuneSlider, detuneName, detuneValue);

    area.removeFromTop (gap);

    // Filter section
    placeColumn (filterCutoffSlider, filterCutoffName, filterCutoffValue);
    placeColumn (filterResonanceSlider, filterResonanceName, filterResonanceValue);

    area.removeFromTop (gap);

    // Envelope section
    placeColumn (attackSlider, attackName, attackValue);
    placeColumn (decaySlider, decayName, decayValue);
    placeColumn (sustainSlider, sustainName, sustainValue);
    placeColumn (releaseSlider, releaseName, releaseValue);

    area.removeFromTop (gap);

    // Volume (full width)
    {
        auto col = area.removeFromLeft (knobD);
        volumeName.setBounds (col.removeFromTop (labelH));
        volumeSlider.setBounds (col.removeFromTop (knobH));
        volumeValue.setBounds (col.removeFromTop (labelH));
    }
}
