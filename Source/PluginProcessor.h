#pragma once

#include <atomic>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "DSP/VocalPreProcessor.h"
#include "DSP/DelayEngine.h"
#include "DSP/RoutingMatrix.h"
#include "DSP/ShimmerReverb.h"
#include "DSP/StereoLooper.h"

namespace OceanVoice {

//==============================================================================
// Test Audition Engine: built-in clap + drag-drop WAV/AIFF slot
// Lock-free, zero-allocation in processBlock
class TestAuditionEngine
{
public:
    TestAuditionEngine() = default;

    void prepare (double sampleRate, int samplesPerBlock)
    {
        this->sampleRate = sampleRate;
        testBuf.setSize (2, static_cast<int> (0.250 * sampleRate) + 16);
        testBuf.clear();
        generateBuiltinClap();
        testWritePos = 0;
        testPlaying = false;
        testLooping = false;
        testReadPos = 0;
        testLoopTailSamples = static_cast<int> (2.0 * sampleRate);
    }

    void reset()
    {
        testPlaying = false;
        testReadPos = 0;
        testBuf.clear();
        generateBuiltinClap();
    }

    void loadFile (const juce::File& file)
    {
        juce::AudioFormatManager formatManager;
        formatManager.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (file));
        if (!reader) return;

        const int numCh = (reader->numChannels < 2) ? reader->numChannels : 2;
        const int total = static_cast<int> (reader->lengthInSamples);
        juce::AudioBuffer<float> src (numCh, total);
        reader->read (&src, 0, total, 0, true, true);

        // Simple linear resample to host sampleRate
        testBuf.setSize (2, total, false, false, true);
        testBuf.clear();

        const float ratio = static_cast<float> (reader->sampleRate / sampleRate);

        for (int ch = 0; ch < 2; ++ch)
        {
            const float* srcCh = src.getReadPointer (ch < numCh ? ch : 0);
            float* dstCh = testBuf.getWritePointer (ch);
            float phase = 0.0f;

            for (int i = 0; i < total; ++i)
            {
                int idx0 = static_cast<int> (phase);
                int idx1 = (idx0 + 1) % total;
                float frac = phase - static_cast<float> (idx0);
                dstCh[i] = srcCh[idx0] * (1.0f - frac) + srcCh[idx1] * frac;
                phase += ratio;
                while (phase >= static_cast<float> (total))
                    phase -= static_cast<float> (total);
            }
        }

        testPlaying = false;
        testReadPos = 0;
        testLooping = false;
    }

    void generateBuiltinClap()
    {
        const int len = static_cast<int> (0.180 * sampleRate);
        testBuf.setSize (2, len, false, false, true);
        testBuf.clear();

        const float decay = 45.0f / static_cast<float> (sampleRate);
        auto& rng = juce::Random::getSystemRandom();

        for (int i = 0; i < len; ++i)
        {
            const float t = static_cast<float> (i) / static_cast<float> (len);
            const float env = std::exp (-t * decay);
            const float noiseL = (rng.nextFloat() * 2.0f - 1.0f) * env * 0.9f;
            const float noiseR = (rng.nextFloat() * 2.0f - 1.0f) * env * 0.85f;
            const float bodyL  = std::sin (t * juce::MathConstants<float>::twoPi * 60.0f) * env * 0.4f;
            const float bodyR  = std::sin (t * juce::MathConstants<float>::twoPi * 55.0f) * env * 0.38f;
            testBuf.setSample (0, i, noiseL + bodyL);
            testBuf.setSample (1, i, noiseR + bodyR);
        }

        testPlaying = false;
        testReadPos = 0;
    }

    void trigger() { testPlaying = true; testReadPos = 0; }
    void setLooping (bool loop) { testLooping = loop; }

    void process (juce::AudioBuffer<float>& buffer)
    {
        if (!testPlaying) return;

        const int numSamples = buffer.getNumSamples();
        const int numChannels = buffer.getNumChannels();
        const int testLen = testBuf.getNumSamples();

        for (int n = 0; n < numSamples; ++n)
        {
            const float sL = testBuf.getSample (0, testReadPos);
            const float sR = testBuf.getNumChannels() > 1 ? testBuf.getSample (1, testReadPos) : sL;

            buffer.setSample (0, n, buffer.getSample (0, n) + sL * 0.6f);
            if (numChannels > 1)
                buffer.setSample (1, n, buffer.getSample (1, n) + sR * 0.6f);

            ++testReadPos;
            if (testReadPos >= testLen)
            {
                if (testLooping)
                {
                    testReadPos = 0;
                    testReadPos += testLoopTailSamples;
                    if (testReadPos >= testLen + testLoopTailSamples)
                        testReadPos = 0;
                }
                else
                {
                    testPlaying = false;
                }
            }
        }
    }

    bool isPlaying() const noexcept { return testPlaying; }
    bool isLooping() const noexcept { return testLooping; }

private:
    double sampleRate = 44100.0;
    juce::AudioBuffer<float> testBuf;
    int testReadPos = 0;
    int testWritePos = 0;
    int testLoopTailSamples = 0;
    bool testPlaying = false;
    bool testLooping = false;
};

//==============================================================================
class PluginProcessor : public juce::AudioProcessor,
                        public juce::AudioProcessorValueTreeState::Listener
{
public:
    PluginProcessor();
    ~PluginProcessor() override;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioBuffer<float> dryBuffer; // pre-allocated in prepareToPlay, zero-heap in processBlock
    //==============================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    //==============================================================================
    const juce::String getName() const override { return "OceanVoice"; }
    int getNumParameters() override;
    float getParameter (int index) override;
    void setParameter (int index, float value) override;

    const juce::String getParameterName (int index) override;
    const juce::String getParameterText (int index) override;

    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }

    double getTailLengthSeconds() const override { return 30.0; }

    //==============================================================================
    int getNumPrograms() override { return 25; }
    int getCurrentProgram() override { return currentPresetIndex; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    //==============================================================================
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================================
    void parameterChanged (const juce::String& parameterID, float newValue) override;

    //==============================================================================
    // MIDI CC handling (Channel 1, per MOOER Ocean Machine map)
    //==============================================================================
    void handleMidiCC (int channel, int ccNumber, int ccValue);

    // Accessors for editor
    VocalPreProcessor& getVocalPreProcessor() noexcept { return vocalPre; }
    DelayEngine& getDelayA() noexcept { return delayA; }
    DelayEngine& getDelayB() noexcept { return delayB; }
    ShimmerReverb& getReverb() noexcept { return reverb; }
    StereoLooper& getLooper() noexcept { return looper; }
    RoutingMatrix& getRoutingMatrix() noexcept { return routingMatrix; }
    TestAuditionEngine& getTestAudition() noexcept { return testAudition; }

    float getGlobalMix() const noexcept { return masterMix; }
    float getGainReductionDb() const noexcept { return currentGRdB; }
    float getLimiterReductionDb() const noexcept { return limiterGRdB; }
    bool getKillDry() const noexcept { return killDry; }
    bool getMicEnabled() const noexcept { return micEnabled.load(); }
    float getInputLevel()  const noexcept { return inputLevel.load(); }
    float getOutputLevel() const noexcept { return outputLevel.load(); }

    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }

private:
    //==============================================================================
    juce::AudioProcessorValueTreeState apvts { *this, nullptr, "Parameters", createParameterLayout() };

    // Parameter IDs for index-based access
    std::vector<juce::String> parameterIDs;

    // DSP modules
    TestAuditionEngine testAudition;
    VocalPreProcessor vocalPre;
    DelayEngine delayA;
    DelayEngine delayB;
    ShimmerReverb reverb;
    StereoLooper looper;
    RoutingMatrix routingMatrix;
    juce::dsp::Limiter<float> brickwallLimiter;

    // Parameter references (non-owning)
    juce::RangedAudioParameter* masterMixParam = nullptr;
    juce::RangedAudioParameter* inputTrimParam = nullptr;
    juce::RangedAudioParameter* outputTrimParam = nullptr;
    juce::RangedAudioParameter* killDryParam = nullptr;
    juce::RangedAudioParameter* micEnabledParam = nullptr;

    // Brickwall safety limiter: -0.3 dBFS ceiling, 1ms attack, 60ms release
    float limiterGRdB = 0.0f;

    // Live mic mute toggle
    std::atomic<bool> micEnabled { true };

    // 250 Hz output high-pass on wet tail (Devin vocal wash)
    juce::dsp::IIR::Filter<float> outputHpf[2];

    // MIDI CC tracking
    int currentPresetIndex = 0;
    float currentGRdB = 0.0f;
    float masterMix = 0.55f;
    bool killDry = false;

    // Host tempo / transport
    float hostBpm = 120.0f;
    bool hostIsPlaying = false;

    // Real-time level metering (thread-safe via atomic)
    std::atomic<float> inputLevel  { 0.0f };
    std::atomic<float> outputLevel { 0.0f };

    // Looper transport state tracking
    bool prevLooperRecord = false;
    bool prevLooperPlay = false;
    bool prevLooperStop = false;
    bool prevLooperClear = false;

    //==============================================================================
    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    void updateAllParametersFromAPVTS();
    void loadPreset (int presetIndex);
    void updateRoutingFromAPVTS();
    void handleLooperTransport();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginProcessor)
};

} // namespace OceanVoice
