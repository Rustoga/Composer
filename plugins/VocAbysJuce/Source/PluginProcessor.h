#pragma once

#include <JuceHeader.h>

class VocAbysAudioProcessorEditor;

//==============================================================================
// Physical DSP Engine for Ocean/Rain Synthesis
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

    // Parameters (updated from APVTS per block)
    float mode = 0.0f;
    float masterVolume = 1.0f;

    // Surface Waves (Mode 0)
    float waveDepth = 0.5f;         // overall intensity
    float swellRate = 0.3f;         // swell speed (Hz)
    float swellDepth = 0.7f;        // swell modulation depth
    float surfAmount = 0.5f;        // breaking surf intensity
    float sprayAmount = 0.3f;       // sea spray/fizz
    float stereoWidth = 0.8f;       // stereo spread

    // Deep Ocean (Mode 1)
    float brownMix = 0.7f;          // brownian vs sub-harmonic
    float subFreq = 80.0f;          // sub-harmonic base freq
    float subDepth = 0.5f;          // sub-harmonic modulation
    float resonanceQ = 2.0f;        // filter Q
    float phaseDrift = 0.2f;        // stereo all-pass drift

    // Underwater (Mode 2)
    float lpCutoff = 350.0f;        // 24dB/oct LPF cutoff
    float lpResonance = 0.3f;       // LPF resonance
    float allpassDepth = 0.4f;      // all-pass chain depth
    float allpassRate = 0.15f;      // all-pass modulation rate
    float bubbleRate = 0.5f;        // bubble pulse rate
    float bubbleAmount = 0.3f;      // bubble intensity

    // Rain Modes (3, 4, 5)
    float dropletRate = 15.0f;      // droplets per second
    float dropletDensity = 0.5f;    // overlap density
    float dropletFreq = 3000.0f;    // droplet resonant freq
    float dropletDecay = 0.015f;    // droplet decay time
    float rainBedMix = 0.4f;        // continuous rain bed
    float rainBedFreq = 1500.0f;    // rain bed center freq
    float rainBedWidth = 0.5f;      // rain bed bandwidth
    float impactMix = 0.3f;         // low-mid impact rumble
    float windGustRate = 0.05f;     // wind gust sweep rate
    float windGustDepth = 0.3f;     // wind gust depth

    // Global ADSR (used by all modes for note shaping)
    float attack = 0.05f;
    float decay = 0.2f;
    float sustain = 0.6f;
    float release = 0.5f;

    // MIDI scaling
    float pitchCenter = 60.0f;      // MIDI note 60 = neutral
    float pitchRange = 24.0f;       // +/- semitones for 1 octave scaling

    // DSP state
    double sampleRate = 44100.0;
    float invSampleRate = 0.0f;

    // Noise generators (per-channel LCG)
    uint32_t noiseState[2] = { 123456789u, 987654321u };

    // Brownian noise integrator
    float brownState[2] = { 0.0f, 0.0f };

    // Pink noise (3-pole cascade)
    float pinkPole[3][2] = {{0}};

    // DC blocker
    float dcX[2] = {0}, dcY[2] = {0};

    // Surface Waves: Asymmetric wave envelopes (2 per channel for decorrelation)
    struct WaveEnvelope
    {
        float phase = 0.0f;
        float swellValue = 0.0f;
        float surfValue = 0.0f;
        bool inSurf = false;
        float surfTimer = 0.0f;
    };
    WaveEnvelope waveEnv[4];  // 2 per channel for L/R decorrelation

    // Deep Ocean: Sub-harmonic oscillators
    float subOscPhase[2] = { 0.0f, 0.5f };
    float subOscFreq = 80.0f;

    // Underwater: 4-stage all-pass chain
    float allpassState[4][2] = {{0}};
    float allpassPhase = 0.0f;

    // Filter states (per voice, per channel)
    float svfDeepS1[2] = {0}, svfDeepS2[2] = {0};
    float svfSurfS1[2] = {0}, svfSurfS2[2] = {0};
    float svfSprayS1[2] = {0}, svfSprayS2[2] = {0};
    float svfUnderLP1[2] = {0}, svfUnderLP2[2] = {0};
    float svfRainBedS1[2] = {0}, svfRainBedS2[2] = {0};
    float svfImpactS1[2] = {0}, svfImpactS2[2] = {0};
    float dropletState1[2] = {0}, dropletState2[2] = {0};

    // Rain: Poisson droplet generators
    struct Droplet
    {
        float envelope = 0.0f;
        float decay = 0.0f;
        float freq = 0.0f;
        float pan = 0.5f;
        bool active = false;
    };
    static constexpr int maxDroplets = 64;
    Droplet droplets[maxDroplets];
    float dropletTimer = 0.0f;

    // Wind gust LFO
    float windGustPhase = 0.0f;

    // Bubble timer (per voice)
    float bubbleTimer = 0.0f;

    // Global envelope (ADSR)
    enum EnvState { EnvOff, EnvAttack, EnvDecay, EnvSustain, EnvRelease };
    int envState = EnvOff;
    float envLevel = 0.0f;
    float envTarget = 0.0f;
    float envAttackCoeff = 0.0f;
    float envDecayCoeff = 0.0f;
    float envReleaseCoeff = 0.0f;

    // Metering
    float peakLevel = 0.0f;
    float rmsLevel = 0.0f;

private:
    // Noise helpers
    float whiteNoise (int ch);
    float brownNoise (int ch);
    float pinkNoise (int ch, float input);
    float dcBlocker (int ch, float input);

    // Filter helpers
    float svfLowpass (int ch, float input, float& state1, float& state2, float freq, float q);
    float svfBandpass (int ch, float input, float& state1, float& state2, float freq, float q);
    float svfHighpass (int ch, float input, float& state1, float& state2, float freq, float q);
    float allpassFilter (int stage, int ch, float input, float freq, float depth);

    // Wave envelope (asymmetric: log swell up, fast crash, exp decay)
    float processWaveEnvelope (WaveEnvelope& env, float rate, float depth, float surfAmt, float sprayAmt, bool isLeft);

    // Sub-harmonic oscillator
    float processSubOsc (int ch, float freq, float depth);

    // All-pass chain
    float processAllpassChain (int ch, float input, float depth, float rate);

    // Poisson droplet generator
    void spawnDroplets (float rate, float density, float dt);
    float processDroplets (int ch, float dt);

    // Wind gust LFO
    float windGustLFO (float rate, float depth);

    // Envelope
    void updateEnvelopeCoeffs();
    void processEnvelope();

    // MIDI scaling
    float getPitchScale (int midiNote) const;
    float getVelocityScale (float velocity) const;

    // Store current note/velocity for renderNextBlock
    int currentNote = 60;
    float currentVelocity = 0.8f;

public:
    void setEnvelopeParams (float a, float d, float s, float r)
    {
        attack = a; decay = d; sustain = s; release = r;
        updateEnvelopeCoeffs();
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OceanDSPVoice)
};

//==============================================================================
class VocAbysSound : public juce::SynthesiserSound
{
public:
    bool appliesToNote (int /*midiNoteNumber*/) override { return true; }
    bool appliesToChannel (int /*midiChannel*/) override { return true; }
};

//==============================================================================
// Space Types
//==============================================================================
enum class SpaceType : int
{
    None        = 0,
    SmallRoom   = 1,
    MediumRoom  = 2,
    LargeHall   = 3,
    Cathedral   = 3,
    Cave        = 4,
    Abyss       = 4,
    Plate       = 5,
    Spring      = 5,
    SpaceCount  = 6
};

// Forward declarations
class SimpleConvolution;
class EffectsProcessor;
class BrickwallLimiter;
class AudioFileHandler;
class SpaceIRGenerator;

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
    bool hasEditor() const override;

    const juce::String getName() const override;
    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    float getPeakLevel() const { return peakLevel; }
    juce::AudioProcessorValueTreeState& getParameterTree() { return parameterTree; }
    
    // MIDI keyboard state for on-screen keyboard
    juce::MidiKeyboardState keyboardState;
    
    // Visualizer ring buffer (lock-free, single-writer from audio thread)
    std::array<float, 512> scopeBuffer{};
    std::atomic<int> scopeWritePos{0};
    
    // Voice count for visualizer
    int getActiveVoiceCount() const
    {
        int count = 0;
        for (int i = 0; i < synthesiser.getNumVoices(); ++i)
            if (synthesiser.getVoice (i)->isVoiceActive()) ++count;
        return count;
    }
    float getPeakLevelDb() const
    {
        return peakLevel > 0.0f ? 20.0f * std::log10 (peakLevel) : -120.0f;
    }

    juce::Synthesiser synthesiser;
    juce::AudioProcessorValueTreeState parameterTree;
    float peakLevel = 0.0f;
    
    // Drone mode state
    bool droneModeActive = false;
    int droneNote = 60;
    float droneVelocity = 0.85f;
    
    // Transport
    bool isPlaying = false;
    void setPlaying (bool playing) { isPlaying = playing; }
    bool getPlaying() const { return isPlaying; }
    
    // Space
    SpaceType currentSpace = SpaceType::None;
    SimpleConvolution convolution;
    float spaceMix = 0.0f;
    bool spaceEnabled = false;
    
    // Effects
    EffectsProcessor effects;
    EffectState delayState, distortionState, filterState, chorusState;
    
    // Limiter
    BrickwallLimiter limiter;
    bool limiterEnabled = true;
    bool limiterActive = false;
    
    // Master
    float masterVolume = 1.0f;
    float peakLevel = 0.0f;
    
    // Sample Player
    AudioFileHandler audioFileHandler;
    bool sampleLoaded = false;
    bool sampleLooping = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocAbysAudioProcessor)
};

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();