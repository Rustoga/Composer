#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <cmath>

namespace OceanVoice {

//==============================================================================
PluginProcessor::PluginProcessor()
    : apvts (*this, nullptr, "Parameters", createParameterLayout())
{
    // Collect parameter IDs for index-based access
    auto& state = apvts.state;
    for (int i = 0; i < state.getNumChildren(); ++i)
        parameterIDs.push_back (state.getChild (i).getProperty (juce::Identifier ("id")).toString());

    // Register as APVTS listener so UI knob moves update DSP engines in real time
    for (const auto& id : parameterIDs)
        apvts.addParameterListener (id, this);
}

PluginProcessor::~PluginProcessor()
{
    for (const auto& id : parameterIDs)
        apvts.removeParameterListener (id, this);
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout
PluginProcessor::createParameterLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> params;

    auto floatParam = [&] (const String& id, const String& name,
                           NormalisableRange<float> range, float def)
    {
        params.push_back (std::make_unique<AudioParameterFloat> (id, name, range, def));
        return params.back().get();
    };

    auto boolParam = [&] (const String& id, const String& name, bool def)
    {
        params.push_back (std::make_unique<AudioParameterBool> (id, name, def));
        return params.back().get();
    };

    auto intParam = [&] (const String& id, const String& name,
                         int min, int max, int def)
    {
        params.push_back (std::make_unique<AudioParameterInt> (id, name, min, max, def));
        return params.back().get();
    };

    // ---------- Global ----------
    inputTrimParam  = floatParam ("inputLevel",  "Input Level",
                                  NormalisableRange<float> (0.0f, 1.0f, 0.01f), 1.0f);
    outputTrimParam = floatParam ("outputLevel", "Output Level",
                                  NormalisableRange<float> (0.0f, 1.0f, 0.01f), 1.0f);
    masterMixParam  = floatParam ("masterMix",   "Master Mix",
                                  NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.55f);
    killDryParam    = boolParam  ("killDry",      "Kill Dry", false);
    micEnabledParam = boolParam  ("micEnabled",    "Mic Input",  true);

    // ---------- Vocal Pre-FX ----------
    floatParam ("vocalHpfFreq",   "Vocal HPF",  NormalisableRange<float> (20.0f, 250.0f, 1.0f), 95.0f);
    floatParam ("vocalCompAmt",   "Vocal Comp", NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.40f);
    floatParam ("vocalDeEssAmt",  "Vocal De-Ess", NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.55f);

    // ---------- Delay A ----------
    boolParam  ("delayAOn",      "Delay A On",   true);
    intParam   ("delayAType",    "Delay A Type", 0, 14, 0);
    floatParam ("delayAFeedback","Delay A Feedback", NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.45f);
    floatParam ("delayATimeKnob","Delay A Time", NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.30f);
    floatParam ("delayATone",    "Delay A Tone", NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.5f);
    boolParam  ("delayAToneHP",  "Delay A Tone HPF", false);
    floatParam ("delayAMix",     "Delay A Mix",  NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.35f);
    boolParam  ("delayAPingPong","Delay A Ping-Pong", false);
    boolParam  ("delayAFreeze",  "Delay A Freeze", false);
    intParam   ("delayATempo",   "Delay A Subdivision", 0, 14, 6);
    floatParam ("delayAP1",      "Delay A P1",   NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.5f);
    floatParam ("delayAP2",      "Delay A P2",   NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.5f);

    // ---------- Delay B ----------
    boolParam  ("delayBOn",      "Delay B On",   true);
    intParam   ("delayBType",    "Delay B Type", 0, 14, 0);
    floatParam ("delayBFeedback","Delay B Feedback", NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.45f);
    floatParam ("delayBTimeKnob","Delay B Time", NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.45f);
    floatParam ("delayBTone",    "Delay B Tone", NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.5f);
    boolParam  ("delayBToneHP",  "Delay B Tone HPF", false);
    floatParam ("delayBMix",     "Delay B Mix",  NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.35f);
    boolParam  ("delayBPingPong","Delay B Ping-Pong", false);
    boolParam  ("delayBFreeze",  "Delay B Freeze", false);
    intParam   ("delayBTempo",   "Delay B Subdivision", 0, 14, 6);
    floatParam ("delayBP1",      "Delay B P1",   NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.5f);
    floatParam ("delayBP2",      "Delay B P2",   NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.5f);

    // ---------- Reverb ----------
    boolParam  ("reverbOn",      "Reverb On",   true);
    intParam   ("reverbType",    "Reverb Type", 0, 8, 1);
    floatParam ("reverbShimmer", "Reverb Shimmer", NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.32f);
    floatParam ("reverbDecay",   "Reverb Decay", NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.65f);
    floatParam ("reverbTone",    "Reverb Tone", NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.5f);
    boolParam  ("reverbToneHP",  "Reverb Tone HPF", false);
    floatParam ("reverbMix",     "Reverb Mix",   NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.45f);
    floatParam ("reverbPreDelay","Reverb Pre-Delay", NormalisableRange<float> (0.0f, 250.0f, 1.0f), 65.0f);
    boolParam  ("reverbFreeze",  "Reverb Freeze", false);
    floatParam ("reverbP1",      "Reverb P1",   NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.5f);
    floatParam ("reverbP2",      "Reverb P2",   NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.5f);

    // ---------- Looper ----------
    boolParam  ("looperRecord",  "Looper Record", false);
    boolParam  ("looperPlay",    "Looper Play",   false);
    boolParam  ("looperStop",    "Looper Stop",   false);
    boolParam  ("looperClear",   "Looper Clear",  false);
    boolParam  ("looperHalfSpeed","Looper Half-Speed", false);
    boolParam  ("looperReverse", "Looper Reverse", false);
    floatParam ("looperLevel",   "Looper Level", NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.75f);


    // ---------- Routing ----------
    intParam   ("routingOrder",  "Routing Order", 0, 823542, 0);
    boolParam  ("routingParallel","Parallel Delays", false);

    // ---------- Global EQ ----------
    boolParam  ("eqOn",          "EQ On", true);
    intParam   ("eqLFreq",       "EQ Low Cut", 0, 5, 0);
    floatParam ("eqBass",        "EQ Bass", NormalisableRange<float> (0.0f, 24.0f, 1.0f), 12.0f);
    floatParam ("eqMid",         "EQ Mid", NormalisableRange<float> (0.0f, 24.0f, 1.0f), 12.0f);
    floatParam ("eqTreble",      "EQ Treble", NormalisableRange<float> (0.0f, 24.0f, 1.0f), 12.0f);
    intParam   ("eqHFreq",       "EQ High Cut", 0, 5, 0);

    // ---------- Wet Ducker ----------
    floatParam ("duckerAmt",  "Ducker Amount", NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.35f);
    floatParam ("duckerRel",  "Ducker Release", NormalisableRange<float> (20.0f, 1000.0f, 1.0f), 220.0f);

    // ---------- Trail / Merge ----------
    boolParam  ("trailOn",   "Trail", true);
    boolParam  ("mergeOn",   "Merge", false);

    return { params.begin(), params.end() };
}

//==============================================================================
    void PluginProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
    {
        juce::dsp::ProcessSpec spec { sampleRate, static_cast<juce::uint32> (samplesPerBlock), 2 };

        testAudition.prepare (sampleRate, samplesPerBlock);
        vocalPre.prepare (spec);
        delayA.prepare (spec);
        delayB.prepare (spec);
        reverb.prepare (spec);
        looper.prepare (spec);
        routingMatrix.prepare (spec);

        // Prepare brickwall safety limiter: -0.3 dBFS ceiling, 1ms attack, 60ms release
        brickwallLimiter.prepare (spec);
        brickwallLimiter.setThreshold (juce::Decibels::decibelsToGain (-0.3f));
        brickwallLimiter.setRelease (60.0f);

        // Pre-allocate dryBuffer to avoid heap allocations in processBlock
        dryBuffer.setSize (2, static_cast<int> (spec.maximumBlockSize), false, true, true);

        updateAllParametersFromAPVTS();
        setLatencySamples (0); // zero-latency for live vocal tracking

        currentPresetIndex = 0;
        loadPreset (0);
    }

void PluginProcessor::releaseResources() {}

bool PluginProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Accept Mono->Stereo and Stereo->Stereo (Ableton vocal tracks + returns)
    const auto& in  = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();

    if (in == juce::AudioChannelSet::mono()  && out == juce::AudioChannelSet::stereo()) return true;
    if (in == juce::AudioChannelSet::stereo() && out == juce::AudioChannelSet::stereo()) return true;
    return false;
}

void PluginProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;

    const int totalInputChannels  = getTotalNumInputChannels();
    const int totalOutputChannels = getTotalNumOutputChannels();
    const int numSamples = buffer.getNumSamples();

    // --- Mic Input Mute: zero incoming input when muted ---
    const bool micOn = micEnabled.load();
    if (!micOn)
    {
        for (int ch = 0; ch < totalInputChannels; ++ch)
            buffer.clear (ch, 0, numSamples);
    }

    // --- Measure input level (pre-processing) ---
    float inPeak = 0.0f;
    for (int ch = 0; ch < totalInputChannels; ++ch)
        for (int n = 0; n < numSamples; ++n)
            inPeak = std::max (inPeak, std::abs (buffer.getSample (ch, n)));
    inputLevel.store (juce::jlimit (0.0f, 1.0f, inPeak * 2.0f));

    // --- Host transport / tempo ---
    if (auto* playHead = getPlayHead())
    {
        if (auto pos = playHead->getPosition())
        {
            if (pos->getBpm().hasValue())
                hostBpm = static_cast<float> (*pos->getBpm());
            if (pos->getIsPlaying())
                hostIsPlaying = true;
        }
    }

    // --- MIDI CC handling (MOOER Ocean Machine CC map, channel 1) ---
    for (const auto metadata : midiMessages)
    {
        const auto& msg = metadata.getMessage();
        if (msg.isController() && msg.getChannel() == 1)
            handleMidiCC (msg.getChannel(), msg.getControllerNumber(), msg.getControllerValue());
    }

    // --- Mono-to-stereo expansion (mono vocal -> stereo FX) ---
    if (totalInputChannels == 1 && totalOutputChannels >= 2)
        buffer.copyFrom (1, 0, buffer, 0, 0, numSamples);

    // --- Clear unused output channels ---
    for (int ch = totalInputChannels; ch < totalOutputChannels; ++ch)
        buffer.clear (ch, 0, numSamples);

    // --- Save conditioned dry for master mix blending ---
    // Save dry BEFORE test audition so the clap isn't subtracted out as "wet"
    for (int ch = 0; ch < totalOutputChannels; ++ch)
        dryBuffer.copyFrom (ch, 0, buffer, ch, 0, numSamples);

    // --- Test Audition Engine: built-in clap + drag-drop WAV ---
    // Runs after dryBuffer save so the clap passes through to output
    testAudition.process (buffer);
    masterMix   = masterMixParam  ? masterMixParam->getValue()  : 1.0f;
    killDry     = killDryParam    ? killDryParam->getValue()    : false;
    float inTrim  = inputTrimParam  ? inputTrimParam->getValue()  : 1.0f;
    float outTrim = outputTrimParam ? outputTrimParam->getValue() : 1.0f;

    // Apply input trim
    buffer.applyGain (inTrim);

    // --- Vocal Pre-FX ---
    vocalPre.process (buffer);

    // --- Looper transport handling (must run before routing matrix) ---
    handleLooperTransport();

    // --- Save conditioned dry for master mix blending ---
    // dryBuffer is a class member pre-allocated in prepareToPlay
    // Copy the buffer AFTER vocalPre processing but BEFORE routing matrix effects
    for (int ch = 0; ch < totalOutputChannels; ++ch)
        dryBuffer.copyFrom (ch, 0, buffer, ch, 0, numSamples);

    // --- Routing Matrix (Delay A / Delay B / Reverb / Looper + sidechain ducker) ---
    routingMatrix.setVocalDucker (
        static_cast<float> (apvts.getRawParameterValue ("duckerAmt")->load()),
        static_cast<float> (apvts.getRawParameterValue ("duckerRel")->load())
    );

    routingMatrix.process (
        buffer,
        [&] (juce::AudioBuffer<float>& b) { delayA.process (b); },
        [&] (juce::AudioBuffer<float>& b) { delayB.process (b); },
        [&] (juce::AudioBuffer<float>& b) { reverb.process  (b); },
        [&] (juce::AudioBuffer<float>& b) { looper.process  (b); }
    );

    // --- Extract pure wet from engine output (engines already sum dry+wet internally) ---
    // This avoids double-dry phase cancellation from blending dryBuffer a second time.
    for (int ch = 0; ch < totalOutputChannels; ++ch)
    {
        for (int n = 0; n < numSamples; ++n)
        {
            float processed = buffer.getSample (ch, n);
            float wet = processed - dryBuffer.getSample (ch, n);

            if (killDry)
            {
                // Send/Return mode: output only the wet signal
                buffer.setSample (ch, n, wet);
            }
            else
            {
                // Equal-power dry/wet master blend
                const float dryGain  = std::cos (masterMix * juce::MathConstants<float>::halfPi);
                const float wetGain  = std::sin (masterMix * juce::MathConstants<float>::halfPi);
                buffer.setSample (ch, n, dryBuffer.getSample (ch, n) * dryGain + wet * wetGain);
            }
        }
    }

    // Output trim
    buffer.applyGain (outTrim);

    // --- Brickwall Safety Limiter: -0.3 dBFS ceiling, catches infinite feedback ---
    float limiterInPeak = 0.0f;
    for (int ch = 0; ch < totalOutputChannels; ++ch)
        for (int n = 0; n < numSamples; ++n)
            limiterInPeak = std::max (limiterInPeak, std::abs (buffer.getSample (ch, n)));

    juce::dsp::AudioBlock<float> block (buffer);
    juce::dsp::ProcessContextReplacing<float> ctx (block);
    brickwallLimiter.process (ctx);

    float limiterOutPeak = 0.0f;
    for (int ch = 0; ch < totalOutputChannels; ++ch)
        for (int n = 0; n < numSamples; ++n)
            limiterOutPeak = std::max (limiterOutPeak, std::abs (buffer.getSample (ch, n)));

    limiterGRdB = juce::Decibels::gainToDecibels (limiterOutPeak / (limiterInPeak + 1e-6f));

    // --- Measure output level (post-processing) ---
    float outPeak = 0.0f;
    for (int ch = 0; ch < totalOutputChannels; ++ch)
        for (int n = 0; n < numSamples; ++n)
            outPeak = std::max (outPeak, std::abs (buffer.getSample (ch, n)));
    outputLevel.store (juce::jlimit (0.0f, 1.0f, outPeak * 2.0f));

    // Store GR meter value for editor
    currentGRdB = routingMatrix.getGainReductionDb();
}

//==============================================================================
void PluginProcessor::handleMidiCC (int channel, int ccNumber, int ccValue)
{
    if (channel != 1) return;

    auto setFloatParam = [&] (const juce::String& id, float value01) {
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (value01);
    };
    auto setIntParam = [&] (const juce::String& id, int value) {
        if (auto* p = apvts.getParameter (id))
            dynamic_cast<juce::AudioParameterInt*> (p)->setValueNotifyingHost (value);
    };
    auto setBoolParam = [&] (const juce::String& id, bool on) {
        if (auto* p = apvts.getParameter (id))
            dynamic_cast<juce::AudioParameterBool*> (p)->setValueNotifyingHost (on);
    };

    float v01 = static_cast<float> (ccValue) / 127.0f;

    // Reverb
    if (ccNumber == 23) setBoolParam ("reverbOn", ccValue >= 64);
    else if (ccNumber == 3)  setIntParam  ("reverbType", ccValue);
    else if (ccNumber == 46) setFloatParam ("reverbShimmer", v01);
    else if (ccNumber == 47) setFloatParam ("reverbDecay",   v01);
    else if (ccNumber == 48) setFloatParam ("reverbTone",    v01);
    else if (ccNumber == 49) setFloatParam ("reverbMix",     v01);
    else if (ccNumber == 50) setFloatParam ("reverbP1",      v01);
    else if (ccNumber == 51) setFloatParam ("reverbP2",      v01);

    // Delay B
    else if (ccNumber == 25) setBoolParam ("delayBOn", ccValue >= 64);
    else if (ccNumber == 9)  setIntParam  ("delayBType", ccValue);
    else if (ccNumber == 59) setFloatParam ("delayBFeedback", v01);
    else if (ccNumber == 60) setFloatParam ("delayBTimeKnob", v01);
    else if (ccNumber == 61) setFloatParam ("delayBTone",     v01);
    else if (ccNumber == 62) setFloatParam ("delayBMix",      v01);
    else if (ccNumber == 63) setFloatParam ("delayBP1",       v01);
    else if (ccNumber == 64) setFloatParam ("delayBP2",       v01);
    else if (ccNumber == 65) setBoolParam ("delayBPingPong", ccValue >= 64);
    else if (ccNumber == 20) setIntParam  ("delayBTempo",     ccValue);

    // Delay A
    else if (ccNumber == 24) setBoolParam ("delayAOn", ccValue >= 64);
    else if (ccNumber == 12) setIntParam  ("delayAType", ccValue);
    else if (ccNumber == 52) setFloatParam ("delayAFeedback", v01);
    else if (ccNumber == 53) setFloatParam ("delayATimeKnob", v01);
    else if (ccNumber == 54) setFloatParam ("delayATone",     v01);
    else if (ccNumber == 55) setFloatParam ("delayAMix",      v01);
    else if (ccNumber == 56) setFloatParam ("delayAP1",       v01);
    else if (ccNumber == 57) setFloatParam ("delayAP2",       v01);
    else if (ccNumber == 58) setBoolParam ("delayAPingPong", ccValue >= 64);
    else if (ccNumber == 21) setIntParam  ("delayATempo",     ccValue);

    // Looper
    else if (ccNumber == 26) setBoolParam ("looperRecord", ccValue >= 64);
    else if (ccNumber == 27) setBoolParam ("looperRecord", true); // rec/dub edge handled by UI
    else if (ccNumber == 28) setBoolParam ("looperPlay",   true);
    else if (ccNumber == 29) setBoolParam ("looperStop",   true);
    else if (ccNumber == 30) setBoolParam ("looperClear",  true);
    else if (ccNumber == 31) setBoolParam ("looperHalfSpeed", ccValue >= 64);
    else if (ccNumber == 32) setBoolParam ("looperReverse", ccValue >= 64);
    else if (ccNumber == 45) setFloatParam ("looperLevel", v01);

    // Global EQ
    else if (ccNumber == 36) setBoolParam ("eqOn", ccValue >= 64);
    else if (ccNumber == 37) setIntParam  ("eqLFreq", ccValue);
    else if (ccNumber == 38) setFloatParam ("eqBass", v01);
    else if (ccNumber == 39) setFloatParam ("eqMid",  v01);
    else if (ccNumber == 40) setFloatParam ("eqTreble", v01);
    else if (ccNumber == 41) setIntParam  ("eqHFreq", ccValue);

    // Levels / Mix
    else if (ccNumber == 42) setFloatParam ("inputLevel", v01);
    else if (ccNumber == 43) setFloatParam ("outputLevel", v01);
    else if (ccNumber == 44) setFloatParam ("masterMix", v01);

    // Tone modes
    else if (ccNumber == 66) setBoolParam ("reverbToneHP", ccValue >= 64);
    else if (ccNumber == 67) setBoolParam ("delayBToneHP", ccValue >= 64);
    else if (ccNumber == 68) setBoolParam ("delayAToneHP", ccValue >= 64);

    // Bypass / spillover
    else if (ccNumber == 69) setBoolParam ("mergeOn", ccValue >= 64);
    else if (ccNumber == 70) setBoolParam ("trailOn", ccValue >= 64);
}

//==============================================================================
void PluginProcessor::parameterChanged (const juce::String& /*parameterID*/, float /*newValue*/)
{
    updateAllParametersFromAPVTS();
}

void PluginProcessor::updateAllParametersFromAPVTS()
{
    // Delay A
    delayA.setParameters (
        static_cast<DelayMode> (apvts.getRawParameterValue ("delayAType")->load()),
        static_cast<float> (apvts.getRawParameterValue ("delayATimeKnob")->load()),
        static_cast<float> (apvts.getRawParameterValue ("delayAFeedback")->load()),
        static_cast<float> (apvts.getRawParameterValue ("delayATone")->load()),
        apvts.getRawParameterValue ("delayAToneHP")->load() > 0.5f,
        static_cast<float> (apvts.getRawParameterValue ("delayAMix")->load()),
        apvts.getRawParameterValue ("delayAPingPong")->load() > 0.5f,
        apvts.getRawParameterValue ("delayAFreeze")->load() > 0.5f,
        static_cast<float> (apvts.getRawParameterValue ("delayAP1")->load()),
        static_cast<float> (apvts.getRawParameterValue ("delayAP2")->load())
    );
    delayA.setSubdivision (static_cast<int> (apvts.getRawParameterValue ("delayATempo")->load()));
    delayA.setTempoBpm (hostBpm);

    // Delay B
    delayB.setParameters (
        static_cast<DelayMode> (apvts.getRawParameterValue ("delayBType")->load()),
        static_cast<float> (apvts.getRawParameterValue ("delayBTimeKnob")->load()),
        static_cast<float> (apvts.getRawParameterValue ("delayBFeedback")->load()),
        static_cast<float> (apvts.getRawParameterValue ("delayBTone")->load()),
        apvts.getRawParameterValue ("delayBToneHP")->load() > 0.5f,
        static_cast<float> (apvts.getRawParameterValue ("delayBMix")->load()),
        apvts.getRawParameterValue ("delayBPingPong")->load() > 0.5f,
        apvts.getRawParameterValue ("delayBFreeze")->load() > 0.5f,
        static_cast<float> (apvts.getRawParameterValue ("delayBP1")->load()),
        static_cast<float> (apvts.getRawParameterValue ("delayBP2")->load())
    );
    delayB.setSubdivision (static_cast<int> (apvts.getRawParameterValue ("delayBTempo")->load()));
    delayB.setTempoBpm (hostBpm);

    // Reverb
    reverb.setParameters (
        static_cast<ReverbMode> (apvts.getRawParameterValue ("reverbType")->load()),
        static_cast<float> (apvts.getRawParameterValue ("reverbPreDelay")->load()),
        static_cast<float> (apvts.getRawParameterValue ("reverbDecay")->load()),
        static_cast<float> (apvts.getRawParameterValue ("reverbShimmer")->load()),
        static_cast<float> (apvts.getRawParameterValue ("reverbTone")->load()),
        apvts.getRawParameterValue ("reverbToneHP")->load() > 0.5f,
        static_cast<float> (apvts.getRawParameterValue ("reverbMix")->load()),
        apvts.getRawParameterValue ("reverbFreeze")->load() > 0.5f,
        static_cast<float> (apvts.getRawParameterValue ("reverbP1")->load()),
        static_cast<float> (apvts.getRawParameterValue ("reverbP2")->load())
    );

    // Vocal Pre
    vocalPre.setParameters (
        static_cast<float> (apvts.getRawParameterValue ("vocalHpfFreq")->load()),
        static_cast<float> (apvts.getRawParameterValue ("vocalCompAmt")->load()),
        static_cast<float> (apvts.getRawParameterValue ("vocalDeEssAmt")->load())
    );

    // Looper
    looper.setHalfSpeed (apvts.getRawParameterValue ("looperHalfSpeed")->load() > 0.5f);
    looper.setReverse   (apvts.getRawParameterValue ("looperReverse")->load() > 0.5f);
    looper.setLevel     (static_cast<float> (apvts.getRawParameterValue ("looperLevel")->load()) * 60.0f);

    // Mic input enable/disable
    micEnabled.store (apvts.getRawParameterValue ("micEnabled")->load() > 0.5f);


    // Routing
    {
        int routingOrder = static_cast<int> (apvts.getRawParameterValue ("routingOrder")->load());
        routingMatrix.setOrder (
            static_cast<BlockID> (routingOrder % 4),
            static_cast<BlockID> ((routingOrder / 4) % 4),
            static_cast<BlockID> ((routingOrder / 16) % 4),
            static_cast<BlockID> ((routingOrder / 64) % 4)
        );
    }
    routingMatrix.setParallelDelays (apvts.getRawParameterValue ("routingParallel")->load() > 0.5f);
}

void PluginProcessor::handleLooperTransport()
{
    const bool recNow  = apvts.getRawParameterValue ("looperRecord")->load() > 0.5f;
    const bool playNow = apvts.getRawParameterValue ("looperPlay")->load() > 0.5f;
    const bool stopNow = apvts.getRawParameterValue ("looperStop")->load() > 0.5f;
    const bool clearNow = apvts.getRawParameterValue ("looperClear")->load() > 0.5f;

    // Rising edge detection for momentary buttons
    const bool recPress  = recNow  && !prevLooperRecord;
    const bool playPress = playNow && !prevLooperPlay;
    const bool stopPress = stopNow && !prevLooperStop;
    const bool clearPress = clearNow && !prevLooperClear;

    prevLooperRecord = recNow;
    prevLooperPlay   = playNow;
    prevLooperStop   = stopNow;
    prevLooperClear  = clearNow;

    using State = StereoLooper::State;

    if (clearPress)
    {
        looper.clear();
        looper.setState (State::Stopped);
    }
    else if (recPress)
    {
        if (looper.getState() == State::Stopped || looper.getState() == State::Paused)
        {
            looper.setState (State::Recording);
            looper.setLoopLengthMs (0); // Will be set on stop
        }
        else if (looper.getState() == State::Playing)
        {
            looper.setState (State::Overdubbing);
        }
    }
    else if (playPress)
    {
        if (looper.getState() == State::Recording || looper.getState() == State::Overdubbing)
        {
            // Finalize loop length when stopping recording
            looper.setState (State::Playing);
        }
        else if (looper.getState() == State::Stopped && looper.getLoopLengthSamples() > 0)
        {
            looper.setState (State::Playing);
        }
        else if (looper.getState() == State::Paused)
        {
            looper.setState (State::Playing);
        }
    }
    else if (stopPress)
    {
        if (looper.getState() == State::Recording || looper.getState() == State::Overdubbing)
        {
            // Finalize loop length and start playing
            looper.setState (State::Playing);
        }
        else
        {
            looper.setState (State::Stopped);
        }
    }
}

void PluginProcessor::loadPreset (int presetIndex)
{
    currentPresetIndex = juce::jlimit (0, 23, presetIndex);

    auto setFloat = [&] (const juce::String& id, float v) {
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (v);
    };
    auto setInt = [&] (const juce::String& id, int v) {
        if (auto* p = apvts.getParameter (id))
            dynamic_cast<juce::AudioParameterInt*> (p)->setValueNotifyingHost (v);
    };
    auto setBool = [&] (const juce::String& id, bool v) {
        if (auto* p = apvts.getParameter (id))
            dynamic_cast<juce::AudioParameterBool*> (p)->setValueNotifyingHost (v);
    };

    // Signature vocal presets — hardcoded factory sounds
    switch (currentPresetIndex)
    {
        case 0: // 1A — Devin Wall of Voice
        {
            // Delay A: Tape, 180ms, FB 42%, LPF 4.5kHz, Mix 28%
            setInt ("delayAType", (int) DelayMode::Tape);
            setFloat ("delayATimeKnob", 0.48f);
            setFloat ("delayAFeedback", 0.42f);
            setFloat ("delayATone", 0.6f);
            setBool ("delayAToneHP", false);
            setFloat ("delayAMix", 0.28f);
            setBool ("delayAPingPong", true);
            setBool ("delayAFreeze", false);
            setFloat ("delayAP1", 0.5f);
            setFloat ("delayAP2", 0.5f);
            setInt ("delayATempo", 14); // Free-Sync: use time knob
            // Delay B: Tri-Mod, 520ms Ping-Pong, FB 48%, LPF 5.5kHz, Mix 35%
            setInt ("delayBType", (int) DelayMode::TriMod);
            setFloat ("delayBTimeKnob", 0.71f);
            setFloat ("delayBFeedback", 0.48f);
            setFloat ("delayBTone", 0.55f);
            setBool ("delayBToneHP", false);
            setFloat ("delayBMix", 0.35f);
            setBool ("delayBPingPong", true);
            setBool ("delayBFreeze", false);
            setFloat ("delayBP1", 0.5f);
            setFloat ("delayBP2", 0.5f);
            setInt ("delayBTempo", 14); // Free-Sync: use time knob
            // Reverb: Hall, Pre-Delay 65ms, Decay 6.5s, Shimmer 32%, LPF 7.5kHz, Mix 45%
            setInt ("reverbType", (int) ReverbMode::Hall);
            setFloat ("reverbPreDelay", 65.0f);
            setFloat ("reverbDecay", 0.65f);
            setFloat ("reverbShimmer", 0.32f);
            setFloat ("reverbTone", 0.75f);
            setBool ("reverbToneHP", true);
            setFloat ("reverbMix", 0.45f);
            setBool ("reverbFreeze", false);
            setFloat ("reverbP1", 0.5f);
            setFloat ("reverbP2", 0.5f);
            // VocalPre: HPF 95Hz, Comp 40%, De-Ess 55%
            setFloat ("vocalHpfFreq", 95.0f);
            setFloat ("vocalCompAmt", 0.40f);
            setFloat ("vocalDeEssAmt", 0.55f);
            // Routing: A -> B -> Reverb -> Looper
            setInt ("routingOrder", 0);
            setBool ("routingParallel", false);
            // Master mix 60% wet for vocals
            setFloat ("masterMix", 0.60f);
            break;
        }
        case 1: // 1B — Lush Pop Lead & Doubler
        {
            setInt ("delayAType", (int) DelayMode::TriMod);
            setFloat ("delayATimeKnob", 0.044f);
            setFloat ("delayAFeedback", 0.15f);
            setFloat ("delayATone", 0.4f);
            setBool ("delayAToneHP", false);
            setFloat ("delayAMix", 0.25f);
            setBool ("delayAPingPong", true);
            setBool ("delayAFreeze", false);
            setFloat ("delayAP1", 0.5f);
            setFloat ("delayAP2", 0.5f);
            setInt ("delayATempo", 14); // Free-Sync
            setInt ("delayBType", (int) DelayMode::Digital);
            setFloat ("delayBTimeKnob", 0.70f);
            setFloat ("delayBFeedback", 0.28f);
            setFloat ("delayBTone", 0.55f);
            setBool ("delayBToneHP", false);
            setFloat ("delayBMix", 0.22f);
            setBool ("delayBPingPong", false);
            setBool ("delayBFreeze", false);
            setFloat ("delayBP1", 0.5f);
            setFloat ("delayBP2", 0.5f);
            setInt ("delayBTempo", 14); // Free-Sync
            setInt ("reverbType", (int) ReverbMode::Plate);
            setFloat ("reverbPreDelay", 45.0f);
            setFloat ("reverbDecay", 0.24f);
            setFloat ("reverbShimmer", 0.0f);
            setFloat ("reverbTone", 0.55f);
            setBool ("reverbToneHP", true);
            setFloat ("reverbMix", 0.30f);
            setBool ("reverbFreeze", false);
            setFloat ("reverbP1", 0.5f);
            setFloat ("reverbP2", 0.5f);
            setFloat ("vocalHpfFreq", 100.0f);
            setFloat ("vocalCompAmt", 0.50f);
            setFloat ("vocalDeEssAmt", 0.60f);
            setInt ("routingOrder", 0);
            setBool ("routingParallel", false);
            setFloat ("masterMix", 0.45f);
            break;
        }
        case 2: // 1C — Ethereal Choir Pad
        {
            setInt ("delayAType", (int) DelayMode::Crystal);
            setFloat ("delayATimeKnob", 0.61f);
            setFloat ("delayAFeedback", 0.55f);
            setFloat ("delayATone", 0.5f);
            setBool ("delayAToneHP", false);
            setFloat ("delayAMix", 0.40f);
            setBool ("delayAPingPong", true);
            setBool ("delayAFreeze", false);
            setFloat ("delayAP1", 0.6f);
            setFloat ("delayAP2", 0.4f);
            setInt ("delayATempo", 14); // Free-Sync
            setInt ("delayBType", (int) DelayMode::Liquid);
            setFloat ("delayBTimeKnob", 0.76f);
            setFloat ("delayBFeedback", 0.50f);
            setFloat ("delayBTone", 0.5f);
            setBool ("delayBToneHP", false);
            setFloat ("delayBMix", 0.40f);
            setBool ("delayBPingPong", true);
            setBool ("delayBFreeze", false);
            setFloat ("delayBP1", 0.5f);
            setFloat ("delayBP2", 0.5f);
            setInt ("delayBTempo", 14); // Free-Sync
            setInt ("reverbType", (int) ReverbMode::Mod);
            setFloat ("reverbPreDelay", 80.0f);
            setFloat ("reverbDecay", 1.0f);
            setFloat ("reverbShimmer", 0.55f);
            setFloat ("reverbTone", 0.6f);
            setBool ("reverbToneHP", true);
            setFloat ("reverbMix", 0.60f);
            setBool ("reverbFreeze", false);
            setFloat ("reverbP1", 0.5f);
            setFloat ("reverbP2", 0.5f);
            setFloat ("vocalHpfFreq", 110.0f);
            setFloat ("vocalCompAmt", 0.45f);
            setFloat ("vocalDeEssAmt", 0.65f);
            setInt ("routingOrder", 0);
            setBool ("routingParallel", false);
            setFloat ("masterMix", 0.70f);
            break;
        }
        // Bank 2 — Dark Ambient Variations
        case 3: // 2A — Deep Canyon Wall
        {
            setInt ("delayAType", (int) DelayMode::Analog);
            setFloat ("delayATimeKnob", 0.55f);
            setFloat ("delayAFeedback", 0.50f);
            setFloat ("delayATone", 0.4f);
            setBool ("delayAToneHP", false);
            setFloat ("delayAMix", 0.35f);
            setBool ("delayAPingPong", true);
            setBool ("delayAFreeze", false);
            setFloat ("delayAP1", 0.4f);
            setFloat ("delayAP2", 0.6f);
            setInt ("delayATempo", 14);
            setInt ("delayBType", (int) DelayMode::Liquid);
            setFloat ("delayBTimeKnob", 0.80f);
            setFloat ("delayBFeedback", 0.55f);
            setFloat ("delayBTone", 0.45f);
            setBool ("delayBToneHP", false);
            setFloat ("delayBMix", 0.38f);
            setBool ("delayBPingPong", true);
            setBool ("delayBFreeze", false);
            setFloat ("delayBP1", 0.5f);
            setFloat ("delayBP2", 0.5f);
            setInt ("delayBTempo", 14);
            setInt ("reverbType", (int) ReverbMode::Hall);
            setFloat ("reverbPreDelay", 90.0f);
            setFloat ("reverbDecay", 0.75f);
            setFloat ("reverbShimmer", 0.25f);
            setFloat ("reverbTone", 0.5f);
            setBool ("reverbToneHP", true);
            setFloat ("reverbMix", 0.50f);
            setBool ("reverbFreeze", false);
            setFloat ("reverbP1", 0.5f);
            setFloat ("reverbP2", 0.5f);
            setFloat ("vocalHpfFreq", 85.0f);
            setFloat ("vocalCompAmt", 0.35f);
            setFloat ("vocalDeEssAmt", 0.50f);
            setInt ("routingOrder", 0);
            setBool ("routingParallel", false);
            setFloat ("masterMix", 0.65f);
            break;
        }
        case 4: // 2B — Vintage Slapback Lead
        {
            setInt ("delayAType", (int) DelayMode::Tape);
            setFloat ("delayATimeKnob", 0.08f);
            setFloat ("delayAFeedback", 0.10f);
            setFloat ("delayATone", 0.65f);
            setBool ("delayAToneHP", false);
            setFloat ("delayAMix", 0.30f);
            setBool ("delayAPingPong", false);
            setBool ("delayAFreeze", false);
            setFloat ("delayAP1", 0.5f);
            setFloat ("delayAP2", 0.5f);
            setInt ("delayATempo", 14);
            setInt ("delayBType", (int) DelayMode::Analog);
            setFloat ("delayBTimeKnob", 0.15f);
            setFloat ("delayBFeedback", 0.20f);
            setFloat ("delayBTone", 0.5f);
            setBool ("delayBToneHP", false);
            setFloat ("delayBMix", 0.25f);
            setBool ("delayBPingPong", false);
            setBool ("delayBFreeze", false);
            setFloat ("delayBP1", 0.5f);
            setFloat ("delayBP2", 0.5f);
            setInt ("delayBTempo", 14);
            setInt ("reverbType", (int) ReverbMode::Plate);
            setFloat ("reverbPreDelay", 30.0f);
            setFloat ("reverbDecay", 0.18f);
            setFloat ("reverbShimmer", 0.0f);
            setFloat ("reverbTone", 0.6f);
            setBool ("reverbToneHP", true);
            setFloat ("reverbMix", 0.25f);
            setBool ("reverbFreeze", false);
            setFloat ("reverbP1", 0.5f);
            setFloat ("reverbP2", 0.5f);
            setFloat ("vocalHpfFreq", 120.0f);
            setFloat ("vocalCompAmt", 0.55f);
            setFloat ("vocalDeEssAmt", 0.70f);
            setInt ("routingOrder", 0);
            setBool ("routingParallel", false);
            setFloat ("masterMix", 0.40f);
            break;
        }
        case 5: // 2C — Dark Cathedral Pad
        {
            setInt ("delayAType", (int) DelayMode::Rainbow);
            setFloat ("delayATimeKnob", 0.52f);
            setFloat ("delayAFeedback", 0.45f);
            setFloat ("delayATone", 0.35f);
            setBool ("delayAToneHP", false);
            setFloat ("delayAMix", 0.38f);
            setBool ("delayAPingPong", true);
            setBool ("delayAFreeze", false);
            setFloat ("delayAP1", 0.7f);
            setFloat ("delayAP2", 0.3f);
            setInt ("delayATempo", 14);
            setInt ("delayBType", (int) DelayMode::Crystal);
            setFloat ("delayBTimeKnob", 0.68f);
            setFloat ("delayBFeedback", 0.48f);
            setFloat ("delayBTone", 0.4f);
            setBool ("delayBToneHP", false);
            setFloat ("delayBMix", 0.35f);
            setBool ("delayBPingPong", true);
            setBool ("delayBFreeze", false);
            setFloat ("delayBP1", 0.5f);
            setFloat ("delayBP2", 0.5f);
            setInt ("delayBTempo", 14);
            setInt ("reverbType", (int) ReverbMode::Hall);
            setFloat ("reverbPreDelay", 110.0f);
            setFloat ("reverbDecay", 0.85f);
            setFloat ("reverbShimmer", 0.40f);
            setFloat ("reverbTone", 0.45f);
            setBool ("reverbToneHP", true);
            setFloat ("reverbMix", 0.55f);
            setBool ("reverbFreeze", false);
            setFloat ("reverbP1", 0.5f);
            setFloat ("reverbP2", 0.5f);
            setFloat ("vocalHpfFreq", 100.0f);
            setFloat ("vocalCompAmt", 0.40f);
            setFloat ("vocalDeEssAmt", 0.60f);
            setInt ("routingOrder", 0);
            setBool ("routingParallel", false);
            setFloat ("masterMix", 0.70f);
            break;
        }
        // Bank 3 — Bright & Airy Variations
        case 6: // 3A — Shimmering Skies
        {
            setInt ("delayAType", (int) DelayMode::Crystal);
            setFloat ("delayATimeKnob", 0.45f);
            setFloat ("delayAFeedback", 0.40f);
            setFloat ("delayATone", 0.7f);
            setBool ("delayAToneHP", false);
            setFloat ("delayAMix", 0.30f);
            setBool ("delayAPingPong", true);
            setBool ("delayAFreeze", false);
            setFloat ("delayAP1", 0.6f);
            setFloat ("delayAP2", 0.4f);
            setInt ("delayATempo", 14);
            setInt ("delayBType", (int) DelayMode::Rainbow);
            setFloat ("delayBTimeKnob", 0.58f);
            setFloat ("delayBFeedback", 0.42f);
            setFloat ("delayBTone", 0.65f);
            setBool ("delayBToneHP", false);
            setFloat ("delayBMix", 0.32f);
            setBool ("delayBPingPong", true);
            setBool ("delayBFreeze", false);
            setFloat ("delayBP1", 0.5f);
            setFloat ("delayBP2", 0.5f);
            setInt ("delayBTempo", 14);
            setInt ("reverbType", (int) ReverbMode::Hall);
            setFloat ("reverbPreDelay", 70.0f);
            setFloat ("reverbDecay", 0.70f);
            setFloat ("reverbShimmer", 0.50f);
            setFloat ("reverbTone", 0.8f);
            setBool ("reverbToneHP", true);
            setFloat ("reverbMix", 0.50f);
            setBool ("reverbFreeze", false);
            setFloat ("reverbP1", 0.5f);
            setFloat ("reverbP2", 0.5f);
            setFloat ("vocalHpfFreq", 120.0f);
            setFloat ("vocalCompAmt", 0.30f);
            setFloat ("vocalDeEssAmt", 0.50f);
            setInt ("routingOrder", 0);
            setBool ("routingParallel", false);
            setFloat ("masterMix", 0.65f);
            break;
        }
        case 7: // 3B — Airy Pop Double
        {
            setInt ("delayAType", (int) DelayMode::Digital);
            setFloat ("delayATimeKnob", 0.06f);
            setFloat ("delayAFeedback", 0.08f);
            setFloat ("delayATone", 0.8f);
            setBool ("delayAToneHP", false);
            setFloat ("delayAMix", 0.20f);
            setBool ("delayAPingPong", true);
            setBool ("delayAFreeze", false);
            setFloat ("delayAP1", 0.5f);
            setFloat ("delayAP2", 0.5f);
            setInt ("delayATempo", 14);
            setInt ("delayBType", (int) DelayMode::TriMod);
            setFloat ("delayBTimeKnob", 0.12f);
            setFloat ("delayBFeedback", 0.15f);
            setFloat ("delayBTone", 0.7f);
            setBool ("delayBToneHP", false);
            setFloat ("delayBMix", 0.22f);
            setBool ("delayBPingPong", true);
            setBool ("delayBFreeze", false);
            setFloat ("delayBP1", 0.5f);
            setFloat ("delayBP2", 0.5f);
            setInt ("delayBTempo", 14);
            setInt ("reverbType", (int) ReverbMode::Plate);
            setFloat ("reverbPreDelay", 40.0f);
            setFloat ("reverbDecay", 0.20f);
            setFloat ("reverbShimmer", 0.05f);
            setFloat ("reverbTone", 0.7f);
            setBool ("reverbToneHP", true);
            setFloat ("reverbMix", 0.28f);
            setBool ("reverbFreeze", false);
            setFloat ("reverbP1", 0.5f);
            setFloat ("reverbP2", 0.5f);
            setFloat ("vocalHpfFreq", 130.0f);
            setFloat ("vocalCompAmt", 0.45f);
            setFloat ("vocalDeEssAmt", 0.65f);
            setInt ("routingOrder", 0);
            setBool ("routingParallel", false);
            setFloat ("masterMix", 0.35f);
            break;
        }
        case 8: // 3C — Celestial Choir
        {
            setInt ("delayAType", (int) DelayMode::Rainbow);
            setFloat ("delayATimeKnob", 0.50f);
            setFloat ("delayAFeedback", 0.50f);
            setFloat ("delayATone", 0.6f);
            setBool ("delayAToneHP", false);
            setFloat ("delayAMix", 0.42f);
            setBool ("delayAPingPong", true);
            setBool ("delayAFreeze", false);
            setFloat ("delayAP1", 0.8f);
            setFloat ("delayAP2", 0.2f);
            setInt ("delayATempo", 14);
            setInt ("delayBType", (int) DelayMode::Liquid);
            setFloat ("delayBTimeKnob", 0.72f);
            setFloat ("delayBFeedback", 0.52f);
            setFloat ("delayBTone", 0.55f);
            setBool ("delayBToneHP", false);
            setFloat ("delayBMix", 0.42f);
            setBool ("delayBPingPong", true);
            setBool ("delayBFreeze", false);
            setFloat ("delayBP1", 0.5f);
            setFloat ("delayBP2", 0.5f);
            setInt ("delayBTempo", 14);
            setInt ("reverbType", (int) ReverbMode::Mod);
            setFloat ("reverbPreDelay", 90.0f);
            setFloat ("reverbDecay", 0.95f);
            setFloat ("reverbShimmer", 0.60f);
            setFloat ("reverbTone", 0.65f);
            setBool ("reverbToneHP", true);
            setFloat ("reverbMix", 0.65f);
            setBool ("reverbFreeze", false);
            setFloat ("reverbP1", 0.5f);
            setFloat ("reverbP2", 0.5f);
            setFloat ("vocalHpfFreq", 115.0f);
            setFloat ("vocalCompAmt", 0.40f);
            setFloat ("vocalDeEssAmt", 0.60f);
            setInt ("routingOrder", 0);
            setBool ("routingParallel", false);
            setFloat ("masterMix", 0.75f);
            break;
        }
        // Bank 4 — Rhythmic & Groove Variations
        case 9: // 4A — Rhythmic Wall
        {
            setInt ("delayAType", (int) DelayMode::Digital);
            setFloat ("delayATimeKnob", 0.25f);
            setFloat ("delayAFeedback", 0.35f);
            setFloat ("delayATone", 0.55f);
            setBool ("delayAToneHP", false);
            setFloat ("delayAMix", 0.35f);
            setBool ("delayAPingPong", true);
            setBool ("delayAFreeze", false);
            setFloat ("delayAP1", 0.5f);
            setFloat ("delayAP2", 0.5f);
            setInt ("delayATempo", 6); // Quarter note sync
            setInt ("delayBType", (int) DelayMode::TriMod);
            setFloat ("delayBTimeKnob", 0.40f);
            setFloat ("delayBFeedback", 0.40f);
            setFloat ("delayBTone", 0.5f);
            setBool ("delayBToneHP", false);
            setFloat ("delayBMix", 0.30f);
            setBool ("delayBPingPong", true);
            setBool ("delayBFreeze", false);
            setFloat ("delayBP1", 0.5f);
            setFloat ("delayBP2", 0.5f);
            setInt ("delayBTempo", 9); // Eighth note sync
            setInt ("reverbType", (int) ReverbMode::Hall);
            setFloat ("reverbPreDelay", 55.0f);
            setFloat ("reverbDecay", 0.55f);
            setFloat ("reverbShimmer", 0.20f);
            setFloat ("reverbTone", 0.65f);
            setBool ("reverbToneHP", true);
            setFloat ("reverbMix", 0.40f);
            setBool ("reverbFreeze", false);
            setFloat ("reverbP1", 0.5f);
            setFloat ("reverbP2", 0.5f);
            setFloat ("vocalHpfFreq", 90.0f);
            setFloat ("vocalCompAmt", 0.45f);
            setFloat ("vocalDeEssAmt", 0.55f);
            setInt ("routingOrder", 0);
            setBool ("routingParallel", false);
            setFloat ("masterMix", 0.55f);
            break;
        }
        case 10: // 4B — Groove Doubler
        {
            setInt ("delayAType", (int) DelayMode::Digital);
            setFloat ("delayATimeKnob", 0.10f);
            setFloat ("delayAFeedback", 0.12f);
            setFloat ("delayATone", 0.6f);
            setBool ("delayAToneHP", false);
            setFloat ("delayAMix", 0.25f);
            setBool ("delayAPingPong", true);
            setBool ("delayAFreeze", false);
            setFloat ("delayAP1", 0.5f);
            setFloat ("delayAP2", 0.5f);
            setInt ("delayATempo", 9); // Eighth note
            setInt ("delayBType", (int) DelayMode::Analog);
            setFloat ("delayBTimeKnob", 0.20f);
            setFloat ("delayBFeedback", 0.25f);
            setFloat ("delayBTone", 0.55f);
            setBool ("delayBToneHP", false);
            setFloat ("delayBMix", 0.22f);
            setBool ("delayBPingPong", false);
            setBool ("delayBFreeze", false);
            setFloat ("delayBP1", 0.5f);
            setFloat ("delayBP2", 0.5f);
            setInt ("delayBTempo", 6); // Quarter note
            setInt ("reverbType", (int) ReverbMode::Plate);
            setFloat ("reverbPreDelay", 35.0f);
            setFloat ("reverbDecay", 0.22f);
            setFloat ("reverbShimmer", 0.0f);
            setFloat ("reverbTone", 0.6f);
            setBool ("reverbToneHP", true);
            setFloat ("reverbMix", 0.28f);
            setBool ("reverbFreeze", false);
            setFloat ("reverbP1", 0.5f);
            setFloat ("reverbP2", 0.5f);
            setFloat ("vocalHpfFreq", 110.0f);
            setFloat ("vocalCompAmt", 0.50f);
            setFloat ("vocalDeEssAmt", 0.65f);
            setInt ("routingOrder", 0);
            setBool ("routingParallel", false);
            setFloat ("masterMix", 0.40f);
            break;
        }
        case 11: // 4C — Rhythmic Pad
        {
            setInt ("delayAType", (int) DelayMode::Mod);
            setFloat ("delayATimeKnob", 0.35f);
            setFloat ("delayAFeedback", 0.42f);
            setFloat ("delayATone", 0.45f);
            setBool ("delayAToneHP", false);
            setFloat ("delayAMix", 0.38f);
            setBool ("delayAPingPong", true);
            setBool ("delayAFreeze", false);
            setFloat ("delayAP1", 0.6f);
            setFloat ("delayAP2", 0.4f);
            setInt ("delayATempo", 9); // Eighth note
            setInt ("delayBType", (int) DelayMode::ModInv);
            setFloat ("delayBTimeKnob", 0.50f);
            setFloat ("delayBFeedback", 0.45f);
            setFloat ("delayBTone", 0.5f);
            setBool ("delayBToneHP", false);
            setFloat ("delayBMix", 0.35f);
            setBool ("delayBPingPong", true);
            setBool ("delayBFreeze", false);
            setFloat ("delayBP1", 0.5f);
            setFloat ("delayBP2", 0.5f);
            setInt ("delayBTempo", 10); // Dotted eighth
            setInt ("reverbType", (int) ReverbMode::Mod);
            setFloat ("reverbPreDelay", 75.0f);
            setFloat ("reverbDecay", 0.70f);
            setFloat ("reverbShimmer", 0.35f);
            setFloat ("reverbTone", 0.55f);
            setBool ("reverbToneHP", true);
            setFloat ("reverbMix", 0.50f);
            setBool ("reverbFreeze", false);
            setFloat ("reverbP1", 0.5f);
            setFloat ("reverbP2", 0.5f);
            setFloat ("vocalHpfFreq", 100.0f);
            setFloat ("vocalCompAmt", 0.42f);
            setFloat ("vocalDeEssAmt", 0.58f);
            setInt ("routingOrder", 0);
            setBool ("routingParallel", false);
            setFloat ("masterMix", 0.60f);
            break;
        }
        // Bank 5 — Experimental & Texture
        case 12: // 5A — Fractured Wall
        {
            setInt ("delayAType", (int) DelayMode::Fuzzy);
            setFloat ("delayATimeKnob", 0.40f);
            setFloat ("delayAFeedback", 0.48f);
            setFloat ("delayATone", 0.3f);
            setBool ("delayAToneHP", false);
            setFloat ("delayAMix", 0.40f);
            setBool ("delayAPingPong", true);
            setBool ("delayAFreeze", false);
            setFloat ("delayAP1", 0.7f);
            setFloat ("delayAP2", 0.3f);
            setInt ("delayATempo", 14);
            setInt ("delayBType", (int) DelayMode::LowBit);
            setFloat ("delayBTimeKnob", 0.60f);
            setFloat ("delayBFeedback", 0.50f);
            setFloat ("delayBTone", 0.4f);
            setBool ("delayBToneHP", false);
            setFloat ("delayBMix", 0.35f);
            setBool ("delayBPingPong", true);
            setBool ("delayBFreeze", false);
            setFloat ("delayBP1", 0.5f);
            setFloat ("delayBP2", 0.5f);
            setInt ("delayBTempo", 14);
            setInt ("reverbType", (int) ReverbMode::DistVerb);
            setFloat ("reverbPreDelay", 80.0f);
            setFloat ("reverbDecay", 0.60f);
            setFloat ("reverbShimmer", 0.15f);
            setFloat ("reverbTone", 0.4f);
            setBool ("reverbToneHP", false);
            setFloat ("reverbMix", 0.45f);
            setBool ("reverbFreeze", false);
            setFloat ("reverbP1", 0.5f);
            setFloat ("reverbP2", 0.5f);
            setFloat ("vocalHpfFreq", 80.0f);
            setFloat ("vocalCompAmt", 0.35f);
            setFloat ("vocalDeEssAmt", 0.45f);
            setInt ("routingOrder", 0);
            setBool ("routingParallel", false);
            setFloat ("masterMix", 0.65f);
            break;
        }
        case 13: // 5B — Lo-Fi Vocal Texture
        {
            setInt ("delayAType", (int) DelayMode::LowBit);
            setFloat ("delayATimeKnob", 0.15f);
            setFloat ("delayAFeedback", 0.30f);
            setFloat ("delayATone", 0.3f);
            setBool ("delayAToneHP", false);
            setFloat ("delayAMix", 0.35f);
            setBool ("delayAPingPong", false);
            setBool ("delayAFreeze", false);
            setFloat ("delayAP1", 0.5f);
            setFloat ("delayAP2", 0.5f);
            setInt ("delayATempo", 14);
            setInt ("delayBType", (int) DelayMode::Fuzzy);
            setFloat ("delayBTimeKnob", 0.30f);
            setFloat ("delayBFeedback", 0.40f);
            setFloat ("delayBTone", 0.35f);
            setBool ("delayBToneHP", false);
            setFloat ("delayBMix", 0.30f);
            setBool ("delayBPingPong", false);
            setBool ("delayBFreeze", false);
            setFloat ("delayBP1", 0.5f);
            setFloat ("delayBP2", 0.5f);
            setInt ("delayBTempo", 14);
            setInt ("reverbType", (int) ReverbMode::FLVerb);
            setFloat ("reverbPreDelay", 50.0f);
            setFloat ("reverbDecay", 0.35f);
            setFloat ("reverbShimmer", 0.05f);
            setFloat ("reverbTone", 0.45f);
            setBool ("reverbToneHP", false);
            setFloat ("reverbMix", 0.35f);
            setBool ("reverbFreeze", false);
            setFloat ("reverbP1", 0.5f);
            setFloat ("reverbP2", 0.5f);
            setFloat ("vocalHpfFreq", 100.0f);
            setFloat ("vocalCompAmt", 0.40f);
            setFloat ("vocalDeEssAmt", 0.55f);
            setInt ("routingOrder", 0);
            setBool ("routingParallel", false);
            setFloat ("masterMix", 0.55f);
            break;
        }
        case 14: // 5C — Frozen Shimmer Pad
        {
            setInt ("delayAType", (int) DelayMode::Crystal);
            setFloat ("delayATimeKnob", 0.55f);
            setFloat ("delayAFeedback", 0.60f);
            setFloat ("delayATone", 0.55f);
            setBool ("delayAToneHP", false);
            setFloat ("delayAMix", 0.45f);
            setBool ("delayAPingPong", true);
            setBool ("delayAFreeze", true);
            setFloat ("delayAP1", 0.8f);
            setFloat ("delayAP2", 0.2f);
            setInt ("delayATempo", 14);
            setInt ("delayBType", (int) DelayMode::Liquid);
            setFloat ("delayBTimeKnob", 0.75f);
            setFloat ("delayBFeedback", 0.58f);
            setFloat ("delayBTone", 0.5f);
            setBool ("delayBToneHP", false);
            setFloat ("delayBMix", 0.42f);
            setBool ("delayBPingPong", true);
            setBool ("delayBFreeze", true);
            setFloat ("delayBP1", 0.5f);
            setFloat ("delayBP2", 0.5f);
            setInt ("delayBTempo", 14);
            setInt ("reverbType", (int) ReverbMode::Mod);
            setFloat ("reverbPreDelay", 100.0f);
            setFloat ("reverbDecay", 1.0f);
            setFloat ("reverbShimmer", 0.70f);
            setFloat ("reverbTone", 0.6f);
            setBool ("reverbToneHP", true);
            setFloat ("reverbMix", 0.70f);
            setBool ("reverbFreeze", true);
            setFloat ("reverbP1", 0.5f);
            setFloat ("reverbP2", 0.5f);
            setFloat ("vocalHpfFreq", 120.0f);
            setFloat ("vocalCompAmt", 0.30f);
            setFloat ("vocalDeEssAmt", 0.50f);
            setInt ("routingOrder", 0);
            setBool ("routingParallel", false);
            setFloat ("masterMix", 0.80f);
            break;
        }
        // Bank 6 — Spring & Plate Variations
        case 15: // 6A — Spring Tank Wall
        {
            setInt ("delayAType", (int) DelayMode::Tape);
            setFloat ("delayATimeKnob", 0.42f);
            setFloat ("delayAFeedback", 0.40f);
            setFloat ("delayATone", 0.5f);
            setBool ("delayAToneHP", false);
            setFloat ("delayAMix", 0.32f);
            setBool ("delayAPingPong", true);
            setBool ("delayAFreeze", false);
            setFloat ("delayAP1", 0.5f);
            setFloat ("delayAP2", 0.5f);
            setInt ("delayATempo", 14);
            setInt ("delayBType", (int) DelayMode::Analog);
            setFloat ("delayBTimeKnob", 0.65f);
            setFloat ("delayBFeedback", 0.45f);
            setFloat ("delayBTone", 0.45f);
            setBool ("delayBToneHP", false);
            setFloat ("delayBMix", 0.35f);
            setBool ("delayBPingPong", true);
            setBool ("delayBFreeze", false);
            setFloat ("delayBP1", 0.5f);
            setFloat ("delayBP2", 0.5f);
            setInt ("delayBTempo", 14);
            setInt ("reverbType", (int) ReverbMode::Spring);
            setFloat ("reverbPreDelay", 40.0f);
            setFloat ("reverbDecay", 0.45f);
            setFloat ("reverbShimmer", 0.10f);
            setFloat ("reverbTone", 0.5f);
            setBool ("reverbToneHP", false);
            setFloat ("reverbMix", 0.40f);
            setBool ("reverbFreeze", false);
            setFloat ("reverbP1", 0.5f);
            setFloat ("reverbP2", 0.5f);
            setFloat ("vocalHpfFreq", 90.0f);
            setFloat ("vocalCompAmt", 0.42f);
            setFloat ("vocalDeEssAmt", 0.55f);
            setInt ("routingOrder", 0);
            setBool ("routingParallel", false);
            setFloat ("masterMix", 0.58f);
            break;
        }
        case 16: // 6B — Classic Plate Lead
        {
            setInt ("delayAType", (int) DelayMode::Digital);
            setFloat ("delayATimeKnob", 0.08f);
            setFloat ("delayAFeedback", 0.10f);
            setFloat ("delayATone", 0.7f);
            setBool ("delayAToneHP", false);
            setFloat ("delayAMix", 0.22f);
            setBool ("delayAPingPong", true);
            setBool ("delayAFreeze", false);
            setFloat ("delayAP1", 0.5f);
            setFloat ("delayAP2", 0.5f);
            setInt ("delayATempo", 14);
            setInt ("delayBType", (int) DelayMode::Tape);
            setFloat ("delayBTimeKnob", 0.18f);
            setFloat ("delayBFeedback", 0.22f);
            setFloat ("delayBTone", 0.6f);
            setBool ("delayBToneHP", false);
            setFloat ("delayBMix", 0.20f);
            setBool ("delayBPingPong", false);
            setBool ("delayBFreeze", false);
            setFloat ("delayBP1", 0.5f);
            setFloat ("delayBP2", 0.5f);
            setInt ("delayBTempo", 14);
            setInt ("reverbType", (int) ReverbMode::Plate);
            setFloat ("reverbPreDelay", 45.0f);
            setFloat ("reverbDecay", 0.30f);
            setFloat ("reverbShimmer", 0.0f);
            setFloat ("reverbTone", 0.65f);
            setBool ("reverbToneHP", true);
            setFloat ("reverbMix", 0.32f);
            setBool ("reverbFreeze", false);
            setFloat ("reverbP1", 0.5f);
            setFloat ("reverbP2", 0.5f);
            setFloat ("vocalHpfFreq", 120.0f);
            setFloat ("vocalCompAmt", 0.55f);
            setFloat ("vocalDeEssAmt", 0.70f);
            setInt ("routingOrder", 0);
            setBool ("routingParallel", false);
            setFloat ("masterMix", 0.38f);
            break;
        }
        case 17: // 6C — Spring Pad
        {
            setInt ("delayAType", (int) DelayMode::Mod);
            setFloat ("delayATimeKnob", 0.30f);
            setFloat ("delayAFeedback", 0.38f);
            setFloat ("delayATone", 0.4f);
            setBool ("delayAToneHP", false);
            setFloat ("delayAMix", 0.35f);
            setBool ("delayAPingPong", true);
            setBool ("delayAFreeze", false);
            setFloat ("delayAP1", 0.5f);
            setFloat ("delayAP2", 0.5f);
            setInt ("delayATempo", 14);
            setInt ("delayBType", (int) DelayMode::Liquid);
            setFloat ("delayBTimeKnob", 0.58f);
            setFloat ("delayBFeedback", 0.42f);
            setFloat ("delayBTone", 0.45f);
            setBool ("delayBToneHP", false);
            setFloat ("delayBMix", 0.35f);
            setBool ("delayBPingPong", true);
            setBool ("delayBFreeze", false);
            setFloat ("delayBP1", 0.5f);
            setFloat ("delayBP2", 0.5f);
            setInt ("delayBTempo", 14);
            setInt ("reverbType", (int) ReverbMode::Spring);
            setFloat ("reverbPreDelay", 60.0f);
            setFloat ("reverbDecay", 0.55f);
            setFloat ("reverbShimmer", 0.20f);
            setFloat ("reverbTone", 0.5f);
            setBool ("reverbToneHP", false);
            setFloat ("reverbMix", 0.45f);
            setBool ("reverbFreeze", false);
            setFloat ("reverbP1", 0.5f);
            setFloat ("reverbP2", 0.5f);
            setFloat ("vocalHpfFreq", 100.0f);
            setFloat ("vocalCompAmt", 0.40f);
            setFloat ("vocalDeEssAmt", 0.60f);
            setInt ("routingOrder", 0);
            setBool ("routingParallel", false);
            setFloat ("masterMix", 0.62f);
            break;
        }
        // Bank 7 — Parallel & Wide Variations
        case 18: // 7A — Wide Parallel Wall
        {
            setInt ("delayAType", (int) DelayMode::Tape);
            setFloat ("delayATimeKnob", 0.45f);
            setFloat ("delayAFeedback", 0.42f);
            setFloat ("delayATone", 0.6f);
            setBool ("delayAToneHP", false);
            setFloat ("delayAMix", 0.30f);
            setBool ("delayAPingPong", true);
            setBool ("delayAFreeze", false);
            setFloat ("delayAP1", 0.5f);
            setFloat ("delayAP2", 0.5f);
            setInt ("delayATempo", 14);
            setInt ("delayBType", (int) DelayMode::TriMod);
            setFloat ("delayBTimeKnob", 0.68f);
            setFloat ("delayBFeedback", 0.45f);
            setFloat ("delayBTone", 0.55f);
            setBool ("delayBToneHP", false);
            setFloat ("delayBMix", 0.32f);
            setBool ("delayBPingPong", true);
            setBool ("delayBFreeze", false);
            setFloat ("delayBP1", 0.5f);
            setFloat ("delayBP2", 0.5f);
            setInt ("delayBTempo", 14);
            setInt ("reverbType", (int) ReverbMode::Hall);
            setFloat ("reverbPreDelay", 70.0f);
            setFloat ("reverbDecay", 0.65f);
            setFloat ("reverbShimmer", 0.30f);
            setFloat ("reverbTone", 0.7f);
            setBool ("reverbToneHP", true);
            setFloat ("reverbMix", 0.45f);
            setBool ("reverbFreeze", false);
            setFloat ("reverbP1", 0.5f);
            setFloat ("reverbP2", 0.5f);
            setFloat ("vocalHpfFreq", 95.0f);
            setFloat ("vocalCompAmt", 0.38f);
            setFloat ("vocalDeEssAmt", 0.52f);
            setInt ("routingOrder", 0);
            setBool ("routingParallel", true); // Parallel delays
            setFloat ("masterMix", 0.62f);
            break;
        }
        case 19: // 7B — Wide Pop Double
        {
            setInt ("delayAType", (int) DelayMode::Digital);
            setFloat ("delayATimeKnob", 0.05f);
            setFloat ("delayAFeedback", 0.08f);
            setFloat ("delayATone", 0.75f);
            setBool ("delayAToneHP", false);
            setFloat ("delayAMix", 0.22f);
            setBool ("delayAPingPong", true);
            setBool ("delayAFreeze", false);
            setFloat ("delayAP1", 0.5f);
            setFloat ("delayAP2", 0.5f);
            setInt ("delayATempo", 14);
            setInt ("delayBType", (int) DelayMode::TriMod);
            setFloat ("delayBTimeKnob", 0.10f);
            setFloat ("delayBFeedback", 0.15f);
            setFloat ("delayBTone", 0.7f);
            setBool ("delayBToneHP", false);
            setFloat ("delayBMix", 0.20f);
            setBool ("delayBPingPong", true);
            setBool ("delayBFreeze", false);
            setFloat ("delayBP1", 0.5f);
            setFloat ("delayBP2", 0.5f);
            setInt ("delayBTempo", 14);
            setInt ("reverbType", (int) ReverbMode::Plate);
            setFloat ("reverbPreDelay", 40.0f);
            setFloat ("reverbDecay", 0.22f);
            setFloat ("reverbShimmer", 0.0f);
            setFloat ("reverbTone", 0.65f);
            setBool ("reverbToneHP", true);
            setFloat ("reverbMix", 0.28f);
            setBool ("reverbFreeze", false);
            setFloat ("reverbP1", 0.5f);
            setFloat ("reverbP2", 0.5f);
            setFloat ("vocalHpfFreq", 125.0f);
            setFloat ("vocalCompAmt", 0.48f);
            setFloat ("vocalDeEssAmt", 0.68f);
            setInt ("routingOrder", 0);
            setBool ("routingParallel", true); // Parallel delays
            setFloat ("masterMix", 0.38f);
            break;
        }
        case 20: // 7C — Wide Ethereal Pad
        {
            setInt ("delayAType", (int) DelayMode::Crystal);
            setFloat ("delayATimeKnob", 0.58f);
            setFloat ("delayAFeedback", 0.52f);
            setFloat ("delayATone", 0.55f);
            setBool ("delayAToneHP", false);
            setFloat ("delayAMix", 0.42f);
            setBool ("delayAPingPong", true);
            setBool ("delayAFreeze", false);
            setFloat ("delayAP1", 0.7f);
            setFloat ("delayAP2", 0.3f);
            setInt ("delayATempo", 14);
            setInt ("delayBType", (int) DelayMode::Rainbow);
            setFloat ("delayBTimeKnob", 0.70f);
            setFloat ("delayBFeedback", 0.50f);
            setFloat ("delayBTone", 0.6f);
            setBool ("delayBToneHP", false);
            setFloat ("delayBMix", 0.40f);
            setBool ("delayBPingPong", true);
            setBool ("delayBFreeze", false);
            setFloat ("delayBP1", 0.5f);
            setFloat ("delayBP2", 0.5f);
            setInt ("delayBTempo", 14);
            setInt ("reverbType", (int) ReverbMode::Mod);
            setFloat ("reverbPreDelay", 85.0f);
            setFloat ("reverbDecay", 0.90f);
            setFloat ("reverbShimmer", 0.55f);
            setFloat ("reverbTone", 0.65f);
            setBool ("reverbToneHP", true);
            setFloat ("reverbMix", 0.62f);
            setBool ("reverbFreeze", false);
            setFloat ("reverbP1", 0.5f);
            setFloat ("reverbP2", 0.5f);
            setFloat ("vocalHpfFreq", 110.0f);
            setFloat ("vocalCompAmt", 0.42f);
            setFloat ("vocalDeEssAmt", 0.62f);
            setInt ("routingOrder", 0);
            setBool ("routingParallel", true); // Parallel delays
            setFloat ("masterMix", 0.72f);
            break;
        }
        // Bank 8 — Legacy & Signature Variations
        case 21: // 8A — Classic TDL3 Wall
        {
            setInt ("delayAType", (int) DelayMode::Tape);
            setFloat ("delayATimeKnob", 0.48f);
            setFloat ("delayAFeedback", 0.42f);
            setFloat ("delayATone", 0.6f);
            setBool ("delayAToneHP", false);
            setFloat ("delayAMix", 0.28f);
            setBool ("delayAPingPong", true);
            setBool ("delayAFreeze", false);
            setFloat ("delayAP1", 0.5f);
            setFloat ("delayAP2", 0.5f);
            setInt ("delayATempo", 14);
            setInt ("delayBType", (int) DelayMode::TriMod);
            setFloat ("delayBTimeKnob", 0.71f);
            setFloat ("delayBFeedback", 0.48f);
            setFloat ("delayBTone", 0.55f);
            setBool ("delayBToneHP", false);
            setFloat ("delayBMix", 0.35f);
            setBool ("delayBPingPong", true);
            setBool ("delayBFreeze", false);
            setFloat ("delayBP1", 0.5f);
            setFloat ("delayBP2", 0.5f);
            setInt ("delayBTempo", 14);
            setInt ("reverbType", (int) ReverbMode::Hall);
            setFloat ("reverbPreDelay", 65.0f);
            setFloat ("reverbDecay", 0.65f);
            setFloat ("reverbShimmer", 0.32f);
            setFloat ("reverbTone", 0.75f);
            setBool ("reverbToneHP", true);
            setFloat ("reverbMix", 0.45f);
            setBool ("reverbFreeze", false);
            setFloat ("reverbP1", 0.5f);
            setFloat ("reverbP2", 0.5f);
            setFloat ("vocalHpfFreq", 95.0f);
            setFloat ("vocalCompAmt", 0.40f);
            setFloat ("vocalDeEssAmt", 0.55f);
            setInt ("routingOrder", 0);
            setBool ("routingParallel", false);
            setFloat ("masterMix", 0.60f);
            // Ducker settings matching 1A
            setFloat ("duckerAmt", 0.35f);
            setFloat ("duckerRel", 220.0f);
            break;
        }
        case 22: // 8B — Classic TDL3 Lead
        {
            setInt ("delayAType", (int) DelayMode::TriMod);
            setFloat ("delayATimeKnob", 0.044f);
            setFloat ("delayAFeedback", 0.15f);
            setFloat ("delayATone", 0.4f);
            setBool ("delayAToneHP", false);
            setFloat ("delayAMix", 0.25f);
            setBool ("delayAPingPong", true);
            setBool ("delayAFreeze", false);
            setFloat ("delayAP1", 0.5f);
            setFloat ("delayAP2", 0.5f);
            setInt ("delayATempo", 14);
            setInt ("delayBType", (int) DelayMode::Digital);
            setFloat ("delayBTimeKnob", 0.70f);
            setFloat ("delayBFeedback", 0.28f);
            setFloat ("delayBTone", 0.55f);
            setBool ("delayBToneHP", false);
            setFloat ("delayBMix", 0.22f);
            setBool ("delayBPingPong", false);
            setBool ("delayBFreeze", false);
            setFloat ("delayBP1", 0.5f);
            setFloat ("delayBP2", 0.5f);
            setInt ("delayBTempo", 14);
            setInt ("reverbType", (int) ReverbMode::Plate);
            setFloat ("reverbPreDelay", 45.0f);
            setFloat ("reverbDecay", 0.24f);
            setFloat ("reverbShimmer", 0.0f);
            setFloat ("reverbTone", 0.55f);
            setBool ("reverbToneHP", true);
            setFloat ("reverbMix", 0.30f);
            setBool ("reverbFreeze", false);
            setFloat ("reverbP1", 0.5f);
            setFloat ("reverbP2", 0.5f);
            setFloat ("vocalHpfFreq", 100.0f);
            setFloat ("vocalCompAmt", 0.50f);
            setFloat ("vocalDeEssAmt", 0.60f);
            setInt ("routingOrder", 0);
            setBool ("routingParallel", false);
            setFloat ("masterMix", 0.45f);
            setFloat ("duckerAmt", 0.45f);
            setFloat ("duckerRel", 160.0f);
            break;
        }
        case 23: // 8C — Classic TDL3 Pad
        {
            setInt ("delayAType", (int) DelayMode::Crystal);
            setFloat ("delayATimeKnob", 0.61f);
            setFloat ("delayAFeedback", 0.55f);
            setFloat ("delayATone", 0.5f);
            setBool ("delayAToneHP", false);
            setFloat ("delayAMix", 0.40f);
            setBool ("delayAPingPong", true);
            setBool ("delayAFreeze", false);
            setFloat ("delayAP1", 0.6f);
            setFloat ("delayAP2", 0.4f);
            setInt ("delayATempo", 14);
            setInt ("delayBType", (int) DelayMode::Liquid);
            setFloat ("delayBTimeKnob", 0.76f);
            setFloat ("delayBFeedback", 0.50f);
            setFloat ("delayBTone", 0.5f);
            setBool ("delayBToneHP", false);
            setFloat ("delayBMix", 0.40f);
            setBool ("delayBPingPong", true);
            setBool ("delayBFreeze", false);
            setFloat ("delayBP1", 0.5f);
            setFloat ("delayBP2", 0.5f);
            setInt ("delayBTempo", 14);
            setInt ("reverbType", (int) ReverbMode::Mod);
            setFloat ("reverbPreDelay", 80.0f);
            setFloat ("reverbDecay", 1.0f);
            setFloat ("reverbShimmer", 0.55f);
            setFloat ("reverbTone", 0.6f);
            setBool ("reverbToneHP", true);
            setFloat ("reverbMix", 0.60f);
            setBool ("reverbFreeze", false);
            setFloat ("reverbP1", 0.5f);
            setFloat ("reverbP2", 0.5f);
            setFloat ("vocalHpfFreq", 110.0f);
            setFloat ("vocalCompAmt", 0.45f);
            setFloat ("vocalDeEssAmt", 0.65f);
            setInt ("routingOrder", 0);
            setBool ("routingParallel", false);
            setFloat ("masterMix", 0.70f);
            setFloat ("duckerAmt", 0.50f);
            setFloat ("duckerRel", 300.0f);
            break;
        }
        case 24: // Devin Townsend — Vocal Ambient Wash
        {
            // Vocal Pre: HPF 100Hz, 4:1 compression, aggressive de-esser
            setFloat ("vocalHpfFreq", 100.0f);
            setFloat ("vocalCompAmt", 1.0f);
            setFloat ("vocalDeEssAmt", 0.70f);

            // Delay A: Crystal, 1/8 note, 45% FB, +12st octave + -12st sub-octave, LPF 4kHz
            setInt ("delayAType", (int) DelayMode::Crystal);
            setFloat ("delayATimeKnob", 0.5f);
            setFloat ("delayAFeedback", 0.45f);
            setFloat ("delayATone", 0.20f);   // LPF ~4kHz
            setBool ("delayAToneHP", false);
            setFloat ("delayAMix", 0.50f);
            setBool ("delayAPingPong", true);
            setBool ("delayAFreeze", false);
            setFloat ("delayAP1", 0.60f);     // octave blend
            setFloat ("delayAP2", 0.30f);     // sub-octave blend
            setInt ("delayATempo", 9);        // eighth note

            // Delay B: Dyna (dynamic), dotted 1/8, 65% FB, sidechain ducking
            setInt ("delayBType", (int) DelayMode::Dyna);
            setFloat ("delayBTimeKnob", 0.5f);
            setFloat ("delayBFeedback", 0.65f);
            setFloat ("delayBTone", 0.5f);
            setBool ("delayBToneHP", false);
            setFloat ("delayBMix", 0.50f);
            setBool ("delayBPingPong", true);
            setBool ("delayBFreeze", false);
            setFloat ("delayBP1", 0.5f);
            setFloat ("delayBP2", 0.5f);
            setInt ("delayBTempo", 10);       // dotted eighth

            // Reverb: Mod, infinite freeze, 12-15s decay, slow 0.2Hz modulation
            setInt ("reverbType", (int) ReverbMode::Mod);
            setFloat ("reverbPreDelay", 30.0f);
            setFloat ("reverbDecay", 1.0f);   // max decay
            setFloat ("reverbShimmer", 0.0f);
            setFloat ("reverbTone", 0.5f);
            setBool ("reverbToneHP", true);
            setFloat ("reverbMix", 1.0f);     // 100% wet on reverb itself
            setBool ("reverbFreeze", true);   // infinite
            setFloat ("reverbP1", 0.5f);      // modulation rate ~0.2Hz
            setFloat ("reverbP2", 0.40f);     // modulation depth 40%

            // Routing: A -> B -> Reverb (series)
            setInt ("routingOrder", 0);
            setBool ("routingParallel", false);

            // Master mix: wet blended at -12dB under dry
            setFloat ("masterMix", 0.16f);

            // Ducker: -6dB while singing, blooms in pauses
            setFloat ("duckerAmt", 0.50f);
            setFloat ("duckerRel", 200.0f);
            break;
        }
        default:
            break;
    }

    // Push APVTS values into DSP engines
    updateAllParametersFromAPVTS();
}

void PluginProcessor::setCurrentProgram (int index)
{
    loadPreset (index);
}

void PluginProcessor::changeProgramName (int /*index*/, const juce::String& /*newName*/)
{
    // Not implemented - preset names are fixed
}

const juce::String PluginProcessor::getProgramName (int index)
{
    switch (index)
    {
        case 0:  return "1A - Ambient Vocal Wash";
        case 1:  return "1B - Pop Vocal Doubler";
        case 2:  return "1C - Ethereal Choir Pad";
        case 3:  return "2A - Deep Canyon Dub";
        case 4:  return "2B - Vintage Tape Slap";
        case 5:  return "2C - Dark Cathedral";
        case 6:  return "3A - Shimmering Skies";
        case 7:  return "3B - Airy Pop Double";
        case 8:  return "3C - Celestial Choir";
        case 9:  return "4A - Rhythmic Delay Wall";
        case 10: return "4B - Groove Doubler";
        case 11: return "4C - Rhythmic Pad";
        case 12: return "5A - Fractured Glitch";
        case 13: return "5B - Lo-Fi Texture";
        case 14: return "5C - Frozen Shimmer";
        case 15: return "6A - Spring Tank";
        case 16: return "6B - Classic Plate";
        case 17: return "6C - Spring Pad";
        case 18: return "7A - Wide Parallel Wall";
        case 19: return "7B - Wide Pop Double";
        case 20: return "7C - Wide Ethereal";
        case 21: return "8A - TDL3 Classic Wall";
        case 22: return "8B - TDL3 Classic Lead";
        case 23: return "8C - TDL3 Classic Pad";
        case 24: return "Devin - Vocal Ambient Wash";
        default: return juce::String (index + 1) + " - User Preset";
    }
}

void PluginProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::MemoryOutputStream stream (destData, false);
    apvts.state.writeToStream (stream);
}

void PluginProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto tree = juce::ValueTree::readFromData (data, sizeInBytes);
    if (tree.isValid())
        apvts.replaceState (tree);
}

int PluginProcessor::getNumParameters() { return static_cast<int> (parameterIDs.size()); }
float PluginProcessor::getParameter (int index) 
{ 
    if (auto* p = apvts.getParameter (parameterIDs[static_cast<size_t> (index)]))
        return p->getValue();
    return 0.0f;
}
void PluginProcessor::setParameter (int index, float value) 
{ 
    if (auto* p = apvts.getParameter (parameterIDs[static_cast<size_t> (index)]))
        p->setValueNotifyingHost (value);
}
const juce::String PluginProcessor::getParameterName (int index) 
{ 
    if (auto* p = apvts.getParameter (parameterIDs[static_cast<size_t> (index)]))
        return p->getName (static_cast<int> (index));
    return {};
}
const juce::String PluginProcessor::getParameterText (int index) 
{ 
    if (auto* p = apvts.getParameter (parameterIDs[static_cast<size_t> (index)]))
        return p->getCurrentValueAsText();
    return {};
}

//==============================================================================
juce::AudioProcessorEditor* PluginProcessor::createEditor()
{
    return new PluginEditor (*this);
}

} // namespace OceanVoice

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new OceanVoice::PluginProcessor();
}
