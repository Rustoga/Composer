#include "PluginEditor.h"

namespace OceanVoice {

//==============================================================================
void KnobLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                        float sliderPos, float /*rotaryStartAngle*/, float /*rotaryEndAngle*/,
                                        juce::Slider& slider)
{
    auto bounds = juce::Rectangle<float> (static_cast<float> (x), static_cast<float> (y),
                                          static_cast<float> (width), static_cast<float> (height));
    // Reserve bottom 14px for crisp value readout
    auto readoutArea = bounds.removeFromBottom (14.0f);
    auto dialArea = bounds.reduced (2.0f);
    const auto centre = dialArea.getCentre();
    const float radius = juce::jmin (dialArea.getWidth(), dialArea.getHeight()) * 0.46f;
    if (radius <= 4.0f) return;

    constexpr float startAngle = juce::MathConstants<float>::pi * 1.25f;
    constexpr float sweepAngle = juce::MathConstants<float>::pi * 1.50f;
    const float endAngle   = startAngle + sweepAngle;
    const float valueAngle = startAngle + juce::jlimit (0.0f, 1.0f, sliderPos) * sweepAngle;

    // Track arc (dark groove)
    juce::Path trackArc;
    trackArc.addCentredArc (centre.x, centre.y, radius * 1.06f, radius * 1.06f,
                            0.0f, startAngle, endAngle, true);
    g.setColour (juce::Colour (0xff0A1D24));
    g.strokePath (trackArc, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path valueArc;
    valueArc.addCentredArc (centre.x, centre.y, radius * 1.06f, radius * 1.06f,
                            0.0f, startAngle, valueAngle, true);
    g.setColour (juce::Colour (0xff4CE8FF));
    g.strokePath (valueArc, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Active glow when value > 0
    if (sliderPos > 0.05f)
    {
        const auto glow = juce::Colour (0xff4CE8FF).withAlpha (0.14f * sliderPos);
        g.setColour (glow);
        g.fillEllipse (centre.x - radius * 1.18f, centre.y - radius * 1.18f,
                       radius * 2.36f, radius * 2.36f);
    }

    // Active cyan value arc
    if (sliderPos > 0.005f)
    {
        juce::Path valArc;
        valArc.addCentredArc (centre.x, centre.y, radius * 1.06f, radius * 1.06f,
                              0.0f, startAngle, valueAngle, true);
        g.setColour (juce::Colour (0xff4CE8FF));
        g.strokePath (valArc, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Brushed gunmetal knob body
    juce::ColourGradient bodyGrad (juce::Colour (0xff3B4D54), centre.x - radius * 0.7f, centre.y - radius * 0.7f,
                                   juce::Colour (0xff192328), centre.x + radius * 0.8f, centre.y + radius * 0.8f, true);
    g.setGradientFill (bodyGrad);
    g.fillEllipse (centre.x - radius * 0.88f, centre.y - radius * 0.88f,
                   radius * 1.76f, radius * 1.76f);

    // Metallic bevel rim
    g.setColour (juce::Colour (0xff588A99).withAlpha (0.65f));
    g.drawEllipse (centre.x - radius * 0.88f, centre.y - radius * 0.88f,
                   radius * 1.76f, radius * 1.76f, 1.2f);

    // Indicator pointer
    const float angleFromTop = valueAngle - juce::MathConstants<float>::halfPi;
    const float pInner = radius * 0.22f;
    const float pOuter = radius * 0.78f;
    g.setColour (juce::Colour (0xffE8F7FA));
    g.drawLine (centre.x + std::cos (angleFromTop) * pInner,
                centre.y + std::sin (angleFromTop) * pInner,
                centre.x + std::cos (angleFromTop) * pOuter,
                centre.y + std::sin (angleFromTop) * pOuter, 2.2f);

    // Value readout below dial
    g.setColour (juce::Colour (0xffA7D8E2));
    g.setFont (juce::FontOptions (10.5f));
    juce::String valStr = juce::String (slider.getValue(), slider.getMaximum() > 10.0 ? 0 : 2);
    if (auto* rs = dynamic_cast<ResetSlider*> (&slider))
        valStr += rs->getDisplaySuffix();
    g.drawText (valStr, readoutArea, juce::Justification::centred, false);
}

juce::Font KnobLookAndFeel::getLabelFont (juce::Label&)
{
    return juce::Font (juce::FontOptions (13.0f));
}

//==============================================================================
RoutingDisplay::RoutingDisplay (PluginProcessor& p) : processor (p)
{
    setSize (700, 120);
}

void RoutingDisplay::setActivity (float activity)
{
    this->activity = juce::jlimit (0.0f, 1.0f, activity);
}

void RoutingDisplay::advanceAnimation (float deltaSeconds)
{
    const float slotsPerSecond = 0.5f + activity * 1.2f;
    pulsePos += slotsPerSecond * deltaSeconds;
    if (pulsePos > 4.0f)
        pulsePos -= 4.0f;

    // Decay slot levels
    for (auto& l : slotLevels)
        l = juce::jmax (0.0f, l - deltaSeconds * 1.4f);

    // Random activity spikes driven by overall activity
    auto& rnd = juce::Random::getSystemRandom();
    if (rnd.nextFloat() < activity * 0.35f * deltaSeconds * 30.0f)
    {
        const int slot = (int) (rnd.nextFloat() * 3.99f);
        slotLevels[slot] = 0.35f + rnd.nextFloat() * 0.55f;
    }

    repaint();
}

void RoutingDisplay::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat().reduced (8.0f);
    const auto slotW = bounds.getWidth() / 4.0f;

    // LCD panel
    g.setColour (juce::Colour (0xff07262E));
    g.fillRoundedRectangle (bounds, 8.0f);
    g.setColour (juce::Colour (0xff1C5D6B));
    g.drawRoundedRectangle (bounds, 8.0f, 1.5f);

    const auto slotH = bounds.getHeight() * 0.55f;
    const auto slotY = bounds.getCentreY() - slotH * 0.5f;

    // Draw flow lines + slots
    for (int i = 0; i < 4; ++i)
    {
        const auto col = blockColours [order[i]];
        const auto slotRect = juce::Rectangle<float> (
            bounds.getX() + i * slotW + 10.0f, slotY, slotW - 20.0f, slotH);

        // Slot activity bar (bottom of slot)
        const auto barH = slotLevels[i] * slotH * 0.5f;
        g.setColour (col.withAlpha (0.35f));
        g.fillRoundedRectangle (juce::Rectangle<float> (slotRect.getX(),
                                                        slotRect.getBottom() - barH,
                                                        slotRect.getWidth(), barH), 3.0f);

        // Slot fill
        g.setColour (col.withAlpha (blockActive[i] ? 0.14f : 0.04f));
        g.fillRoundedRectangle (slotRect, 6.0f);
        g.setColour (blockActive[i] ? col.withAlpha (0.7f) : col.withAlpha (0.18f));
        g.drawRoundedRectangle (slotRect, 6.0f, 1.5f);

        // Block active LED dot (top-right of slot)
        const auto ledRadius = 4.0f;
        const auto ledX = slotRect.getRight() - ledRadius * 2.0f;
        const auto ledY = slotRect.getY() + ledRadius;
        g.setColour (blockActive[i] ? col : col.withAlpha (0.25f));
        g.fillEllipse (ledX, ledY, ledRadius * 2.0f, ledRadius * 2.0f);
        g.setColour (juce::Colour (0xff14242A));
        g.drawEllipse (ledX, ledY, ledRadius * 2.0f, ledRadius * 2.0f, 1.0f);

        // Slot label
        g.setColour (juce::Colour (0xffE8F7FA));
        g.setFont (juce::Font (13.0f, juce::Font::bold));
        g.drawText (blockName (order[i]), slotRect, juce::Justification::centred);

        // Active pulse glow on current slot
        const float slotCentreX = slotRect.getCentreX();
        const float inSlot = juce::jlimit (0.0f, 1.0f, (pulsePos - (float) i));
        if (inSlot > 0.0f && inSlot < 1.0f)
        {
            const auto glow = col.withAlpha (0.9f * inSlot * (1.0f - inSlot) * 4.0f);
            g.setColour (glow);
            g.fillEllipse (slotCentreX - 10.0f * inSlot, slotRect.getCentreY() - 10.0f * inSlot,
                           20.0f * inSlot, 20.0f * inSlot);
        }

        if (i < 3)
        {
            // Flow line between slots
            const auto lineX = bounds.getX() + (i + 1) * slotW - 6.0f;
            const float t = juce::jlimit (0.0f, 1.0f, pulsePos - (float) (i + 1));
            const bool active = (t > 0.0f && t < 1.0f);

            g.setColour (active ? col : col.withAlpha (0.25f));
            g.drawLine (lineX, bounds.getCentreY(), lineX + 14.0f, bounds.getCentreY(), active ? 3.0f : 1.5f);
            if (active)
            {
                g.drawLine (lineX + 12.0f, bounds.getCentreY() - 5.0f, lineX + 14.0f, bounds.getCentreY(), 3.0f);
                g.drawLine (lineX + 12.0f, bounds.getCentreY() + 5.0f, lineX + 14.0f, bounds.getCentreY(), 3.0f);
                // traveling signal dot
                g.setColour (col);
                g.fillEllipse (lineX + 12.0f - 3.0f, bounds.getCentreY() - 3.0f, 6.0f, 6.0f);
            }
        }
    }

    auto textBounds = bounds.removeFromBottom (bounds.getHeight() * 0.38f);
    if (parallelDelays)
    {
        g.setColour (juce::Colour (0xff4CE8FF));
        g.setFont (juce::Font (11.0f, juce::Font::bold));
        g.drawText ("PARALLEL A || B", textBounds.removeFromTop (18), juce::Justification::centredRight);
    }

    g.setColour (juce::Colour (0xff4CE8FF));
    g.setFont (juce::Font (12.0f, juce::Font::bold));
    g.drawText ("OCEAN MACHINE — ROUTING MATRIX", textBounds.removeFromTop (20), juce::Justification::centred);

    // Activity readout
    g.setColour (juce::Colour (0xffE8F7FA).withAlpha (0.7f));
    g.setFont (juce::FontOptions (11.0f));
    g.drawText ("SIGNAL: " + juce::String (activity * 100.0f, 0) + "%",
                textBounds.removeFromTop (16), juce::Justification::centredLeft);
}

void RoutingDisplay::resized() {}

void RoutingDisplay::setOrder (BlockID s0, BlockID s1, BlockID s2, BlockID s3)
{
    order = { s0, s1, s2, s3 };
    repaint();
}

void RoutingDisplay::setParallel (bool p)
{
    parallelDelays = p;
    repaint();
}

void RoutingDisplay::setBlockActive (BlockID id, bool active)
{
    for (int i = 0; i < 4; ++i)
        if (order[i] == id) { blockActive[i] = active; repaint(); break; }
}

juce::String RoutingDisplay::blockName (BlockID id) const
{
    switch (id)
    {
        case BlockID::DelayA: return "DELAY A";
        case BlockID::DelayB: return "DELAY B";
        case BlockID::Reverb: return "REVERB";
        case BlockID::Looper: return "LOOPER";
        default: return "?";
    }
}

//==============================================================================
PluginEditor::PluginEditor (PluginProcessor& p)
    : AudioProcessorEditor (&p), processor (p), routingDisplay (p)
{
    setSize (1060, 620);
    setResizable (true, true);
    setResizeLimits (840, 470, 1700, 1000);
    setLookAndFeel (&knobLnf);

    // ---------- Header ----------
    presetBox.addItemList ({ "1A - Devin Wall of Voice", "1B - Lush Pop Lead",
                             "1C - Ethereal Choir Pad", "2A", "2B", "2C", "3A", "3B", "3C",
                             "4A", "4B", "4C", "5A", "5B", "5C", "6A", "6B", "6C",
                             "7A", "7B", "7C", "8A", "8B", "8C", "Devin - Vocal Wash" }, 1);
    presetBox.setSelectedId (processor.getCurrentProgram() + 1, juce::dontSendNotification);
    presetBox.setJustificationType (juce::Justification::centred);
    styleCombo (presetBox);
    presetBox.setTooltip ("Factory / user vocal presets (1A–8C)");
    addAndMakeVisible (presetBox);

    styleToggle (trailBtn, "TRAIL", activeLed);
    trailBtn.setTooltip ("Spillover: keep tails ringing after bypass");
    addAndMakeVisible (trailBtn);
    styleToggle (mergeBtn, "MERGE", activeLed);
    mergeBtn.setTooltip ("Crossfade buffers on preset change");
    addAndMakeVisible (mergeBtn);
    styleToggle (killDryBtn, "KILL DRY", freezeLed);
    killDryBtn.setTooltip ("Mute dry pass-through (Ableton Send/Return)");
    addAndMakeVisible (killDryBtn);

    // ---------- Test & Safety Strip ----------
    testBtn.setButtonText ("CLAP (Drop WAV)");
    testBtn.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff154B59));
    testBtn.setColour (juce::TextButton::textColourOffId, iceWhite);
    testBtn.setColour (juce::TextButton::textColourOnId, iceWhite);
    testBtn.setTooltip ("Click to play built-in clap test. Drag any WAV/AIFF/MP3 onto this button to load it.");
    testBtn.onClick = [this]
    {
        processor.getTestAudition().trigger();
    };
    addAndMakeVisible (testBtn);

    testLoopBtn.setButtonText ("LOOP");
    testLoopBtn.setColour (juce::ToggleButton::textColourId, iceWhite);
    testLoopBtn.setColour (juce::ToggleButton::tickColourId, accent);
    testLoopBtn.setTooltip ("Loop the loaded test audio continuously");
    testLoopBtn.onClick = [this]
    {
        processor.getTestAudition().setLooping (testLoopBtn.getToggleState());
    };
    addAndMakeVisible (testLoopBtn);

    micBtn.setButtonText ("MIC LIVE");
    micBtn.setColour (juce::ToggleButton::textColourId, activeLed);
    micBtn.setColour (juce::ToggleButton::tickColourId, activeLed);
    micBtn.setTooltip ("Mute live mic input during test audition");
    micBtn.setToggleState (true, juce::dontSendNotification);
    micBtn.onClick = [this]
    {
        if (micBtn.getToggleState())
        {
            micBtn.setButtonText ("MIC LIVE");
            micBtn.setColour (juce::ToggleButton::textColourId, activeLed);
            micBtn.setColour (juce::ToggleButton::tickColourId, activeLed);
            processor.getAPVTS().getParameter ("micEnabled")->setValueNotifyingHost (1.0f);
        }
        else
        {
            micBtn.setButtonText ("MIC MUTED");
            micBtn.setColour (juce::ToggleButton::textColourId, juce::Colour (0xffFFB300));
            micBtn.setColour (juce::ToggleButton::tickColourId, juce::Colour (0xffFFB300));
            processor.getAPVTS().getParameter ("micEnabled")->setValueNotifyingHost (0.0f);
        }
    };
    addAndMakeVisible (micBtn);

    limiterLedLabel.setText ("LIMITER", juce::dontSendNotification);
    limiterLedLabel.setJustificationType (juce::Justification::centred);
    limiterLedLabel.setColour (juce::Label::textColourId, juce::Colour (0xffFF3B5C).withAlpha (0.3f));
    limiterLedLabel.setFont (juce::Font (10.0f, juce::Font::bold));
    addAndMakeVisible (limiterLedLabel);

    signalLedLabel.setText ("SIGNAL", juce::dontSendNotification);
    signalLedLabel.setJustificationType (juce::Justification::centred);
    signalLedLabel.setColour (juce::Label::textColourId, accent.withAlpha (0.3f));
    signalLedLabel.setFont (juce::Font (10.0f, juce::Font::bold));
    addAndMakeVisible (signalLedLabel);

    addAndMakeVisible (routingDisplay);

    // ---------- Level meters ----------
    inputMeterLabel.setText ("INPUT", juce::dontSendNotification);
    inputMeterLabel.setJustificationType (juce::Justification::centred);
    inputMeterLabel.setColour (juce::Label::textColourId, accent);
    inputMeterLabel.setFont (juce::Font (10.0f, juce::Font::bold));
    addAndMakeVisible (inputMeterLabel);
    addAndMakeVisible (inputMeter);

    outputMeterLabel.setText ("OUTPUT", juce::dontSendNotification);
    outputMeterLabel.setJustificationType (juce::Justification::centred);
    outputMeterLabel.setColour (juce::Label::textColourId, accent);
    outputMeterLabel.setFont (juce::Font (10.0f, juce::Font::bold));
    addAndMakeVisible (outputMeterLabel);
    addAndMakeVisible (outputMeter);

    // ---------- Macro layer ----------
    setupMacros();

    // ---------- Delay A ----------
    delayAModeBox.addItemList ({ "Digital", "Analog", "Tape", "Echo", "Liquid",
                                 "Rainbow", "Crystal", "Low-Bit", "Fuzzy" }, 1);
    styleCombo (delayAModeBox);
    delayAModeBox.setTooltip ("Delay A algorithm / character");
    addAndMakeVisible (delayAModeBox);

    delayASubdivBox.addItemList ({ "1/1", "1/1d", "1/2t", "1/2", "1/2d", "1/4t",
                                   "1/4", "1/4d", "1/8t", "1/8", "1/8d", "1/16t",
                                   "1/16", "1/16d", "1/32" }, 1);
    delayASubdivBox.setSelectedId (7, juce::dontSendNotification);
    styleCombo (delayASubdivBox);
    delayASubdivBox.setTooltip ("Delay A tempo subdivision");
    addAndMakeVisible (delayASubdivBox);

    styleKnob (delayATimeKnob, 0.30f); delayATimeKnob.setRange (0.0f, 1.0f, 0.001f);
    styleKnob (delayAFbKnob, 0.45f);   delayAFbKnob.setRange (0.0f, 1.0f, 0.01f);
    styleKnob (delayAToneKnob, 0.5f);  delayAToneKnob.setRange (0.0f, 1.0f, 0.01f);
    styleKnob (delayAMixKnob, 0.28f);  delayAMixKnob.setRange (0.0f, 1.0f, 0.01f);
    addAndMakeVisible (delayATimeKnob);
    addAndMakeVisible (delayAFbKnob);
    addAndMakeVisible (delayAToneKnob);
    addAndMakeVisible (delayAMixKnob);

    styleToggle (delayAPingPongBtn, "PING-PONG", activeLed);
    delayAPingPongBtn.setTooltip ("Delay A stereo ping-pong");
    addAndMakeVisible (delayAPingPongBtn);
    styleToggle (delayAFreezeBtn, "FREEZE", freezeLed);
    delayAFreezeBtn.setTooltip ("Delay A freeze buffer");
    addAndMakeVisible (delayAFreezeBtn);
    styleToggle (delayAToneHPBtn, "HPF", activeLed);
    delayAToneHPBtn.setTooltip ("Delay A tone: LPF / HPF");
    addAndMakeVisible (delayAToneHPBtn);

    styleKnob (delayAP1Knob, 0.5f); delayAP1Knob.setRange (0.0f, 1.0f, 0.01f);
    styleKnob (delayAP2Knob, 0.5f); delayAP2Knob.setRange (0.0f, 1.0f, 0.01f);
    addAndMakeVisible (delayAP1Knob);
    addAndMakeVisible (delayAP2Knob);

    styleLabel (delayATimeLabel, "TIME", accent);
    styleLabel (delayAFbLabel, "FBACK", accent);
    styleLabel (delayAToneLabel, "TONE", accent);
    styleLabel (delayAMixLabel, "MIX", accent);
    addAndMakeVisible (delayATimeLabel);
    addAndMakeVisible (delayAFbLabel);
    addAndMakeVisible (delayAToneLabel);
    addAndMakeVisible (delayAMixLabel);

    // ---------- Delay B ----------
    delayBModeBox.addItemList ({ "Digital", "Analog", "Tape", "Real", "Dyna",
                                 "Galaxy", "Mod", "Tri-Mod", "Mod-Inv" }, 1);
    styleCombo (delayBModeBox);
    delayBModeBox.setTooltip ("Delay B algorithm / character");
    addAndMakeVisible (delayBModeBox);

    delayBSubdivBox.addItemList ({ "1/1", "1/1d", "1/2t", "1/2", "1/2d", "1/4t",
                                   "1/4", "1/4d", "1/8t", "1/8", "1/8d", "1/16t",
                                   "1/16", "1/16d", "1/32" }, 1);
    delayBSubdivBox.setSelectedId (7, juce::dontSendNotification);
    styleCombo (delayBSubdivBox);
    delayBSubdivBox.setTooltip ("Delay B tempo subdivision");
    addAndMakeVisible (delayBSubdivBox);

    styleKnob (delayBTimeKnob, 0.45f); delayBTimeKnob.setRange (0.0f, 1.0f, 0.001f);
    styleKnob (delayBFbKnob, 0.48f);   delayBFbKnob.setRange (0.0f, 1.0f, 0.01f);
    styleKnob (delayBToneKnob, 0.5f);  delayBToneKnob.setRange (0.0f, 1.0f, 0.01f);
    styleKnob (delayBMixKnob, 0.35f);  delayBMixKnob.setRange (0.0f, 1.0f, 0.01f);
    addAndMakeVisible (delayBTimeKnob);
    addAndMakeVisible (delayBFbKnob);
    addAndMakeVisible (delayBToneKnob);
    addAndMakeVisible (delayBMixKnob);

    styleToggle (delayBPingPongBtn, "PING-PONG", activeLed);
    delayBPingPongBtn.setTooltip ("Delay B stereo ping-pong");
    addAndMakeVisible (delayBPingPongBtn);
    styleToggle (delayBFreezeBtn, "FREEZE", freezeLed);
    delayBFreezeBtn.setTooltip ("Delay B freeze buffer");
    addAndMakeVisible (delayBFreezeBtn);
    styleToggle (delayBToneHPBtn, "HPF", activeLed);
    delayBToneHPBtn.setTooltip ("Delay B tone: LPF / HPF");
    addAndMakeVisible (delayBToneHPBtn);

    styleKnob (delayBP1Knob, 0.5f); delayBP1Knob.setRange (0.0f, 1.0f, 0.01f);
    styleKnob (delayBP2Knob, 0.5f); delayBP2Knob.setRange (0.0f, 1.0f, 0.01f);
    addAndMakeVisible (delayBP1Knob);
    addAndMakeVisible (delayBP2Knob);

    styleLabel (delayBTimeLabel, "TIME", accent);
    styleLabel (delayBFbLabel, "FBACK", accent);
    styleLabel (delayBToneLabel, "TONE", accent);
    styleLabel (delayBMixLabel, "MIX", accent);
    addAndMakeVisible (delayBTimeLabel);
    addAndMakeVisible (delayBFbLabel);
    addAndMakeVisible (delayBToneLabel);
    addAndMakeVisible (delayBMixLabel);

    // ---------- Reverb ----------
    reverbModeBox.addItemList ({ "Room", "Hall", "Plate", "Dist-Verb", "FL-Verb",
                                 "Filter", "Reverse", "Spring", "Mod" }, 1);
    reverbModeBox.setSelectedId (2, juce::dontSendNotification);
    styleCombo (reverbModeBox);
    reverbModeBox.setTooltip ("Reverb algorithm / mode");
    addAndMakeVisible (reverbModeBox);

    styleKnob (reverbPreDelayKnob, 65.0f); reverbPreDelayKnob.setRange (0.0f, 250.0f, 1.0f);
    styleKnob (reverbShimmerKnob, 0.32f);  reverbShimmerKnob.setRange (0.0f, 1.0f, 0.01f);
    styleKnob (reverbDecayKnob, 0.65f);    reverbDecayKnob.setRange (0.0f, 1.0f, 0.01f);
    styleKnob (reverbToneKnob, 0.75f);     reverbToneKnob.setRange (0.0f, 1.0f, 0.01f);
    styleKnob (reverbMixKnob, 0.45f);      reverbMixKnob.setRange (0.0f, 1.0f, 0.01f);
    addAndMakeVisible (reverbPreDelayKnob);
    addAndMakeVisible (reverbShimmerKnob);
    addAndMakeVisible (reverbDecayKnob);
    addAndMakeVisible (reverbToneKnob);
    addAndMakeVisible (reverbMixKnob);

    styleToggle (reverbToneHPBtn, "HPF", activeLed);
    reverbToneHPBtn.setTooltip ("Reverb tone: LPF / HPF");
    addAndMakeVisible (reverbToneHPBtn);
    styleToggle (reverbFreezeBtn, "FREEZE", freezeLed);
    reverbFreezeBtn.setTooltip ("Reverb freeze buffer");
    addAndMakeVisible (reverbFreezeBtn);

    styleKnob (reverbP1Knob, 0.5f); reverbP1Knob.setRange (0.0f, 1.0f, 0.01f);
    styleKnob (reverbP2Knob, 0.5f); reverbP2Knob.setRange (0.0f, 1.0f, 0.01f);
    addAndMakeVisible (reverbP1Knob);
    addAndMakeVisible (reverbP2Knob);

    // ---------- Vocal pre / Global / Ducker ----------
    styleKnob (vocalHpfKnob, 95.0f);  vocalHpfKnob.setRange (20.0f, 250.0f, 1.0f);
    styleKnob (vocalCompKnob, 0.40f); vocalCompKnob.setRange (0.0f, 1.0f, 0.01f);
    styleKnob (vocalDeEssKnob, 0.55f); vocalDeEssKnob.setRange (0.0f, 1.0f, 0.01f);
    addAndMakeVisible (vocalHpfKnob);
    addAndMakeVisible (vocalCompKnob);
    addAndMakeVisible (vocalDeEssKnob);

    styleToggle (eqOnBtn, "EQ ON", activeLed);
    eqOnBtn.setTooltip ("Global 3-band EQ on/off");
    addAndMakeVisible (eqOnBtn);

    styleKnob (duckerAmtKnob, 0.35f); duckerAmtKnob.setRange (0.0f, 1.0f, 0.01f);
    styleKnob (duckerRelKnob, 220.0f); duckerRelKnob.setRange (20.0f, 1000.0f, 1.0f);
    addAndMakeVisible (duckerAmtKnob);
    addAndMakeVisible (duckerRelKnob);

    grMeterLabel.setText ("GR: 0.0 dB", juce::dontSendNotification);
    grMeterLabel.setJustificationType (juce::Justification::centred);
    grMeterLabel.setColour (juce::Label::textColourId, activeLed);
    grMeterLabel.setTooltip ("Wet ducker gain reduction");
    addAndMakeVisible (grMeterLabel);

    styleKnob (masterMixKnob, 1.0f); masterMixKnob.setRange (0.0f, 1.0f, 0.01f);
    styleKnob (inputTrimKnob, 1.0f);  inputTrimKnob.setRange (0.0f, 1.0f, 0.01f);
    styleKnob (outputTrimKnob, 1.0f); outputTrimKnob.setRange (0.0f, 1.0f, 0.01f);
    addAndMakeVisible (masterMixKnob);
    addAndMakeVisible (inputTrimKnob);
    addAndMakeVisible (outputTrimKnob);

    // ---------- Footswitches ----------
    styleToggle (fs1Btn, "DELAY A", activeLed);
    fs1Btn.setTooltip ("Footswitch 1: Delay A on/off + freeze");
    addAndMakeVisible (fs1Btn);
    styleToggle (fs2Btn, "DELAY B", activeLed);
    fs2Btn.setTooltip ("Footswitch 2: Delay B on/off + tap");
    addAndMakeVisible (fs2Btn);
    styleToggle (fs3Btn, "REVERB", activeLed);
    fs3Btn.setTooltip ("Footswitch 3: Reverb on/off + looper");
    addAndMakeVisible (fs3Btn);

    // ---------- Looper Transport ----------
    styleToggle (looperRecordBtn, "REC", freezeLed);
    looperRecordBtn.setTooltip ("Record / Overdub (CC 27)");
    addAndMakeVisible (looperRecordBtn);

    styleToggle (looperPlayBtn, "PLAY", activeLed);
    looperPlayBtn.setTooltip ("Play loop (CC 28)");
    addAndMakeVisible (looperPlayBtn);

    styleToggle (looperStopBtn, "STOP", freezeLed);
    looperStopBtn.setTooltip ("Stop loop (CC 29)");
    addAndMakeVisible (looperStopBtn);

    styleToggle (looperClearBtn, "CLEAR", freezeLed);
    looperClearBtn.setTooltip ("Clear loop buffer (CC 30)");
    addAndMakeVisible (looperClearBtn);

    styleToggle (looperHalfSpeedBtn, "1/2 SPEED", activeLed);
    looperHalfSpeedBtn.setTooltip ("Half-speed playback (CC 31)");
    addAndMakeVisible (looperHalfSpeedBtn);

    styleToggle (looperReverseBtn, "REVERSE", activeLed);
    looperReverseBtn.setTooltip ("Reverse playback (CC 32)");
    addAndMakeVisible (looperReverseBtn);

    styleKnob (looperLevelKnob, 0.75f); looperLevelKnob.setRange (0.0f, 1.0f, 0.01f);
    looperLevelKnob.setTooltip ("Loop level (CC 45)");
    addAndMakeVisible (looperLevelKnob);

    looperLevelLabel.setText ("LEVEL", juce::dontSendNotification);
    looperLevelLabel.setJustificationType (juce::Justification::centred);
    looperLevelLabel.setColour (juce::Label::textColourId, accent);
    looperLevelLabel.setFont (juce::Font (11.0f));
    addAndMakeVisible (looperLevelLabel);

    // ---------- Attachments ----------
    auto addSlider = [&] (juce::Slider& s, const juce::String& id) {
        sliderAttachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>
            (processor.getAPVTS(), id, s));
    };
    auto addCombo = [&] (juce::ComboBox& c, const juce::String& id) {
        comboAttachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>
            (processor.getAPVTS(), id, c));
    };
    auto addButton = [&] (juce::ToggleButton& b, const juce::String& id) {
        buttonAttachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>
            (processor.getAPVTS(), id, b));
    };

    // Delay A
    addSlider (delayATimeKnob, "delayATimeKnob");
    addSlider (delayAFbKnob, "delayAFeedback");
    addSlider (delayAToneKnob, "delayATone");
    addSlider (delayAMixKnob, "delayAMix");
    addButton (delayAPingPongBtn, "delayAPingPong");
    addButton (delayAFreezeBtn, "delayAFreeze");
    addButton (delayAToneHPBtn, "delayAToneHP");
    addSlider (delayAP1Knob, "delayAP1");
    addSlider (delayAP2Knob, "delayAP2");
    addCombo (delayAModeBox, "delayAType");
    addCombo (delayASubdivBox, "delayATempo");

    // Delay B
    addSlider (delayBTimeKnob, "delayBTimeKnob");
    addSlider (delayBFbKnob, "delayBFeedback");
    addSlider (delayBToneKnob, "delayBTone");
    addSlider (delayBMixKnob, "delayBMix");
    addButton (delayBPingPongBtn, "delayBPingPong");
    addButton (delayBFreezeBtn, "delayBFreeze");
    addButton (delayBToneHPBtn, "delayBToneHP");
    addSlider (delayBP1Knob, "delayBP1");
    addSlider (delayBP2Knob, "delayBP2");
    addCombo (delayBModeBox, "delayBType");
    addCombo (delayBSubdivBox, "delayBTempo");

    // Reverb
    addSlider (reverbPreDelayKnob, "reverbPreDelay");
    addSlider (reverbShimmerKnob, "reverbShimmer");
    addSlider (reverbDecayKnob, "reverbDecay");
    addSlider (reverbToneKnob, "reverbTone");
    addSlider (reverbMixKnob, "reverbMix");
    addButton (reverbToneHPBtn, "reverbToneHP");
    addButton (reverbFreezeBtn, "reverbFreeze");
    addSlider (reverbP1Knob, "reverbP1");
    addSlider (reverbP2Knob, "reverbP2");
    addCombo (reverbModeBox, "reverbType");

    // Global
    addSlider (vocalHpfKnob, "vocalHpfFreq");
    addSlider (vocalCompKnob, "vocalCompAmt");
    addSlider (vocalDeEssKnob, "vocalDeEssAmt");
    addSlider (duckerAmtKnob, "duckerAmt");
    addSlider (duckerRelKnob, "duckerRel");
    addSlider (masterMixKnob, "masterMix");
    addSlider (inputTrimKnob, "inputLevel");
    addSlider (outputTrimKnob, "outputLevel");
    addButton (eqOnBtn, "eqOn");
    addButton (trailBtn, "trailOn");
    addButton (mergeBtn, "mergeOn");
    addButton (killDryBtn, "killDry");

    // Looper
    addButton (looperRecordBtn, "looperRecord");
    addButton (looperPlayBtn, "looperPlay");
    addButton (looperStopBtn, "looperStop");
    addButton (looperClearBtn, "looperClear");
    addButton (looperHalfSpeedBtn, "looperHalfSpeed");
    addButton (looperReverseBtn, "looperReverse");
    addSlider (looperLevelKnob, "looperLevel");

    startTimerHz (30);
    

    // Throttled timer: update visualizer GR meter at max 10Hz to reduce UI overhead
    timerIntervalMs = 100;  // 10 Hz max
}

PluginEditor::~PluginEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

bool PluginEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& f : files)
    {
        auto ext = juce::File (f).getFileExtension().toLowerCase();
        if (ext == ".wav" || ext == ".aiff" || ext == ".aif" || ext == ".mp3")
            return true;
    }
    return false;
}

void PluginEditor::filesDropped (const juce::StringArray& files, int /*x*/, int /*y*/)
{
    for (const auto& f : files)
    {
        auto ext = juce::File (f).getFileExtension().toLowerCase();
        if (ext == ".wav" || ext == ".aiff" || ext == ".aif" || ext == ".mp3")
        {
            processor.getTestAudition().loadFile (juce::File (f));
            testFileName = juce::File (f).getFileNameWithoutExtension();
            testBtn.setButtonText (testFileName.isEmpty() ? "CLAP (Drop WAV)" : testFileName);
            return;
        }
    }
}

//==============================================================================
void PluginEditor::styleKnob (ResetSlider& s, float def)
{
    s.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    s.setDefaultValue (def);
    s.setValue (def, juce::dontSendNotification);
}

void PluginEditor::styleCombo (juce::ComboBox& c)
{
    c.setColour (juce::ComboBox::backgroundColourId, panel);
    c.setColour (juce::ComboBox::outlineColourId, border);
    c.setColour (juce::ComboBox::textColourId, iceWhite);
    c.setColour (juce::ComboBox::buttonColourId, border);
    c.setJustificationType (juce::Justification::centred);
}

void PluginEditor::styleToggle (juce::ToggleButton& b, const juce::String& text, juce::Colour led)
{
    b.setButtonText (text);
    b.setColour (juce::ToggleButton::textColourId, iceWhite);
    b.setColour (juce::ToggleButton::tickColourId, led);
    b.setColour (juce::ToggleButton::tickDisabledColourId, led.withAlpha (0.3f));
}

void PluginEditor::styleLabel (juce::Label& l, const juce::String& text, juce::Colour colour)
{
    l.setText (text, juce::dontSendNotification);
    l.setJustificationType (juce::Justification::centred);
    l.setColour (juce::Label::textColourId, colour);
}

//==============================================================================
void PluginEditor::setupMacros()
{
    const juce::String names[5] = { "AMBIENCE", "TEXTURE", "DEPTH", "MOTION", "FEEDBACK" };

    macroMap[0] = { // AMBIENCE — wash & space
        { "reverbMix",     0.15f, 0.85f },
        { "delayAMix",     0.10f, 0.55f },
        { "delayBMix",     0.10f, 0.55f },
        { "reverbPreDelay",30.0f, 150.0f },
        { "reverbDecay",   0.35f, 0.90f }
    };
    macroMap[1] = { // TEXTURE — grit & tone
        { "delayATone",    0.25f, 0.85f },
        { "delayBTone",    0.25f, 0.85f },
        { "reverbTone",    0.40f, 0.95f },
        { "reverbShimmer", 0.00f, 0.70f }
    };
    macroMap[2] = { // DEPTH — time & distance
        { "delayATimeKnob",0.10f, 0.75f },
        { "delayBTimeKnob",0.15f, 0.85f },
        { "reverbPreDelay",20.0f, 140.0f }
    };
    macroMap[3] = { // MOTION — modulation & width
        { "reverbShimmer", 0.00f, 0.80f },
        { "delayAP1",      0.20f, 0.95f },
        { "delayBP2",      0.20f, 0.95f },
        { "delayAPingPong",0.00f, 1.00f },
        { "delayBPingPong",0.00f, 1.00f }
    };
    macroMap[4] = { // FEEDBACK — regeneration
        { "delayAFeedback",0.15f, 0.90f },
        { "delayBFeedback",0.15f, 0.90f },
        { "reverbDecay",   0.35f, 0.95f }
    };

    for (int i = 0; i < 5; ++i)
    {
        auto& k = macroKnobs[i];
        k.setRange (0.0f, 1.0f, 0.001f);
        k.setValue (0.5f, juce::dontSendNotification);
        k.setDefaultValue (0.5f);
        k.setSliderStyle (juce::Slider::RotaryVerticalDrag);
        k.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        k.setTooltip ("MACRO — " + names[i] + " character control");
        addAndMakeVisible (k);

        auto& l = macroLabels[i];
        l.setText (names[i], juce::dontSendNotification);
        l.setJustificationType (juce::Justification::centred);
        l.setColour (juce::Label::textColourId, accent);
        l.setFont (juce::Font (11.0f, juce::Font::bold));
        addAndMakeVisible (l);

        // Macro knob drives its parameter cluster directly.
        k.onValueChange = [this, i] { macroChanged (i); };
    }
}

void PluginEditor::macroChanged (int index)
{
    const float pos = macroKnobs[index].getValue();
    auto& targets = macroMap[index];
    for (const auto& t : targets)
    {
        if (auto* p = processor.getAPVTS().getParameter (t.paramId))
        {
            const float v = t.lo + pos * (t.hi - t.lo);
            if (auto* bp = dynamic_cast<juce::AudioParameterBool*> (p))
                bp->setValueNotifyingHost (v > 0.5f);
            else
                p->setValueNotifyingHost (v);
        }
    }
}

//==============================================================================
void PluginEditor::layoutTestStrip (juce::Rectangle<int> area, int /*fullW*/, int /*fullH*/)
{
    auto inner = area.reduced (4);
    const int h = inner.getHeight();
    const int btnW = 110;

    // Test button (left)
    testBtn.setBounds (inner.removeFromLeft (btnW).reduced (0, 2));
    testBtn.setBounds (testBtn.getBounds().withHeight (h - 4));

    // Loop toggle
    testLoopBtn.setBounds (inner.removeFromLeft (60).reduced (0, 2));
    testLoopBtn.setBounds (testLoopBtn.getBounds().withHeight (h - 4));

    inner.removeFromLeft (8);

    // Mic toggle
    micBtn.setBounds (inner.removeFromLeft (80).reduced (0, 2));
    micBtn.setBounds (micBtn.getBounds().withHeight (h - 4));

    inner.removeFromLeft (8);

    // Limiter LED (right)
    limiterLedLabel.setBounds (inner.removeFromLeft (70).reduced (0, 2));

    inner.removeFromLeft (8);

    // Signal LED (far right)
    signalLedLabel.setBounds (inner.reduced (0, 2));
}

//==============================================================================
void PluginEditor::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    juce::ColourGradient grad (bgStart, bounds.getTopLeft(), bgEnd, bounds.getBottomRight(), true);
    g.setGradientFill (grad);
    g.fillAll();  // Fill with the gradient

    g.setColour (panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (4.0f), 10.0f);
    g.setColour (border);
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (4.0f), 10.0f, 1.5f);
}

void PluginEditor::resized()
{
    auto area = getLocalBounds().reduced (10);

    // 1. Top Header Bar (60px)
    auto header = area.removeFromTop (60);

    // Preset dropdown on left
    presetBox.setBounds (header.removeFromLeft (230).reduced (4));

    // RoutingDisplay LCD in center
    routingDisplay.setBounds (header.removeFromRight (header.getWidth() - 340).reduced (6));

    // Global toggles on right
    const int btnW = header.getWidth() / 3;
    trailBtn.setBounds (header.removeFromLeft (btnW).reduced (2));
    killDryBtn.setBounds (header.removeFromLeft (btnW).reduced (2));
    mergeBtn.setBounds (header.reduced (2));

    area.removeFromTop (8);

    // 2. Test & Safety Strip (32px)
    auto testStrip = area.removeFromTop (32);
    layoutTestStrip (testStrip, getWidth(), getHeight());

    area.removeFromTop (4);

    // 3. Bottom Macro Performance Dock (115px)
    auto macroDock = area.removeFromBottom (115);
    auto macroInner = macroDock.reduced (14, 26);
    macroInner.removeFromTop (10);
    const int mW = macroInner.getWidth() / 5;
    for (int i = 0; i < 5; ++i)
        macroKnobs[i].setBounds (macroInner.removeFromLeft (mW).reduced (16, 0));

    area.removeFromBottom (8);

    // 3. Main 4-Column Workspace: Delay A | Delay B | Shimmer Reverb | Vocal & Master
    const int totalW = area.getWidth();
    const int gap = 8;
    const int colW = (totalW - gap * 3) / 4;

    auto delayACol = area.removeFromLeft (colW);
    area.removeFromLeft (gap);
    auto delayBCol = area.removeFromLeft (colW);
    area.removeFromLeft (gap);
    auto reverbCol = area.removeFromLeft (colW);
    area.removeFromLeft (gap);
    auto masterCol = area;

    // --- Delay A Column ---
    {
        auto inner = delayACol.reduced (8, 8);
        inner.removeFromTop (2);
        delayAModeBox.setBounds (inner.removeFromTop (24));
        delayASubdivBox.setBounds (inner.removeFromTop (24));
        inner.removeFromTop (6);
        const int kw = inner.getWidth() / 4;
        delayATimeKnob.setBounds (inner.removeFromLeft (kw).reduced (2));
        delayAFbKnob.setBounds   (inner.removeFromLeft (kw).reduced (2));
        delayAToneKnob.setBounds (inner.removeFromLeft (kw).reduced (2));
        delayAMixKnob.setBounds  (inner.removeFromLeft (kw).reduced (2));
        inner.removeFromTop (4);
        delayAPingPongBtn.setBounds (inner.removeFromTop (26).reduced (2));
        delayAFreezeBtn.setBounds   (inner.removeFromTop (26).reduced (2));
        delayAToneHPBtn.setBounds   (inner.removeFromTop (26).reduced (2));
        inner.removeFromTop (4);
        delayAP1Knob.setBounds (inner.removeFromTop (inner.getHeight() / 2).reduced (2));
        delayAP2Knob.setBounds (inner.reduced (2));
    }

    // --- Delay B Column ---
    {
        auto inner = delayBCol.reduced (8, 8);
        inner.removeFromTop (2);
        delayBModeBox.setBounds (inner.removeFromTop (24));
        delayBSubdivBox.setBounds (inner.removeFromTop (24));
        inner.removeFromTop (6);
        const int kw = inner.getWidth() / 4;
        delayBTimeKnob.setBounds (inner.removeFromLeft (kw).reduced (2));
        delayBFbKnob.setBounds   (inner.removeFromLeft (kw).reduced (2));
        delayBToneKnob.setBounds (inner.removeFromLeft (kw).reduced (2));
        delayBMixKnob.setBounds  (inner.removeFromLeft (kw).reduced (2));
        inner.removeFromTop (4);
        delayBPingPongBtn.setBounds (inner.removeFromTop (26).reduced (2));
        delayBFreezeBtn.setBounds   (inner.removeFromTop (26).reduced (2));
        delayBToneHPBtn.setBounds   (inner.removeFromTop (26).reduced (2));
        inner.removeFromTop (4);
        delayBP1Knob.setBounds (inner.removeFromTop (inner.getHeight() / 2).reduced (2));
        delayBP2Knob.setBounds (inner.reduced (2));
    }

    // --- Shimmer Reverb Column ---
    {
        auto inner = reverbCol.reduced (8, 8);
        inner.removeFromTop (2);
        reverbModeBox.setBounds (inner.removeFromTop (24));
        inner.removeFromTop (6);
        const int kw = inner.getWidth() / 5;
        reverbPreDelayKnob.setBounds (inner.removeFromLeft (kw).reduced (2));
        reverbShimmerKnob.setBounds  (inner.removeFromLeft (kw).reduced (2));
        reverbDecayKnob.setBounds    (inner.removeFromLeft (kw).reduced (2));
        reverbToneKnob.setBounds     (inner.removeFromLeft (kw).reduced (2));
        reverbMixKnob.setBounds      (inner.removeFromLeft (kw).reduced (2));
        inner.removeFromTop (4);
        reverbToneHPBtn.setBounds (inner.removeFromTop (26).reduced (2));
        reverbFreezeBtn.setBounds (inner.removeFromTop (26).reduced (2));
        inner.removeFromTop (4);
        reverbP1Knob.setBounds (inner.removeFromTop (inner.getHeight() / 2).reduced (2));
        reverbP2Knob.setBounds (inner.reduced (2));
    }

    // --- Vocal Pre-FX / Ducker / Master / Meters Column ---
    {
        auto inner = masterCol.reduced (8, 8);
        inner.removeFromTop (2);
        vocalHpfKnob.setBounds (inner.removeFromTop (26).reduced (2));
        vocalCompKnob.setBounds (inner.removeFromTop (26).reduced (2));
        vocalDeEssKnob.setBounds (inner.removeFromTop (26).reduced (2));
        inner.removeFromTop (6);
        duckerAmtKnob.setBounds (inner.removeFromTop (26).reduced (2));
        duckerRelKnob.setBounds (inner.removeFromTop (26).reduced (2));
        inner.removeFromTop (6);
        masterMixKnob.setBounds (inner.removeFromTop (26).reduced (2));
        inputTrimKnob.setBounds  (inner.removeFromTop (26).reduced (2));
        outputTrimKnob.setBounds (inner.removeFromTop (26).reduced (2));
        inner.removeFromTop (6);
        eqOnBtn.setBounds (inner.removeFromTop (26).reduced (2));

        // Stereo VU meters on right side of master column
        auto meterStrip = inner.removeFromRight (20);
        inputMeter.setBounds  (meterStrip.removeFromLeft (14).reduced (0, 4));
        meterStrip.removeFromLeft (4);
        outputMeter.setBounds (meterStrip.reduced (0, 4));
    }
}

//==============================================================================
void PluginEditor::timerCallback()
{
    const float gr = processor.getGainReductionDb();
    grMeterLabel.setText ("GR: " + juce::String (gr, 1) + " dB", juce::dontSendNotification);

    // Input/output level meters (with peak decay)
    const float inLevel  = processor.getInputLevel();
    const float outLevel = processor.getOutputLevel();

    inputPeakEnv  = std::max (inputPeakEnv  * 0.92f, inLevel);
    outputPeakEnv = std::max (outputPeakEnv * 0.92f, outLevel);

    inputMeter.setLevel (inLevel);
    inputMeter.setPeak  (inputPeakEnv);
    outputMeter.setLevel (outLevel);
    outputMeter.setPeak (outputPeakEnv);

    // Drive routing visualizer from ducker activity
    const float activity = juce::jlimit (0.0f, 1.0f, juce::jmap (gr, -40.0f, 0.0f, 0.0f, 1.0f));
    routingDisplay.setActivity (activity);
    routingDisplay.advanceAnimation (1.0f / 30.0f);

    // Limiter LED indicator
    const float limGR = processor.getLimiterReductionDb();
    if (limGR < -0.5f)
    {
        limiterLedLabel.setColour (juce::Label::textColourId, juce::Colour (0xffFF3B5C));
        limiterLedLabel.setText ("LIMIT! " + juce::String (limGR, 1) + " dB", juce::dontSendNotification);
    }
    else
    {
        limiterLedLabel.setColour (juce::Label::textColourId, juce::Colour (0xffFF3B5C).withAlpha (0.3f));
        limiterLedLabel.setText ("LIMITER", juce::dontSendNotification);
    }

    // Signal LED indicator
    const float sigLevel = juce::jmax (inLevel, outLevel);
    if (sigLevel > 0.01f)
    {
        signalLedLabel.setColour (juce::Label::textColourId, juce::Colour (0xff00FF88));
        signalLedLabel.setText ("SIGNAL: " + juce::String (sigLevel * 100.0f, 0) + "%", juce::dontSendNotification);
    }
    else
    {
        signalLedLabel.setColour (juce::Label::textColourId, accent.withAlpha (0.3f));
        signalLedLabel.setText ("SIGNAL: --", juce::dontSendNotification);
    }
}

} // namespace OceanVoice
