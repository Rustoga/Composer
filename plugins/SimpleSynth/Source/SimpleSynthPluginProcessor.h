#pragma once

#include <JuceHeader.h>

//==============================================================================
// Oscillator waveform
enum OscWaveform : int
{
    Sine = 0,
    Saw,
    Square,
    Triangle
};

//==============================================================================
// A single synth voice.
class SimpleVoice  : public juce::SynthesiserVoice
{
public:
    SimpleVoice() = default;
    ~SimpleVoice() override = default;

    bool canPlaySound (juce::SynthesiserSound* sound) override
    {
        return dynamic_cast<juce::SynthesiserSound*> (sound) != nullptr;
    }

    void startNote (int midiNoteNumber, float velocity,
                    juce::SynthesiserSound*, int /*currentPitchWheelPosition*/) override
    {
        currentFrequency = juce::MidiMessage::getMidiNoteInHertz (midiNoteNumber);
        level = velocity;
        phase = 0.0f;
        envState = EnvAttack;
        envLevel = 0.01f;
        updateEnvelopeCoeffs();
    }

    void stopNote (float /*velocity*/, bool allowTailOff) override
    {
        if (allowTailOff)
        {
            envState = EnvRelease;
        }
        else
        {
            envState = EnvOff;
            envLevel = 0.0f;
            clearCurrentNote();
        }
    }

    void pitchWheelMoved (int) override {}
    void controllerMoved (int, int) override {}

    void prepare (double sampleRate, int /*samplesPerBlock*/)
    {
        this->sampleRate = sampleRate;
        invSampleRate = (float) (1.0 / sampleRate);
        updateEnvelopeCoeffs();
        filter.reset();
        filter.setCutoffFrequency (filterCutoff);
        filter.setResonance (filterResonance);
    }

    void setSampleRate (double newRate)
    {
        if (newRate > 0.0)
        {
            sampleRate = newRate;
            invSampleRate = (float) (1.0 / newRate);
            updateEnvelopeCoeffs();
        }
    }

    // Parameter setters (called from processBlock before rendering)
    void setOscWaveform (OscWaveform w)  { oscWaveform = w; }
    void setOsc1Level (float v)          { osc1Level = v; }
    void setOsc2Level (float v)          { osc2Level = v; }
    void setDetuneCents (float v)        { detuneCents = v; }
    void setFilterCutoff (float v)       { filterCutoff = v; filter.setCutoffFrequency (v); }
    void setFilterResonance (float v)    { filterResonance = v; filter.setResonance (v); }
    void setAttack (float v)             { attack = v; updateEnvelopeCoeffs(); }
    void setDecay (float v)              { decay = v; updateEnvelopeCoeffs(); }
    void setSustain (float v)            { sustain = v; }
    void setRelease (float v)            { release = v; updateEnvelopeCoeffs(); }
    void setVolume (float v)             { volume = v; }

    void renderNextBlock (juce::AudioBuffer<float>& outputBuffer, int startSample, int numSamples) override
    {
        if (!isVoiceActive()) return;

        auto* left = outputBuffer.getWritePointer (0, startSample);
        auto* right = outputBuffer.getNumChannels() > 1 ? outputBuffer.getWritePointer (1, startSample) : left;

        const float detuneRatio = std::pow (2.0f, detuneCents / 1200.0f);
        const float osc2Freq = currentFrequency * detuneRatio;

        for (int i = 0; i < numSamples; ++i)
        {
            // Envelope
            processEnvelope();
            float env = envLevel;

            // Oscillators
            phase += currentFrequency * invSampleRate;
            if (phase >= 1.0f) phase -= 1.0f;
            float osc1 = getOscSample (phase);

            float phase2 = phase + detuneCents * 0.001f; // simple detune offset
            float osc2 = getOscSample (fmodf (phase2, 1.0f));

            float osc = osc1 * osc1Level + osc2 * osc2Level;

            // Filter
            float filtered = filter.processSample (osc);

            // Volume + envelope
            float out = filtered * env * volume;

            // Soft clip
            if (out > 1.0f)  out = 1.0f;
            if (out < -1.0f) out = -1.0f;

            left[i] = out;
            if (right != left) right[i] = out;
        }
    }

private:
    enum EnvState { EnvOff, EnvAttack, EnvDecay, EnvSustain, EnvRelease };

    void processEnvelope()
    {
        switch (envState)
        {
            case EnvAttack:
                envLevel += (1.0f - envLevel) * (1.0f - attackCoeff);
                if (envLevel >= 0.999f) { envLevel = 1.0f; envState = EnvDecay; }
                break;
            case EnvDecay:
                envLevel += (sustain - envLevel) * (1.0f - decayCoeff);
                if (std::abs (envLevel - sustain) < 0.001f) { envLevel = sustain; envState = EnvSustain; }
                break;
            case EnvSustain:
                envLevel = sustain;
                break;
            case EnvRelease:
                envLevel *= releaseCoeff;
                if (envLevel < 0.0001f) { envLevel = 0.0f; envState = EnvOff; clearCurrentNote(); }
                break;
            case EnvOff:
                envLevel = 0.0f;
                break;
        }
    }

    void updateEnvelopeCoeffs()
    {
        auto coeff = [this] (float seconds)
        {
            if (seconds <= 0.001f) return 0.0f;
            return std::expf (-1.0f / (seconds * (float)sampleRate));
        };
        attackCoeff = coeff (attack);
        decayCoeff  = coeff (decay);
        releaseCoeff = coeff (release);
    }

    float getOscSample (float phase)
    {
        const float angle = 2.0f * juce::MathConstants<float>::pi * phase;
        switch (oscWaveform)
        {
            case Sine:      return std::sin (angle);
            case Saw:       return 2.0f * phase - 1.0f;
            case Square:    return (phase < 0.5f) ? 1.0f : -1.0f;
            case Triangle:  return 2.0f * std::fabs (phase - 0.5f) - 1.0f;
        }
        return 0.0f;
    }

    double sampleRate = 44100.0;
    float invSampleRate = 0.0f;

    float currentFrequency = 440.0f;
    float phase = 0.0f;
    float level = 0.5f;

    OscWaveform oscWaveform = Saw;
    float osc1Level = 0.7f;
    float osc2Level = 0.3f;
    float detuneCents = 7.0f;

    juce::dsp::StateVariableFilter::Filter<float> filter;
    float filterCutoff = 2000.0f;
    float filterResonance = 0.7f;

    float attack = 0.05f;
    float decay = 0.2f;
    float sustain = 0.6f;
    float release = 0.4f;
    float volume = 0.5f;

    float attackCoeff = 0.0f;
    float decayCoeff = 0.0f;
    float releaseCoeff = 0.0f;

    EnvState envState = EnvOff;
    float envLevel = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SimpleVoice)
};

//==============================================================================
class SimpleSound  : public juce::SynthesiserSound
{
public:
    bool appliesToNote (int) override       { return true; }
    bool appliesToChannel (int) override    { return true; }
};

//==============================================================================
class SimpleSynthAudioProcessor  : public juce::AudioProcessor
{
public:
    SimpleSynthAudioProcessor();
    ~SimpleSynthAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getParameterTree() { return parameters; }

private:
    juce::AudioProcessorValueTreeState parameters;
    juce::Synthesiser synthesiser;
    juce::MidiKeyboardState keyboardState;

    void updateVoiceParams();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SimpleSynthAudioProcessor)
};

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();
