#pragma once

#include <JuceHeader.h>
#include <random>

class VocAbysAudioProcessorEditor;

//==============================================================================
// Space/Room IR Types
//==============================================================================
enum class SpaceType : int
{
    None        = 0,
    SmallRoom   = 1,
    MediumRoom  = 2,
    LargeHall   = 3,
    Cathedral   = 4,
    Cave        = 5,
    Abyss       = 6,
    Plate       = 7,
    Spring      = 8,
    SpaceCount  = 9
};

//==============================================================================
// Effect Types
//==============================================================================
struct EffectState
{
    bool enabled = false;
    float mix = 0.0f;
    float param1 = 0.0f;
    float param2 = 0.0f;
};

//==============================================================================
// Simple Convolution Reverb for Space IRs
//==============================================================================
class SimpleConvolution
{
public:
    void prepare (double sampleRate, int maxBlockSize)
    {
        sr = sampleRate;
        irLength = 0;
        writePos = 0;
        stateL.assign (maxBlockSize, 0.0f);
        stateR.assign (maxBlockSize, 0.0f);
    }
    
    void loadIR (const juce::AudioBuffer<float>& ir)
    {
        irBufferL = ir.getReadPointer (0);
        irBufferR = (ir.getNumChannels() > 1) ? ir.getReadPointer (1) : ir.getReadPointer (0);
        irLength = ir.getNumSamples();
        writePos = 0;
        std::fill (stateL.begin(), stateL.end(), 0.0f);
        std::fill (stateR.begin(), stateR.end(), 0.0f);
    }
    
    void setEnabled (bool e) { enabled = e; }
    void setMix (float m) { mix = juce::jlimit (0.0f, 1.0f, m); }
    
    void process (juce::AudioBuffer<float>& buffer)
    {
        if (!enabled || irLength == 0) return;
        
        const int numSamples = buffer.getNumSamples();
        auto* left = buffer.getWritePointer (0);
        auto* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : left;
        
        for (int n = 0; n < numSamples; ++n)
        {
            float inL = left[n];
            float inR = right[n];
            
            float outL = 0.0f, outR = 0.0f;
            
            const int maxTaps = 4096;
            const int taps = juce::jmin (irLength, maxTaps);
            
            for (int i = 0; i < taps; ++i)
            {
                int idx = (writePos - i);
                if (idx < 0) idx += maxTaps;
                
                outL += stateL[idx] * irBufferL[i];
                outR += stateR[idx] * irBufferR[i];
            }
            
            left[n]  = inL * (1.0f - mix) + outL * mix;
            right[n] = inR * (1.0f - mix) + outR * mix;
            
            stateL[writePos] = inL;
            stateR[writePos] = inR;
            writePos = (writePos + 1) % 4096;
        }
    }
    
private:
    double sr = 44100.0;
    bool enabled = false;
    float mix = 0.0f;
    int irLength = 0;
    int writePos = 0;
    
    const float* irBufferL = nullptr;
    const float* irBufferR = nullptr;
    
    std::vector<float> stateL, stateR;
};

//==============================================================================
// Built-in Space IR Generator
//==============================================================================
class SpaceIRGenerator
{
public:
    static juce::AudioBuffer<float> generate (SpaceType type, double sampleRate, float duration = 2.0f)
    {
        int len = (int)(sampleRate * duration);
        juce::AudioBuffer<float> ir (2, len);
        ir.clear();
        
        std::mt19937 localRng ((unsigned)type);
        std::uniform_real_distribution<float> dist (-1.0f, 1.0f);
        std::normal_distribution<float> localNormDist (0.0f, 1.0f);
        
        float rt60 = 0.5f;
        float earlyReflections = 0.3f;
        float diffusion = 0.5f;
        
        switch (type)
        {
            case SpaceType::SmallRoom:
                rt60 = 0.3f; earlyReflections = 0.4f; diffusion = 0.3f; break;
            case SpaceType::MediumRoom:
                rt60 = 0.6f; earlyReflections = 0.35f; diffusion = 0.5f; break;
            case SpaceType::LargeHall:
                rt60 = 2.0f; earlyReflections = 0.3f; diffusion = 0.7f; break;
            case SpaceType::Cathedral:
                rt60 = 4.0f; earlyReflections = 0.25f; diffusion = 0.8f; break;
            case SpaceType::Cave:
                rt60 = 3.0f; earlyReflections = 0.2f; diffusion = 0.9f; break;
            case SpaceType::Abyss:
                rt60 = 6.0f; earlyReflections = 0.1f; diffusion = 0.95f; break;
            case SpaceType::Plate:
                rt60 = 1.5f; earlyReflections = 0.1f; diffusion = 0.9f; break;
            case SpaceType::Spring:
                rt60 = 2.5f; earlyReflections = 0.05f; diffusion = 0.85f; break;
            default:
                break;
        }
        
        const int numSamples = (int)(sampleRate * duration);
        float decayRate = -6.91f / (rt60 * sampleRate);
        
        std::vector<float> earlyTimes = {0.005f, 0.012f, 0.018f, 0.025f, 0.035f, 0.048f, 0.062f, 0.08f};
        std::vector<float> earlyGains = {0.7f, 0.5f, 0.4f, 0.3f, 0.2f, 0.15f, 0.1f, 0.05f};
        
        for (int ch = 0; ch < 2; ++ch)
        {
            float* data = ir.getWritePointer (ch);
            
            data[0] = 1.0f;
            
            for (size_t i = 0; i < earlyTimes.size(); ++i)
            {
                int idx = (int)(earlyTimes[i] * sampleRate);
                if (idx < numSamples)
                    data[idx] = earlyGains[i] * earlyReflections * (ch == 0 ? 1.0f : 0.8f);
            }
            
            float energy = earlyReflections;
            for (int n = (int)(0.08f * sampleRate); n < numSamples; ++n)
            {
                float t = (float)n / sampleRate;
                float env = std::exp (decayRate * n);
                
                float mod = 1.0f + 0.02f * std::sin (2.0f * juce::MathConstants<float>::pi * 0.3f * t)
                                + 0.01f * std::sin (2.0f * juce::MathConstants<float>::pi * 0.7f * t);
                
                float noise = (float)localNormDist (localRng) * env * diffusion * earlyReflections;
                data[n] = noise * mod;
            }
            
            if (ch == 1)
            {
                for (int n = 0; n < numSamples; ++n)
                    data[n] *= 0.85f + 0.15f * std::sin (2.0f * juce::MathConstants<float>::pi * n * 0.0001f);
            }
        }
        
        return ir;
    }
};

//==============================================================================
// Drag-and-Drop Audio File Handler
//==============================================================================
class AudioFileHandler
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        sampleBuffer.clear();
        sampleBuffer.setSize (2, 1);
        sampleBuffer.clear();
        hasSample = false;
        playHead = 0;
        looping = false;
    }
    
    bool loadFile (const juce::File& file)
    {
        juce::AudioFormatManager formatManager;
        formatManager.registerBasicFormats();
        
        std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (file));
        if (!reader) return false;
        
        int numSamples = (int)reader->lengthInSamples;
        int numChannels = reader->numChannels;
        
        juce::AudioBuffer<float> temp (numChannels, numSamples);
        reader->read (&temp, 0, numSamples, 0, true, true);
        
        if (reader->sampleRate != sr)
        {
            // Simple linear interpolation resampling
            juce::AudioBuffer<float> resampled (2, (int)(numSamples * sr / reader->sampleRate));
            double ratio = sr / reader->sampleRate;
            for (int ch = 0; ch < 2; ++ch)
            {
                int srcCh = juce::jmin (ch, numChannels - 1);
                const float* src = temp.getReadPointer (srcCh);
                float* dst = resampled.getWritePointer (ch);
                int dstLen = resampled.getNumSamples();
                for (int i = 0; i < dstLen; ++i)
                {
                    double srcPos = i * ratio;
                    int idx = (int)srcPos;
                    float frac = (float)(srcPos - idx);
                    if (idx + 1 < numSamples)
                        dst[i] = src[idx] + frac * (src[idx + 1] - src[idx]);
                    else
                        dst[i] = src[idx];
                }
            }
            sampleBuffer = std::move (resampled);
        }
        else
        {
            sampleBuffer.setSize (2, numSamples);
            if (numChannels >= 2)
            {
                sampleBuffer.copyFrom (0, 0, temp, 0, 0, numSamples);
                sampleBuffer.copyFrom (1, 0, temp, 1, 0, numSamples);
            }
            else
            {
                sampleBuffer.copyFrom (0, 0, temp, 0, 0, numSamples);
                sampleBuffer.copyFrom (1, 0, temp, 0, 0, numSamples);
            }
        }
        
        hasSample = true;
        fileName = file.getFileName();
        playHead = 0;
        return true;
    }
    
    void trigger (bool loop = false)
    {
        if (hasSample)
        {
            playHead = 0;
            looping = loop;
            playing = true;
        }
    }
    
    void stop()
    {
        playing = false;
        playHead = 0;
    }
    
    void process (juce::AudioBuffer<float>& buffer, float gain)
    {
        if (!playing || !hasSample) return;
        
        const int numSamples = buffer.getNumSamples();
        auto* left = buffer.getWritePointer (0);
        auto* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : left;
        
        for (int n = 0; n < numSamples; ++n)
        {
            if (playHead >= sampleBuffer.getNumSamples())
            {
                if (looping)
                {
                    playHead = 0;
                }
                else
                {
                    playing = false;
                    break;
                }
            }
            
            float sL = sampleBuffer.getSample (0, playHead) * gain;
            float sR = sampleBuffer.getSample (1, playHead) * gain;
            
            left[n]  += sL;
            right[n] += sR;
            
            playHead++;
        }
    }
    
    void setLooping (bool l) { looping = l; }
    bool hasSampleLoaded() const { return hasSample; }
    juce::String getFileName() const { return fileName; }
    float getDuration() const { return hasSample ? (float)sampleBuffer.getNumSamples() / (float)sr : 0.0f; }
    
private:
    double sr = 44100.0;
    juce::AudioBuffer<float> sampleBuffer;
    juce::String fileName;
    int playHead = 0;
    bool hasSample = false;
    bool playing = false;
    bool looping = false;
};

//==============================================================================
// Effects Processor
//==============================================================================
class EffectsProcessor
{
public:
    void prepare (double sampleRate, int maxBlockSize)
    {
        sr = sampleRate;
        
        delayL.assign (maxDelaySamples, 0.0f);
        delayR.assign (maxDelaySamples, 0.0f);
        delayWrite = 0;
        
        filterL.coefficients = juce::dsp::IIR::Coefficients<float>::makeLowPass (sampleRate, 1000.0f);
        filterR.coefficients = juce::dsp::IIR::Coefficients<float>::makeLowPass (sampleRate, 1000.0f);
        filterL.prepare ({sampleRate, (unsigned)maxBlockSize, 1});
        filterR.prepare ({sampleRate, (unsigned)maxBlockSize, 1});
        
        chorusL.prepare ({sampleRate, (unsigned)maxBlockSize, 1});
        chorusR.prepare ({sampleRate, (unsigned)maxBlockSize, 1});
    }
    
    void process (juce::AudioBuffer<float>& buffer, const EffectState& delay, const EffectState& distortion, 
                  const EffectState& filter, const EffectState& chorus)
    {
        const int numSamples = buffer.getNumSamples();
        auto* left = buffer.getWritePointer (0);
        auto* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : left;
        
        if (delay.enabled && delay.mix > 0.0f)
        {
            float delayTime = juce::jmap (delay.param1, 0.0f, 1.0f, 0.05f, 2.0f);
            float feedback = juce::jmap (delay.param2, 0.0f, 1.0f, 0.0f, 0.9f);
            int delaySamples = (int)(delayTime * sr);
            
            for (int n = 0; n < buffer.getNumSamples(); ++n)
            {
                float inL = left[n];
                float inR = right[n];
                
                int readPos = (delayWrite - delaySamples);
                if (readPos < 0) readPos += maxDelaySamples;
                
                float delayedL = delayL[readPos];
                float delayedR = delayR[readPos];
                
                left[n]  = inL * (1.0f - delay.mix) + delayedL * delay.mix;
                right[n] = inR * (1.0f - delay.mix) + delayedR * delay.mix;
                
                delayL[delayWrite] = inL + delayedL * feedback;
                delayR[delayWrite] = inR + delayedR * feedback;
                delayWrite = (delayWrite + 1) % maxDelaySamples;
            }
        }
        
        if (distortion.enabled && distortion.mix > 0.0f)
        {
            float drive = juce::jmap (distortion.param1, 0.0f, 1.0f, 1.0f, 50.0f);
            float tone = juce::jmap (distortion.param2, 0.0f, 1.0f, 100.0f, 8000.0f);
            
            auto coeffs = juce::dsp::IIR::Coefficients<float>::makeLowPass (sr, tone);
            filterL.coefficients = coeffs;
            filterR.coefficients = coeffs;
            
            for (int n = 0; n < buffer.getNumSamples(); ++n)
            {
                float inL = left[n];
                float inR = right[n];
                
                float distortedL = std::tanh (inL * drive);
                float distortedR = std::tanh (inR * drive);
                
                distortedL = filterL.processSample (distortedL);
                distortedR = filterR.processSample (distortedR);
                
                left[n]  = inL * (1.0f - distortion.mix) + distortedL * distortion.mix;
                right[n] = inR * (1.0f - distortion.mix) + distortedR * distortion.mix;
            }
        }
        
        if (chorus.enabled && chorus.mix > 0.0f)
        {
            float rate = juce::jmap (chorus.param1, 0.0f, 1.0f, 0.1f, 2.0f);
            float depth = juce::jmap (chorus.param2, 0.0f, 1.0f, 0.001f, 0.01f);
            
            chorusL.setRate (rate);
            chorusL.setDepth (depth);
            chorusR.setRate (rate);
            chorusR.setDepth (depth);
            
            auto block = juce::dsp::AudioBlock<float> (buffer);
            auto blockL = block.getSingleChannelBlock (0);
            auto blockR = block.getSingleChannelBlock (1);
            
            juce::dsp::ProcessContextReplacing<float> ctxL (blockL);
            juce::dsp::ProcessContextReplacing<float> ctxR (blockR);
            
            chorusL.process (ctxL);
            chorusR.process (ctxR);
            
            for (int n = 0; n < buffer.getNumSamples(); ++n)
            {
                float chorusOutL = left[n];
                float chorusOutR = right[n];
                
                left[n]  = left[n]  * (1.0f - chorus.mix) + chorusOutL * chorus.mix;
                right[n] = right[n] * (1.0f - chorus.mix) + chorusOutR * chorus.mix;
            }
        }
    }
    
private:
    double sr = 44100.0;
    static constexpr int maxDelaySamples = 88200;
    
    std::vector<float> delayL, delayR;
    int delayWrite = 0;
    
    juce::dsp::IIR::Filter<float> filterL, filterR;
    juce::dsp::Chorus<float> chorusL, chorusR;
};

//==============================================================================
// Brickwall Limiter
//==============================================================================
class BrickwallLimiter
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        envelope = 0.0f;
        attackCoeff = std::exp (-1.0 / (0.001 * sr));
        releaseCoeff = std::exp (-1.0 / (0.050 * sr));
    }
    
    void process (juce::AudioBuffer<float>& buffer, float ceilingDb = -0.3f)
    {
        float ceiling = std::pow (10.0f, ceilingDb / 20.0f);
        
        const int numSamples = buffer.getNumSamples();
        auto* left = buffer.getWritePointer (0);
        auto* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : left;
        
        for (int n = 0; n < numSamples; ++n)
        {
            float inL = left[n];
            float inR = right[n];
            
            float absL = std::abs (inL);
            float absR = std::abs (inR);
            float peak = std::max (absL, absR);
            
            envelope = peak > envelope ? 
                attackCoeff * envelope + (1.0f - attackCoeff) * peak :
                releaseCoeff * envelope + (1.0f - releaseCoeff) * peak;
            
            if (envelope > ceiling)
            {
                float gain = ceiling / envelope;
                left[n]  *= gain;
                right[n] *= gain;
            }
        }
    }
    
private:
    double sr = 44100.0;
    float envelope = 0.0f;
    float attackCoeff = 0.0f;
    float releaseCoeff = 0.0f;
};

//==============================================================================
// Physical DSP Engine for VocAbys
//==============================================================================
class VocAbysDSPVoice : public juce::SynthesiserVoice
{
public:
    enum class Mode : int
    {
        AbyssalWaves  = 0,
        DeepTrench    = 1,
        Submerged     = 2,
        LightMist     = 3,
        SteadyRain    = 4,
        StormSurge    = 5,
        ModeCount     = 6
    };

    VocAbysDSPVoice();
    ~VocAbysDSPVoice() override;

    bool canPlaySound (juce::SynthesiserSound* sound) override;
    void startNote (int midiNoteNumber, float velocity,
                    juce::SynthesiserSound*, int /*currentPitchWheelPosition*/) override;
    void stopNote (float /*velocity*/, bool allowTailOff) override;
    void pitchWheelMoved (int /*newValue*/) override {}
    void controllerMoved (int /*controllerNumber*/, int /*newValue*/) override {}
    void prepare (double sampleRate, int samplesPerBlock);
    void setCurrentPlaybackSampleRate (double newRate) override
    {
        juce::SynthesiserVoice::setCurrentPlaybackSampleRate (newRate);
        prepare (newRate, 512);
    }
    void renderNextBlock (juce::AudioBuffer<float>& outputBuffer, int startSample, int numSamples) override;

    // Parameters
    float mode = 0.0f;
    float masterVolume = 1.0f;
    
    // Mode 0: Abyssal Waves
    float waveDepth = 0.5f, swellRate = 0.3f, swellDepth = 0.7f;
    float surfAmount = 0.5f, sprayAmount = 0.3f, stereoWidth = 0.8f;
    
    // Mode 1: Deep Trench
    float brownMix = 0.7f, subFreq = 80.0f, subDepth = 0.5f;
    float resonanceQ = 2.0f, phaseDrift = 0.2f;
    
    // Mode 2: Submerged
    float lpCutoff = 350.0f, lpResonance = 0.3f;
    float allpassDepth = 0.4f, allpassRate = 0.15f;
    float bubbleRate = 0.5f, bubbleAmount = 0.3f;
    
    // Modes 3-5: Rain
    float dropletRate = 15.0f, dropletDensity = 0.5f;
    float dropletFreq = 3000.0f, dropletDecay = 0.015f;
    float rainBedMix = 0.4f, rainBedFreq = 1500.0f;
    float rainBedWidth = 0.5f, impactMix = 0.3f;
    float windGustRate = 0.05f, windGustDepth = 0.3f;
    
    // ADSR
    float attack = 0.05f, decay = 0.2f, sustain = 0.6f, release = 0.5f;
    
    // MIDI scaling
    float pitchCenter = 60.0f, pitchRange = 24.0f;

    // DSP state
    double sampleRate = 44100.0;
    float invSampleRate = 0.0f;
    uint32_t noiseState[2] = { 123456789u, 987654321u };
    float brownState[2] = { 0.0f, 0.0f };
    float pinkPole[3][2] = {{0}};
    float dcX[2] = {0}, dcY[2] = {0};
    
    struct WaveEnvelope { float phase = 0.0f, swellValue = 0.0f, surfValue = 0.0f; bool inSurf = false; float surfTimer = 0.0f; };
    WaveEnvelope waveEnv[4];
    float subOscPhase[2] = { 0.0f, 0.5f };
    float allpassState[4][2] = {{0}};
    float allpassPhase = 0.0f;
    
    float svfDeepS1[2] = {0}, svfDeepS2[2] = {0};
    float svfSurfS1[2] = {0}, svfSurfS2[2] = {0};
    float svfSprayS1[2] = {0}, svfSprayS2[2] = {0};
    float svfUnderLP1[2] = {0}, svfUnderLP2[2] = {0};
    float svfRainBedS1[2] = {0}, svfRainBedS2[2] = {0};
    float svfImpactS1[2] = {0}, svfImpactS2[2] = {0};
    float dropletState1[2] = {0}, dropletState2[2] = {0};
    
    struct Droplet { float envelope = 0.0f, decay = 0.0f, freq = 0.0f, pan = 0.5f; bool active = false; };
    static constexpr int maxDroplets = 64;
    Droplet droplets[64];
    float dropletTimer = 0.0f;
    float windGustPhase = 0.0f, bubbleTimer = 0.0f;
    
    enum EnvState { EnvOff, EnvAttack, EnvDecay, EnvSustain, EnvRelease };
    int envState = EnvOff;
    float envLevel = 0.0f, envTarget = 0.0f;
    float envAttackCoeff = 0.0f, envDecayCoeff = 0.0f, envReleaseCoeff = 0.0f;
    int currentNote = 60;
    float currentVelocity = 0.8f;

    // Helpers
    float whiteNoise (int ch);
    float brownNoise (int ch);
    float pinkNoise (int ch, float input);
    float dcBlocker (int ch, float input);
    float svfLowpass (int ch, float, float&, float&, float, float);
    float svfBandpass (int ch, float, float&, float&, float, float);
    float svfHighpass (int ch, float, float&, float&, float, float);
    float allpassFilter (int, int, float, float, float);
    float processWaveEnvelope (WaveEnvelope&, float, float, float, float, bool);
    float processSubOsc (int, float, float);
    float processAllpassChain (int, float, float, float);
    void spawnDroplets (float, float, float);
    float processDroplets (int, float);
    float windGustLFO (float, float);
    void updateEnvelopeCoeffs();
    void processEnvelope();
    float getPitchScale (int) const;
    float getVelocityScale (float) const;
    
    void setEnvelopeParams (float a, float d, float s, float r)
    { attack = a; decay = d; sustain = s; release = r; updateEnvelopeCoeffs(); }
    
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocAbysDSPVoice)
};

//==============================================================================
class VocAbysSound : public juce::SynthesiserSound
{
public:
    bool appliesToNote (int) override { return true; }
    bool appliesToChannel (int) override { return true; }
};

//==============================================================================
class VocAbysAudioProcessor  : public juce::AudioProcessor
{
public:
    VocAbysAudioProcessor();
    ~VocAbysAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "VocAbys"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 5.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    float getPeakLevel() const { return peakLevel; }
    juce::AudioProcessorValueTreeState& getParameterTree() { return parameterTree; }
    
    juce::MidiKeyboardState keyboardState;
    std::array<float, 512> scopeBuffer{};
    std::atomic<int> scopeWritePos{0};
    
    AudioFileHandler audioFileHandler;
    bool sampleLoaded = false;
    bool sampleLooping = false;
    
    EffectsProcessor effects;
    EffectState delayState, distortionState, filterState, chorusState;
    
    SpaceType currentSpace = SpaceType::None;
    SimpleConvolution convolution;
    float spaceMix = 0.0f;
    bool spaceEnabled = false;
    
    BrickwallLimiter limiter;
    bool limiterEnabled = true;
    bool limiterActive = false;
    
    float masterVolume = 1.0f;
    float peakLevel = 0.0f;
    
    bool droneModeActive = false;
    int droneNote = 60;
    float droneVelocity = 0.85f;
    
    bool isPlaying = false;
    void setPlaying (bool playing) { isPlaying = playing; }
    bool getPlaying() const { return isPlaying; }

    void resetToDefaults();

private:
    juce::Synthesiser synthesiser;
    juce::AudioProcessorValueTreeState parameterTree;
    float peakLevelDb = -120.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocAbysAudioProcessor)
};

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();