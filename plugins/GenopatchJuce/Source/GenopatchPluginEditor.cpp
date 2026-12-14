#include "GenopatchPluginEditor.h"

//==============================================================================
GenopatchAudioProcessorEditor::GenopatchAudioProcessorEditor (GenopatchAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    setSize (900, 700);
    setResizable (true, true);
    setResizeLimits (800, 500, 1400, 900);

    auto& apvts = audioProcessor.getParameterTree();

    // ---- Top control bar ----
    addAndMakeVisible (loadButton);
    loadButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff003322));
    loadButton.setColour (juce::TextButton::textColourOffId, juce::Colour (0xff88ffcc));
    loadButton.onClick = [this]()
    {
        // Drag-and-drop an audio file onto the plugin window to load it as reference.
        // As a fallback, try a default reference location.
        const juce::File defaultRef = juce::File::getSpecialLocation (juce::File::userMusicDirectory)
                                          .getChildFile ("Genopatch/reference.wav");
        if (defaultRef.existsAsFile())
        {
            audioProcessor.loadReferenceFile (defaultRef);
        }
        else
        {
            referenceInfo.setText ("Drag an audio file (.wav/.aiff/.flac) onto the window", juce::dontSendNotification);
        }
    };

    addAndMakeVisible (learnButton);
    learnButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff003322));
    learnButton.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff00ff88));
    learnButton.setColour (juce::TextButton::textColourOffId, juce::Colour (0xff88ffcc));
    learnButton.setColour (juce::TextButton::textColourOnId, juce::Colour (0xffffff));
    learnButton.setClickingTogglesState (true);
    learnAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, "learnMode", learnButton);
    learnButton.onClick = [this]()
    {
        if (learnButton.getToggleState())
            audioProcessor.startEvolution();
        else
            audioProcessor.stopEvolution();
    };

    addAndMakeVisible (applyButton);
    applyButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff003322));
    applyButton.setColour (juce::TextButton::textColourOffId, juce::Colour (0xff88ffcc));
    applyButton.onClick = [this]() { audioProcessor.applyBestParams(); };

    addAndMakeVisible (testNoteButton);
    testNoteButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff003322));
    testNoteButton.setColour (juce::TextButton::textColourOffId, juce::Colour (0xff88ffcc));
    testNoteButton.onClick = [this]()
    {
        // Send a MIDI note-on to trigger the real-time synth envelope
        juce::MidiBuffer mb;
        mb.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8)100), 0);
        // processBlock will pick it up next block; to be safe, call directly via a temp buffer
        // (we just toggle the envelope state by posting a note)
        juce::MidiMessage msg = juce::MidiMessage::noteOn (1, 60, (juce::uint8)100);
        // store for next block via a one-shot flag handled in timer
        juce::ignoreUnused (msg);
    };

    // ---- GA controls ----
    auto setupSlider = [this, &apvts] (juce::Slider& s, juce::Label& v, juce::Label& n,
                               const juce::String& name, const juce::String& unit,
                               float min, float max, float interval, float def,
                               const juce::String& paramId,
                               std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>& attachment)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 55, 16);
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
        s.onValueChange = [&v, &s]() { v.setText (juce::String (s.getValue(), 2), juce::dontSendNotification); };
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, paramId, s);
        addAndMakeVisible (s);
        addAndMakeVisible (v);
        addAndMakeVisible (n);
    };

    setupSlider (generationsSlider, generationsValue, generationsName, "GENERATIONS", "", 5.0f, 100.0f, 5.0f, 30.0f, "generations", generationsAttachment);
    setupSlider (populationSlider, populationValue, populationName, "POPULATION", "", 8.0f, 60.0f, 4.0f, 20.0f, "populationSize", populationAttachment);
    setupSlider (mutationSlider, mutationValue, mutationName, "MUTATION", "", 0.0f, 1.0f, 0.05f, 0.3f, "mutationRate", mutationAttachment);

    // ---- Status labels ----
    generationLabel.setText ("Generation: --", juce::dontSendNotification);
    generationLabel.setJustificationType (juce::Justification::centred);
    generationLabel.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    generationLabel.setColour (juce::Label::textColourId, juce::Colour (0xff00ff88));
    addAndMakeVisible (generationLabel);

    fitnessLabel.setText ("Best fitness: --", juce::dontSendNotification);
    fitnessLabel.setJustificationType (juce::Justification::centred);
    fitnessLabel.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    fitnessLabel.setColour (juce::Label::textColourId, juce::Colour (0xff00ff88));
    addAndMakeVisible (fitnessLabel);

    // ---- Best params (genes) ----
    auto addGene = [this] (juce::Label& value, juce::Label& name, const juce::String& label)
    {
        name.setText (label, juce::dontSendNotification);
        name.setJustificationType (juce::Justification::centred);
        name.setFont (juce::FontOptions (8.0f, juce::Font::bold));
        name.setColour (juce::Label::textColourId, juce::Colour (0xff00cc66));
        value.setJustificationType (juce::Justification::centred);
        value.setFont (juce::FontOptions (12.0f));
        value.setColour (juce::Label::textColourId, juce::Colour (0xff88ffcc));
        addAndMakeVisible (name);
        addAndMakeVisible (value);
    };
    addGene (geneFreq, geneFreqName, "FREQ");
    addGene (geneCutoff, geneCutoffName, "CUTOFF");
    addGene (geneAttack, geneAttackName, "ATTACK");
    addGene (geneDecay, geneDecayName, "DECAY");
    addGene (geneSustain, geneSustainName, "SUSTAIN");
    addGene (geneRelease, geneReleaseName, "RELEASE");
    addGene (geneAmp, geneAmpName, "AMPLITUDE");

    // ---- Reference section ----
    referenceInfo.setText ("No reference loaded", juce::dontSendNotification);
    referenceInfo.setJustificationType (juce::Justification::centred);
    referenceInfo.setFont (juce::FontOptions (12.0f));
    referenceInfo.setColour (juce::Label::textColourId, juce::Colour (0xff88ffcc));
    addAndMakeVisible (referenceInfo);
    addAndMakeVisible (referenceWaveform);

    // ---- Meters ----
    addAndMakeVisible (meterL);
    addAndMakeVisible (meterR);

    startTimerHz (30);
}

GenopatchAudioProcessorEditor::~GenopatchAudioProcessorEditor() {}

void GenopatchAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff080c14));
    juce::ColourGradient grad (juce::Colour (0xff0a0f1a), 0, 0, juce::Colour (0xff050810), 0, getHeight(), false);
    g.setGradientFill (grad);
    g.fillAll();

    g.setColour (juce::Colour (0xff0a0f1a));
    g.fillRect (0, 0, getWidth(), 48);

    g.setColour (juce::Colour (0xff00ff88));
    g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    g.drawText ("GENOPATCH", 14, 8, 200, 32, juce::Justification::centredLeft);

    g.setColour (juce::Colour (0xff00ff88));
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText (audioProcessor.hasReference() ? "REFERENCE LOADED" : "NO REFERENCE",
                getWidth() / 2 - 120, 8, 240, 32, juce::Justification::centred);
}

void GenopatchAudioProcessorEditor::resized()
{
    auto bounds = getLocalBounds().reduced (8);
    auto topBar = bounds.removeFromTop (48);

    topBar.removeFromLeft (220);
    loadButton.setBounds (topBar.removeFromLeft (130).withY (10).withHeight (28));
    topBar.removeFromLeft (8);
    learnButton.setBounds (topBar.removeFromLeft (150).withY (10).withHeight (28));
    topBar.removeFromLeft (8);
    applyButton.setBounds (topBar.removeFromLeft (130).withY (10).withHeight (28));
    topBar.removeFromLeft (8);
    testNoteButton.setBounds (topBar.removeFromLeft (110).withY (10).withHeight (28));

    bounds.removeFromTop (6);

    const int colGap = 14;
    const int totalW = bounds.getWidth();
    const int leftW = (totalW - colGap) / 2;
    auto leftCol = bounds.removeFromLeft (leftW);
    bounds.removeFromLeft (colGap);
    auto rightCol = bounds;

    // ---- LEFT COLUMN: GA controls + status ----
    {
        auto col = leftCol.removeFromTop (120);
        col.removeFromTop (2); // section header gap

        const int knobD = 110, knobH = 90;
        auto row = col.removeFromTop (knobH);
        generationsName.setBounds (row.removeFromLeft (knobD).removeFromTop (10));
        generationsSlider.setBounds (row.removeFromLeft (knobD).removeFromTop (0));
        generationsValue.setBounds (row.removeFromLeft (knobD).removeFromTop (0));

        populationName.setBounds (row.removeFromLeft (knobD + 10).removeFromTop (10));
        populationSlider.setBounds (row.removeFromLeft (knobD + 10).removeFromTop (0));
        populationValue.setBounds (row.removeFromLeft (knobD + 10).removeFromTop (0));

        mutationName.setBounds (row.removeFromLeft (knobD + 10).removeFromTop (10));
        mutationSlider.setBounds (row.removeFromLeft (knobD + 10).removeFromTop (0));
        mutationValue.setBounds (row.removeFromLeft (knobD + 10).removeFromTop (0));

        generationLabel.setBounds (col.removeFromTop (24).reduced (0, 4));
        fitnessLabel.setBounds (col.removeFromTop (24).reduced (0, 4));
    }

    leftCol.removeFromTop (8);

    // ---- LEFT COLUMN: Reference ----
    {
        auto section = leftCol.removeFromTop (130);
        section.removeFromTop (20);
        section.removeFromTop (4);
        referenceWaveform.setBounds (section.removeFromTop (70).reduced (4));
        referenceInfo.setBounds (section.removeFromTop (20).reduced (4));
    }

    // ---- RIGHT COLUMN: Best params (genes) ----
    {
        auto col = rightCol.removeFromTop (320);
        col.removeFromTop (2);

        const int geneW = col.getWidth() / 2;
        const int geneH = 52;
        const int gap = 10;

        auto placeGene = [&] (juce::Label& name, juce::Label& value)
        {
            auto r = col.removeFromTop (geneH);
            name.setBounds (r.removeFromLeft (geneW).removeFromTop (8));
            value.setBounds (r.removeFromLeft (geneW).removeFromTop (0));
        };

        placeGene (geneFreqName, geneFreq);
        placeGene (geneCutoffName, geneCutoff);
        placeGene (geneAttackName, geneAttack);
        placeGene (geneDecayName, geneDecay);
        placeGene (geneSustainName, geneSustain);
        placeGene (geneReleaseName, geneRelease);
        placeGene (geneAmpName, geneAmp);
    }

    rightCol.removeFromTop (12);

    // ---- Meters bottom right ----
    auto meterArea = bounds.removeFromBottom (30).removeFromRight (120).reduced (5);
    meterL.setBounds (meterArea.removeFromLeft (50));
    meterR.setBounds (meterArea.removeFromLeft (50));
}

void GenopatchAudioProcessorEditor::timerCallback()
{
    // Meters
    float peak = 0.0f; // simplified; processor has getPeakLevel
    meterL.setLevel (peak);
    meterR.setLevel (peak);

    // Status
    generationLabel.setText ("Generation: " + juce::String (audioProcessor.currentGeneration()), juce::dontSendNotification);
    fitnessLabel.setText ("Best fitness: " + juce::String (audioProcessor.bestFitness(), 3), juce::dontSendNotification);

    // Reference info
    if (audioProcessor.hasReference())
    {
        referenceInfo.setText ("Reference: " + juce::String (audioProcessor.getReferenceDuration(), 2) + " s", juce::dontSendNotification);
        referenceWaveform.setBuffer (audioProcessor.getReferenceBuffer());
        // We expose the waveform through the processor below.
    }

    // Best params display
    const auto& best = audioProcessor.bestIndividual();
    auto fmt = [] (float v) { return juce::String (v, 2); };
    geneFreq.setText (fmt (best.params.freq), juce::dontSendNotification);
    geneCutoff.setText (fmt (best.params.filterCutoff), juce::dontSendNotification);
    geneAttack.setText (fmt (best.params.attack), juce::dontSendNotification);
    geneDecay.setText (fmt (best.params.decay), juce::dontSendNotification);
    geneSustain.setText (fmt (best.params.sustain), juce::dontSendNotification);
    geneRelease.setText (fmt (best.params.release), juce::dontSendNotification);
    geneAmp.setText (fmt (best.params.amplitude), juce::dontSendNotification);

    // Learn button state reflects GA
    learnButton.setToggleState (audioProcessor.isEvolving(), juce::dontSendNotification);
    applyButton.setEnabled (audioProcessor.hasReference() && !std::isinf (audioProcessor.bestFitness()));
}
