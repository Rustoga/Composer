#include "SimpleSynthPluginProcessor.h"
#include "SimpleSynthPluginEditor.h"

#include <cmath>

//==============================================================================
SimpleSynthAudioProcessor::SimpleSynthAudioProcessor()
    : parameters (*this, nullptr, juce::Identifier ("SimpleSynth"),
        juce::AudioProcessorValueTreeState::ParameterLayout (
            std::make_unique<juce::AudioParameterInt> ("waveform", "Waveform", 0, 3, 1),
            std::make_unique<juce::AudioParameterFloat> ("osc1Level", "Osc 1 Level", 0.0f, 1.0f, 0.7f),
            std::make_unique<juce::AudioParameterFloat> ("osc2Level", "Osc 2 Level", 0.0f, 1.0f, 0.3f),
            std::make_unique<juce::AudioParameterFloat> ("detune", "Detune (cents)", -24.0f, 24.0f, 7.0f),
            std::make_unique<juce::AudioParameterFloat> ("filterCutoff", "Filter Cutoff", 50.0f, 8000.0f, 2000.0f),
            std::make_unique<juce::AudioParameterFloat> ("filterResonance", "Filter Resonance", 0.1f, 5.0f, 0.7f),
            std::make_unique<juce::AudioParameterFloat> ("attack", "Attack", 0.001f, 2.0f, 0.05f),
            std::make_unique<juce::AudioParameterFloat> ("decay", "Decay", 0.001f, 2.0f, 0.2f),
            std::make_unique<juce::AudioParameterFloat> ("sustain", "Sustain", 0.0f, 1.0f, 0.6f),
            std::make_unique<juce::AudioParameterFloat> ("release", "Release", 0.001f, 2.0f, 0.4f),
            std::make_unique<juce::AudioParameterFloat> ("volume", "Volume", 0.0f, 1.0f, 0.5f)
        ))
{
    synthesiser.addSound (new SimpleSound());
    for (int i = 0; i < 4; ++i)
        synthesiser.addVoice (new SimpleVoice());
}

SimpleSynthAudioProcessor::~SimpleSynthAudioProcessor() {}

void SimpleSynthAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    synthesiser.setCurrentPlaybackSampleRate (sampleRate);

    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = (juce::uint32) samplesPerBlock;
    spec.numChannels = 1;

    for (int i = 0; i < synthesiser.getNumVoices(); ++i)
    {
        if (auto* voice = dynamic_cast<SimpleVoice*> (synthesiser.getVoice (i)))
        {
            voice->prepare (sampleRate, samplesPerBlock);
        }
    }

    updateVoiceParams();
}

void SimpleSynthAudioProcessor::releaseResources() {}

void SimpleSynthAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    const int totalNumInputChannels  = buffer.getNumChannels();
    const int totalNumOutputChannels = buffer.getNumChannels();

    for (int i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear (i, 0, buffer.getNumSamples());

    updateVoiceParams();

    keyboardState.processNextMidiBuffer (midiMessages, 0, buffer.getNumSamples(), true);
    synthesiser.renderNextBlock (buffer, midiMessages, 0, buffer.getNumSamples());
}

void SimpleSynthAudioProcessor::updateVoiceParams()
{
    const OscWaveform waveform = (OscWaveform) (int) *parameters.getRawParameterValue ("waveform");
    const float osc1Level  = *parameters.getRawParameterValue ("osc1Level");
    const float osc2Level  = *parameters.getRawParameterValue ("osc2Level");
    const float detune     = *parameters.getRawParameterValue ("detune");
    const float filterCutoff    = *parameters.getRawParameterValue ("filterCutoff");
    const float filterResonance = *parameters.getRawParameterValue ("filterResonance");
    const float attack  = *parameters.getRawParameterValue ("attack");
    const float decay   = *parameters.getRawParameterValue ("decay");
    const float sustain = *parameters.getRawParameterValue ("sustain");
    const float release = *parameters.getRawParameterValue ("release");
    const float volume  = *parameters.getRawParameterValue ("volume");

    for (int i = 0; i < synthesiser.getNumVoices(); ++i)
    {
        if (auto* voice = dynamic_cast<SimpleVoice*> (synthesiser.getVoice (i)))
        {
            voice->setOscWaveform (waveform);
            voice->setOsc1Level (osc1Level);
            voice->setOsc2Level (osc2Level);
            voice->setDetuneCents (detune);
            voice->setFilterCutoff (filterCutoff);
            voice->setFilterResonance (filterResonance);
            voice->setAttack (attack);
            voice->setDecay (decay);
            voice->setSustain (sustain);
            voice->setRelease (release);
            voice->setVolume (volume);
        }
    }
}

void SimpleSynthAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = parameters.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void SimpleSynthAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState (getXmlFromBinary (data, sizeInBytes));
    if (xmlState.get() != nullptr)
        parameters.replaceState (juce::ValueTree::fromXml (*xmlState));
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SimpleSynthAudioProcessor();
}
