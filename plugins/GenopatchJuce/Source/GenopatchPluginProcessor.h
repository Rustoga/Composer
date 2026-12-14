#pragma once

#include <JuceHeader.h>
#include <atomic>
#include <thread>
#include <mutex>
#include <vector>
#include <array>
#include <limits>
#include <cmath>

//==============================================================================
// Oscillator type
enum class OscType : int
{
    Sine = 0,
    Square,
    Sawtooth,
    Triangle,
    Noise
};

//==============================================================================
// Synth parameters — these are the "genes" the GA optimises.
struct SynthParams
{
    OscType oscType = OscType::Sawtooth;
    float freq = 440.0f;          // Hz
    float detune = 0.0f;          // cents
    float attack = 0.05f;         // seconds
    float decay = 0.20f;          // seconds
    float sustain = 0.60f;        // 0..1
    float release = 0.40f;        // seconds
    float filterCutoff = 2000.0f; // Hz
    float filterResonance = 1.0f; // Q
    float amplitude = 0.5f;       // 0..1
};

//==============================================================================
// Spectral fingerprint of an audio buffer.
struct SpectralFeatures
{
    float centroid = 0.0f;   // spectral centroid (normalised 0..1)
    float rolloff = 0.0f;    // spectral rolloff 85% (normalised 0..1)
    float peakFreq = 0.0f;   // peak frequency (normalised 0..1)
    float rms = 0.0f;        // root-mean-square amplitude
    float zcr = 0.0f;        // zero-crossing rate
    float flux = 0.0f;       // mean spectral magnitude
};

//==============================================================================
// One individual in the GA population.
struct Individual
{
    SynthParams params;
    SpectralFeatures features;
    float fitness = std::numeric_limits<float>::infinity(); // lower = better
};

//==============================================================================
// Default parameter values and ranges (mirror the web version).
constexpr SynthParams DEFAULT_PARAMS{};

struct ParamRange { float min; float max; };
inline const ParamRange& rangeFor (OscType /*oscType*/) { static ParamRange r{0.0f, 4.0f}; return r; }
inline const ParamRange& freqRange() { static ParamRange r{55.0f, 1200.0f}; return r; }
inline const ParamRange& detuneRange() { static ParamRange r{-50.0f, 50.0f}; return r; }
inline const ParamRange& attackRange() { static ParamRange r{0.001f, 1.0f}; return r; }
inline const ParamRange& decayRange() { static ParamRange r{0.001f, 2.0f}; return r; }
inline const ParamRange& sustainRange() { static ParamRange r{0.0f, 1.0f}; return r; }
inline const ParamRange& releaseRange() { static ParamRange r{0.001f, 2.0f}; return r; }
inline const ParamRange& cutoffRange() { static ParamRange r{100.0f, 8000.0f}; return r; }
inline const ParamRange& resonanceRange() { static ParamRange r{0.1f, 10.0f}; return r; }
inline const ParamRange& amplitudeRange() { static ParamRange r{0.1f, 0.9f}; return r; }

//==============================================================================
// DSP helpers (shared by real-time voice and offline GA renderer).
namespace GenopatchDSP
{
    inline float whiteNoise (uint32_t& state)
    {
        state = state * 1664525u + 1013904223u;
        return (static_cast<float>(state) / 4294967296.0f) * 2.0f - 1.0f;
    }

    inline float svfLowpass (float& s1, float& s2, float input, float freq, float q, float sampleRate)
    {
        const float nyquist = 0.45f * sampleRate;
        freq = juce::jlimit (20.0f, nyquist, freq);
        q = juce::jlimit (0.5f, 10.0f, q);
        const float g = std::tan (juce::MathConstants<float>::pi * freq / sampleRate);
        const float k = 1.0f / q;
        const float v1 = (1.0f - g * k) / (1.0f + g * k);
        const float v2 = g / (1.0f + g * k);
        const float hp = input - s1 * k - s2;
        const float bp = v2 * hp + s1;
        const float lp = v2 * bp + s2;
        s1 = v2 * hp + bp;
        s2 = v2 * bp + lp;
        return lp;
    }

    inline float oscSample (OscType type, float& phase, float freq, float sampleRate, uint32_t& noiseState);

    // Render a SynthParams into a buffer (offline, sample-by-sample).
    // Returns true on success.
    bool renderToBuffer (const SynthParams& params,
                         float durationSeconds,
                         float sampleRate,
                         juce::AudioBuffer<float>& outBuffer);
}

//==============================================================================
// Feature extraction.
SpectralFeatures extractFeatures (const juce::AudioBuffer<float>& buffer, double sampleRate);
float featureDistance (const SpectralFeatures& a, const SpectralFeatures& b);

//==============================================================================
// Genetic algorithm optimiser (runs on a background thread).
class GenopatchGA
{
public:
    GenopatchGA (int populationSize, int generations, float mutationRate, int elitism,
                 const SpectralFeatures& target, float durationSeconds, double sampleRate);

    void start (std::function<void(int generation, float bestFitness, const SynthParams& bestParams)> onProgress,
                std::function<bool()> shouldCancel);
    void stop();
    bool isRunning() const { return running.load(); }
    const Individual& best() const { return bestIndividual; }

private:
    int populationSize, generations, elitism;
    float mutationRate;
    SpectralFeatures target;
    float durationSeconds;
    double sampleRate;

    std::atomic<bool> running{false};
    std::thread worker;
    std::mutex resultMutex;
    Individual bestIndividual;

    SynthParams randomParams();
    SynthParams mutateParams (const SynthParams& p, float rate);
    SynthParams crossover (const SynthParams& a, const SynthParams& b);
    Individual tournamentSelect (std::vector<Individual>& pop, int k = 3);
    void run (std::function<void(int,float,const SynthParams&)> onProgress, std::function<bool()> shouldCancel);
};

//==============================================================================
// The plugin processor.
class GenopatchAudioProcessor  : public juce::AudioProcessor
{
public:
    GenopatchAudioProcessor();
    ~GenopatchAudioProcessor() override;

    //--- AudioProcessor overrides ---------------------------------------------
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

    //--- Genopatch-specific API ------------------------------------------------
    juce::AudioProcessorValueTreeState& getParameterTree() { return parameterTree; }

    // Load a reference audio file (WAV/AIFF/etc). Returns true on success.
    bool loadReferenceFile (const juce::File& file);

    const SpectralFeatures& getReferenceFeatures() const { return referenceFeatures; }
    const juce::AudioBuffer<float>& getReferenceBuffer() const { return referenceBuffer; }
    float getReferenceDuration() const { return referenceDurationSeconds; }
    bool hasReference() const { return referenceLoaded; }

    // Start / stop the GA optimisation.
    void startEvolution();
    void stopEvolution();
    bool isEvolving() const { return ga->isRunning(); }

    // Current best result (updated by GA thread).
    const Individual& bestIndividual() const { return ga->best(); }
    float bestFitness() const { return bestFitnessValue.load(); }
    int currentGeneration() const { return currentGenValue.load(); }

    // Apply the best params to the real-time synth so it's playable.
    void applyBestParams();

    SynthParams currentParams; // params used by the real-time voice

private:
    juce::AudioProcessorValueTreeState parameterTree;

    // Reference audio
    juce::AudioBuffer<float> referenceBuffer;
    double referenceSampleRate = 44100.0;
    float referenceDurationSeconds = 0.0f;
    bool referenceLoaded = false;
    SpectralFeatures referenceFeatures;

    // GA
    std::unique_ptr<GenopatchGA> ga;
    std::atomic<float> bestFitnessValue{std::numeric_limits<float>::infinity()};
    std::atomic<int> currentGenValue{0};
    std::mutex gaMutex;
    SynthParams latestBestParams;

    // Real-time synth voice state
    double currentSampleRate = 44100.0;
    float synthPhase = 0.0f;
    float synthEnv = 0.0f;
    int synthEnvState = 0; // 0=off,1=attack,2=decay,3=sustain,4=release
    float synthFilterS1 = 0.0f, synthFilterS2 = 0.0f;
    uint32_t synthNoiseState = 123456789u;

    juce::MidiKeyboardState keyboardState;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GenopatchAudioProcessor)
};

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();
