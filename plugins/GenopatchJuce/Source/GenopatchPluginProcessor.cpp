#include "GenopatchPluginProcessor.h"
#include "GenopatchPluginEditor.h"

#include <cmath>
#include <algorithm>
#include <random>

//==============================================================================
// DSP helpers
namespace GenopatchDSP
{
    float oscSample (OscType type, float& phase, float freq, float sampleRate, uint32_t& noiseState)
    {
        phase += freq / sampleRate;
        if (phase >= 1.0f) phase -= 1.0f;
        const float angle = 2.0f * juce::MathConstants<float>::pi * phase;

        switch (type)
        {
            case OscType::Sine:
                return std::sin (angle);
            case OscType::Square:
                return (phase < 0.5f) ? 1.0f : -1.0f;
            case OscType::Sawtooth:
                return 2.0f * phase - 1.0f;
            case OscType::Triangle:
                return 2.0f * std::fabs (phase - 0.5f) - 1.0f;
            case OscType::Noise:
                return whiteNoise (noiseState);
        }
        return 0.0f;
    }

    bool renderToBuffer (const SynthParams& params,
                         float durationSeconds,
                         float sampleRate,
                         juce::AudioBuffer<float>& outBuffer)
    {
        const int numSamples = (int) std::ceil (durationSeconds * sampleRate);
        outBuffer.setSize (1, numSamples, false, false, true);
        outBuffer.clear();

        float* ch = outBuffer.getWritePointer (0);
        float phase = 0.0f;
        uint32_t noiseState = 123456789u;

        // ADSR envelope timing
        const float tAttack = params.attack;
        const float tDecay = tAttack + params.decay;
        const float tRelease = durationSeconds - params.release;
        const float tEnd = durationSeconds;

        float envLevel = 0.0f;
        int envState = 0; // 0=off,1=attack,2=decay,3=sustain,4=release

        float filterS1 = 0.0f, filterS2 = 0.0f;

        const float attackCoeff = params.attack > 0.001f ? std::expf (-1.0f / (params.attack * sampleRate)) : 0.0f;
        const float decayCoeff  = params.decay  > 0.001f ? std::expf (-1.0f / (params.decay  * sampleRate)) : 0.0f;
        const float releaseCoeff= params.release> 0.001f ? std::expf (-1.0f / (params.release* sampleRate)) : 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            const float t = (float)i / sampleRate;

            // Envelope state machine
            if (t < tAttack)
            {
                envState = 1;
                if (attackCoeff > 0.0f)
                    envLevel += (1.0f - envLevel) * (1.0f - attackCoeff);
                else
                    envLevel = 1.0f;
            }
            else if (t < tDecay)
            {
                envState = 2;
                if (decayCoeff > 0.0f)
                    envLevel += (params.sustain - envLevel) * (1.0f - decayCoeff);
                else
                    envLevel = params.sustain;
            }
            else if (t < tRelease)
            {
                envState = 3;
                envLevel = params.sustain;
            }
            else
            {
                envState = 4;
                if (releaseCoeff > 0.0f)
                    envLevel *= releaseCoeff;
                else
                    envLevel = 0.0f;
                if (envLevel < 0.0001f) envLevel = 0.0f;
            }

            // Oscillator
            float osc = oscSample (params.oscType, phase, params.freq + params.detune * 0.01f, sampleRate, noiseState);

            // Filter (lowpass)
            float filtered = svfLowpass (filterS1, filterS2, osc, params.filterCutoff, params.filterResonance, sampleRate);

            // Apply envelope + amplitude
            ch[i] = filtered * envLevel * params.amplitude;

            // Soft clip
            if (ch[i] > 1.0f) ch[i] = 1.0f;
            if (ch[i] < -1.0f) ch[i] = -1.0f;
        }
        return true;
    }
}

//==============================================================================
// Feature extraction (mirrors the web FFT version).
static void fftReal (std::vector<float>& real, std::vector<float>& imag)
{
    const int n = (int) real.size();
    for (int i = 1, j = 0; i < n; ++i)
    {
        int bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j)
        {
            std::swap (real[i], real[j]);
            std::swap (imag[i], imag[j]);
        }
    }
    for (int len = 2; len <= n; len <<= 1)
    {
        const float angle = -2.0f * juce::MathConstants<float>::pi / len;
        const float wlenReal = std::cos (angle);
        const float wlenImag = std::sin (angle);
        for (int i = 0; i < n; i += len)
        {
            float wReal = 1.0f, wImag = 0.0f;
            for (int j = 0; j < len / 2; ++j)
            {
                const float uReal = real[i + j];
                const float uImag = imag[i + j];
                const float vReal = real[i + j + len/2] * wReal - imag[i + j + len/2] * wImag;
                const float vImag = real[i + j + len/2] * wImag + imag[i + j + len/2] * wReal;
                real[i + j]     = uReal + vReal;
                imag[i + j]     = uImag + vImag;
                real[i + j + len/2] = uReal - vReal;
                imag[i + j + len/2] = uImag - vImag;
                const float tr = wReal * wlenReal - wImag * wlenImag;
                wImag = wReal * wlenImag + wImag * wlenReal;
                wReal = tr;
            }
        }
    }
}

SpectralFeatures extractFeatures (const juce::AudioBuffer<float>& buffer, double sampleRate)
{
    SpectralFeatures f;
    const int n = buffer.getNumSamples();
    if (n < 8) return f;

    const float* ch = buffer.getReadPointer (0);

    // RMS
    float rms = 0.0f;
    for (int i = 0; i < n; ++i) rms += ch[i] * ch[i];
    f.rms = std::sqrt (rms / (float)n);

    // Zero crossing rate
    int zc = 0;
    for (int i = 1; i < n; ++i)
        if ((ch[i-1] >= 0.0f) != (ch[i] >= 0.0f)) ++zc;
    f.zcr = (float)zc / (float)(n - 1);

    // FFT (next power of two)
    int fftSize = 1;
    while (fftSize < n) fftSize <<= 1;
    if (fftSize < 16) fftSize = 16;

    std::vector<float> real (fftSize, 0.0f), imag (fftSize, 0.0f);
    for (int i = 0; i < n; ++i)
        real[i] = ch[i] * (0.54f - 0.46f * std::cos (2.0f * juce::MathConstants<float>::pi * (float)i / (float)(n - 1)));

    fftReal (real, imag);

    const int numBins = fftSize / 2 + 1;
    const float nyquist = (float)sampleRate * 0.5f;

    std::vector<float> mag (numBins, 0.0f);
    float totalMag = 0.0f;
    float weightedFreq = 0.0f;
    for (int i = 0; i < numBins; ++i)
    {
        const float m = std::sqrt (real[i] * real[i] + imag[i] * imag[i]);
        mag[i] = m;
        totalMag += m;
        const float freq = (float)i / (float)(numBins - 1) * nyquist;
        weightedFreq += freq * m;
    }
    f.centroid = (totalMag > 0.0f) ? (weightedFreq / totalMag) / nyquist : 0.0f;

    // Rolloff (85%)
    float cumulative = 0.0f;
    const float target = totalMag * 0.85f;
    f.rolloff = 1.0f;
    for (int i = 0; i < numBins; ++i)
    {
        cumulative += mag[i];
        if (cumulative >= target)
        {
            f.rolloff = (float)i / (float)(numBins - 1);
            break;
        }
    }

    // Peak freq
    int peakIdx = 0;
    for (int i = 1; i < numBins; ++i)
        if (mag[i] > mag[peakIdx]) peakIdx = i;
    f.peakFreq = (float)peakIdx / (float)(numBins - 1);

    // Flux = mean magnitude
    f.flux = totalMag / (float)numBins;

    return f;
}

float featureDistance (const SpectralFeatures& a, const SpectralFeatures& b)
{
    const struct { const char* name; float w; } weights[] =
    {
        {"centroid", 0.20f}, {"rolloff", 0.15f}, {"peakFreq", 0.25f},
        {"rms", 0.10f}, {"zcr", 0.10f}, {"flux", 0.20f}
    };

    float dist = 0.0f, totalW = 0.0f;
    auto diff = [](float x, float y){ return std::abs (x - y); };

    dist += weights[0].w * diff (a.centroid, b.centroid); totalW += weights[0].w;
    dist += weights[1].w * diff (a.rolloff, b.rolloff);   totalW += weights[1].w;
    dist += weights[2].w * diff (a.peakFreq, b.peakFreq); totalW += weights[2].w;
    dist += weights[3].w * diff (a.rms, b.rms);           totalW += weights[3].w;
    dist += weights[4].w * diff (a.zcr, b.zcr);           totalW += weights[4].w;
    dist += weights[5].w * diff (a.flux, b.flux);         totalW += weights[5].w;

    return totalW > 0.0f ? dist / totalW : dist;
}

//==============================================================================
// GA implementation
GenopatchGA::GenopatchGA (int populationSize_, int generations_, float mutationRate_, int elitism_,
                          const SpectralFeatures& target_, float durationSeconds_, double sampleRate_)
    : populationSize (populationSize_), generations (generations_), elitism (elitism_),
      mutationRate (mutationRate_), target (target_), durationSeconds (durationSeconds_), sampleRate (sampleRate_)
{}

SynthParams GenopatchGA::randomParams()
{
    static std::mt19937 rng (std::random_device{}());
    std::uniform_real_distribution<float> unit (0.0f, 1.0f);

    SynthParams p;
    const int osc = (int) (unit (rng) * 5.0f);
    p.oscType = (OscType) juce::jlimit (0, 4, osc);
    p.freq = freqRange().min + unit (rng) * (freqRange().max - freqRange().min);
    p.detune = detuneRange().min + unit (rng) * (detuneRange().max - detuneRange().min);
    p.attack = attackRange().min + unit (rng) * (attackRange().max - attackRange().min);
    p.decay  = decayRange().min  + unit (rng) * (decayRange().max  - decayRange().min);
    p.sustain = sustainRange().min + unit (rng) * (sustainRange().max - sustainRange().min);
    p.release = releaseRange().min + unit (rng) * (releaseRange().max - releaseRange().min);
    p.filterCutoff = cutoffRange().min + unit (rng) * (cutoffRange().max - cutoffRange().min);
    p.filterResonance = resonanceRange().min + unit (rng) * (resonanceRange().max - resonanceRange().min);
    p.amplitude = amplitudeRange().min + unit (rng) * (amplitudeRange().max - amplitudeRange().min);
    return p;
}

SynthParams GenopatchGA::mutateParams (const SynthParams& p, float rate)
{
    static std::mt19937 rng (std::random_device{}());
    std::uniform_real_distribution<float> unit (0.0f, 1.0f);
    std::normal_distribution<float> gauss (0.0f, 1.0f);

    SynthParams c = p;
    if (unit (rng) < rate) c.oscType = (OscType) juce::jlimit (0, 4, (int)(unit (rng) * 5.0f));
    if (unit (rng) < rate) c.freq    = c.freq * (0.5f + unit (rng));
    if (unit (rng) < rate) c.detune  = c.detune + gauss (rng) * 10.0f;
    if (unit (rng) < rate) c.attack  = c.attack * (0.5f + unit (rng));
    if (unit (rng) < rate) c.decay   = c.decay  * (0.5f + unit (rng));
    if (unit (rng) < rate) c.sustain = unit (rng);
    if (unit (rng) < rate) c.release = c.release * (0.5f + unit (rng));
    if (unit (rng) < rate) c.filterCutoff    = c.filterCutoff * (0.5f + unit (rng));
    if (unit (rng) < rate) c.filterResonance = c.filterResonance * (0.5f + unit (rng));
    if (unit (rng) < rate) c.amplitude       = c.amplitude * (0.5f + unit (rng));
    return c;
}

SynthParams GenopatchGA::crossover (const SynthParams& a, const SynthParams& b)
{
    static std::mt19937 rng (std::random_device{}());
    std::uniform_real_distribution<float> unit (0.0f, 1.0f);
    return {
        unit (rng) < 0.5f ? a.oscType  : b.oscType,
        unit (rng) < 0.5f ? a.freq     : b.freq,
        unit (rng) < 0.5f ? a.detune   : b.detune,
        unit (rng) < 0.5f ? a.attack   : b.attack,
        unit (rng) < 0.5f ? a.decay    : b.decay,
        unit (rng) < 0.5f ? a.sustain  : b.sustain,
        unit (rng) < 0.5f ? a.release  : b.release,
        unit (rng) < 0.5f ? a.filterCutoff : b.filterCutoff,
        unit (rng) < 0.5f ? a.filterResonance : b.filterResonance,
        unit (rng) < 0.5f ? a.amplitude : b.amplitude
    };
}

Individual GenopatchGA::tournamentSelect (std::vector<Individual>& pop, int k)
{
    Individual best = pop[(size_t)(std::rand() % pop.size())];
    for (int i = 1; i < k; ++i)
    {
        const Individual& cand = pop[(size_t)(std::rand() % pop.size())];
        if (cand.fitness < best.fitness) best = cand;
    }
    return best;
}

void GenopatchGA::run (std::function<void(int,float,const SynthParams&)> onProgress,
                       std::function<bool()> shouldCancel)
{
    std::vector<Individual> population (populationSize);
    for (auto& ind : population)
    {
        ind.params = randomParams();
        ind.fitness = std::numeric_limits<float>::infinity();
    }

    Individual best = population[0];

    juce::AudioBuffer<float> renderBuf;
    const float sampleRateF = (float) sampleRate;

    for (int gen = 0; gen < generations; ++gen)
    {
        if (shouldCancel()) break;

        // Evaluate fitness for the whole population
        for (int i = 0; i < populationSize; ++i)
        {
            GenopatchDSP::renderToBuffer (population[i].params, durationSeconds, sampleRateF, renderBuf);
            population[i].features = extractFeatures (renderBuf, sampleRate);
            population[i].fitness = featureDistance (population[i].features, target);
            if (population[i].fitness < best.fitness)
                best = population[i];
        }

        {
            std::lock_guard<std::mutex> lock (resultMutex);
            bestIndividual = best;
        }

        if (onProgress) onProgress (gen + 1, best.fitness, best.params);

        // Next generation
        std::vector<Individual> next;
        next.reserve (populationSize);

        // Elitism
        std::sort (population.begin(), population.end(),
                   [] (const Individual& a, const Individual& b){ return a.fitness < b.fitness; });
        for (int i = 0; i < elitism && i < populationSize; ++i)
            next.push_back (population[i]);

        while ((int)next.size() < populationSize)
        {
            Individual pa = tournamentSelect (population);
            Individual pb = tournamentSelect (population);
            SynthParams child = crossover (pa.params, pb.params);
            child = mutateParams (child, mutationRate);
            next.push_back ({ child, {}, std::numeric_limits<float>::infinity() });
        }

        population = std::move (next);
    }

    running = false;
}

void GenopatchGA::start (std::function<void(int,float,const SynthParams&)> onProgress,
                         std::function<bool()> shouldCancel)
{
    if (running.load()) return;
    running = true;
    worker = std::thread (&GenopatchGA::run, this, std::move (onProgress), std::move (shouldCancel));
}

void GenopatchGA::stop()
{
    running = false;
    if (worker.joinable()) worker.join();
}

//==============================================================================
// AudioProcessor
GenopatchAudioProcessor::GenopatchAudioProcessor()
    : parameterTree (*this, nullptr, juce::Identifier ("Genopatch"),
        juce::AudioProcessorValueTreeState::ParameterLayout (
            // GA controls
            std::make_unique<juce::AudioParameterBool> ("learnMode", "Learn / Evolve", false),
            std::make_unique<juce::AudioParameterInt> ("generations", "Generations", 5, 100, 30),
            std::make_unique<juce::AudioParameterInt> ("populationSize", "Population", 8, 60, 20),
            std::make_unique<juce::AudioParameterFloat> ("mutationRate", "Mutation Rate", 0.0f, 1.0f, 0.3f),
            std::make_unique<juce::AudioParameterFloat> ("bestFitness", "Best Fitness", 0.0f, 1.0f, 0.0f),
            std::make_unique<juce::AudioParameterInt> ("currentGeneration", "Current Generation", 0, 1000, 0),

            // Synth genes
            std::make_unique<juce::AudioParameterInt> ("oscType", "Osc Type", 0, 4, (int)OscType::Sawtooth),
            std::make_unique<juce::AudioParameterFloat> ("freq", "Freq", freqRange().min, freqRange().max, DEFAULT_PARAMS.freq),
            std::make_unique<juce::AudioParameterFloat> ("detune", "Detune", detuneRange().min, detuneRange().max, DEFAULT_PARAMS.detune),
            std::make_unique<juce::AudioParameterFloat> ("attack", "Attack", attackRange().min, attackRange().max, DEFAULT_PARAMS.attack),
            std::make_unique<juce::AudioParameterFloat> ("decay", "Decay", decayRange().min, decayRange().max, DEFAULT_PARAMS.decay),
            std::make_unique<juce::AudioParameterFloat> ("sustain", "Sustain", sustainRange().min, sustainRange().max, DEFAULT_PARAMS.sustain),
            std::make_unique<juce::AudioParameterFloat> ("release", "Release", releaseRange().min, releaseRange().max, DEFAULT_PARAMS.release),
            std::make_unique<juce::AudioParameterFloat> ("filterCutoff", "Filter Cutoff", cutoffRange().min, cutoffRange().max, DEFAULT_PARAMS.filterCutoff),
            std::make_unique<juce::AudioParameterFloat> ("filterResonance", "Filter Resonance", resonanceRange().min, resonanceRange().max, DEFAULT_PARAMS.filterResonance),
            std::make_unique<juce::AudioParameterFloat> ("amplitude", "Amplitude", amplitudeRange().min, amplitudeRange().max, DEFAULT_PARAMS.amplitude)
        ))
{
    ga = std::make_unique<GenopatchGA> (20, 30, 0.3f, 2, referenceFeatures, 1.5f, currentSampleRate);
}

GenopatchAudioProcessor::~GenopatchAudioProcessor()
{
    ga->stop();
}

juce::AudioProcessorEditor* GenopatchAudioProcessor::createEditor()
{
    return new GenopatchAudioProcessorEditor (*this);
}

void GenopatchAudioProcessor::prepareToPlay (double sampleRate, int /*samplesPerBlock*/)
{
    currentSampleRate = sampleRate;
    synthPhase = 0.0f;
    synthEnv = 0.0f;
    synthEnvState = 0;
    synthFilterS1 = 0.0f; synthFilterS2 = 0.0f;
    synthNoiseState = 123456789u;
    keyboardState.reset();
}

void GenopatchAudioProcessor::releaseResources() {}

void GenopatchAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    const int totalNumChannels = buffer.getNumChannels();
    for (int ch = 0; ch < totalNumChannels; ++ch) buffer.clear (ch, 0, buffer.getNumSamples());

    // Read current synth params from APVTS
    currentParams.oscType  = (OscType) (int) *parameterTree.getRawParameterValue ("oscType");
    currentParams.freq     = *parameterTree.getRawParameterValue ("freq");
    currentParams.detune   = *parameterTree.getRawParameterValue ("detune");
    currentParams.attack   = *parameterTree.getRawParameterValue ("attack");
    currentParams.decay    = *parameterTree.getRawParameterValue ("decay");
    currentParams.sustain  = *parameterTree.getRawParameterValue ("sustain");
    currentParams.release  = *parameterTree.getRawParameterValue ("release");
    currentParams.filterCutoff    = *parameterTree.getRawParameterValue ("filterCutoff");
    currentParams.filterResonance = *parameterTree.getRawParameterValue ("filterResonance");
    currentParams.amplitude       = *parameterTree.getRawParameterValue ("amplitude");

    // Render the current synth (mono) and spread to output channels
    const int numSamples = buffer.getNumSamples();
    float* chL = buffer.getWritePointer (0);
    float* chR = totalNumChannels > 1 ? buffer.getWritePointer (1) : chL;

    const float tAttack = currentParams.attack;
    const float tDecay = tAttack + currentParams.decay;
    const float tRelease = 2.0f - currentParams.release; // use a 2s note window for real-time
    const float tEnd = 2.0f;

    const float attackCoeff = currentParams.attack > 0.001f ? std::expf (-1.0f / (currentParams.attack * (float)currentSampleRate)) : 0.0f;
    const float decayCoeff  = currentParams.decay  > 0.001f ? std::expf (-1.0f / (currentParams.decay  * (float)currentSampleRate)) : 0.0f;
    const float releaseCoeff= currentParams.release> 0.001f ? std::expf (-1.0f / (currentParams.release* (float)currentSampleRate)) : 0.0f;

    float phase = synthPhase;
    float envLevel = synthEnv;
    int envState = synthEnvState;
    float filterS1 = synthFilterS1, filterS2 = synthFilterS2;
    uint32_t noiseState = synthNoiseState;

    const float sampleRateF = (float) currentSampleRate;

    // Simple note-on trigger: if any MIDI note on, restart envelope
    bool noteOn = false;
    for (const auto& metadata : midiMessages)
    {
        if (metadata.getMessage().isNoteOn()) { noteOn = true; break; }
    }
    if (noteOn) { envState = 1; envLevel = 0.01f; phase = 0.0f; }

    for (int i = 0; i < numSamples; ++i)
    {
        const float t = (float)i / sampleRateF;

        if (t < tAttack) { envState = 1;
            if (attackCoeff > 0.0f) envLevel += (1.0f - envLevel) * (1.0f - attackCoeff); else envLevel = 1.0f; }
        else if (t < tDecay) { envState = 2;
            if (decayCoeff > 0.0f) envLevel += (currentParams.sustain - envLevel) * (1.0f - decayCoeff); else envLevel = currentParams.sustain; }
        else if (t < tRelease) { envState = 3; envLevel = currentParams.sustain; }
        else { envState = 4;
            if (releaseCoeff > 0.0f) envLevel *= releaseCoeff; else envLevel = 0.0f;
            if (envLevel < 0.0001f) envLevel = 0.0f; }

        float osc = GenopatchDSP::oscSample (currentParams.oscType, phase,
            currentParams.freq + currentParams.detune * 0.01f, sampleRateF, noiseState);
        float filtered = GenopatchDSP::svfLowpass (filterS1, filterS2, osc,
            currentParams.filterCutoff, currentParams.filterResonance, sampleRateF);
        float out = filtered * envLevel * currentParams.amplitude;
        if (out > 1.0f) out = 1.0f; if (out < -1.0f) out = -1.0f;

        chL[i] = out;
        if (chR != chL) chR[i] = out;
    }

    synthPhase = phase; synthEnv = envLevel; synthEnvState = envState;
    synthFilterS1 = filterS1; synthFilterS2 = filterS2; synthNoiseState = noiseState;

    // Update read-only GA display params
    bestFitnessValue.store (bestFitness());
    currentGenValue.store (currentGeneration());
}

bool GenopatchAudioProcessor::loadReferenceFile (const juce::File& file)
{
    if (!file.existsAsFile()) return false;

    juce::AudioFormatManager formatManager;
    formatManager.registerBasicFormats();

    std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (file));
    if (!reader) return false;

    const int numChannels = (int) juce::jmin (2, (int)reader->numChannels);
    const double sampleRate = reader->sampleRate;
    referenceSampleRate = sampleRate;

    // Read first 2 seconds
    const int64 maxSamples = (int64) (2.0 * sampleRate);
    const int64 samplesToRead = juce::jmin (maxSamples, reader->lengthInSamples);
    const int numSamples = (int) samplesToRead;

    referenceBuffer.setSize (numChannels, numSamples);
    reader->read (&referenceBuffer, 0, numSamples, 0, true, true);

    referenceDurationSeconds = (float) (numSamples / sampleRate);

    // Mix to mono for feature extraction (use channel 0)
    juce::AudioBuffer<float> mono (1, numSamples);
    for (int i = 0; i < numSamples; ++i)
        mono.setSample (0, i, referenceBuffer.getSample (0, i));

    referenceFeatures = extractFeatures (mono, sampleRate);
    referenceLoaded = true;

    // Reconfigure GA with new target + duration
    ga = std::make_unique<GenopatchGA> (20, 30, 0.3f, 2, referenceFeatures, referenceDurationSeconds, sampleRate);

    return true;
}

void GenopatchAudioProcessor::startEvolution()
{
    if (!referenceLoaded) return;
    if (ga->isRunning()) return;

    const int generations = (int) *parameterTree.getRawParameterValue ("generations");
    const int popSize = (int) *parameterTree.getRawParameterValue ("populationSize");
    const float mutRate = *parameterTree.getRawParameterValue ("mutationRate");

    ga = std::make_unique<GenopatchGA> (popSize, generations, mutRate, 2,
                      referenceFeatures, referenceDurationSeconds, currentSampleRate);

    ga->start (
        [this] (int gen, float bestFit, const SynthParams& bestParams)
        {
            bestFitnessValue.store (bestFit);
            currentGenValue.store (gen);
            // Update APVTS read-only params on message thread
            juce::MessageManager::callAsync ([this, bestFit, gen]()
            {
                *parameterTree.getRawParameterValue ("bestFitness") = bestFit;
                *parameterTree.getRawParameterValue ("currentGeneration") = (float) gen;
            });
            // Also update editor-level best params copy (message-thread safe via atomic not needed; editor polls)
            {
                std::lock_guard<std::mutex> lock (gaMutex);
                latestBestParams = bestParams;
            }
        },
        [this] { return !ga->isRunning(); }
    );
}

void GenopatchAudioProcessor::stopEvolution()
{
    ga->stop();
}

void GenopatchAudioProcessor::applyBestParams()
{
    SynthParams p;
    {
        std::lock_guard<std::mutex> lock (gaMutex);
        p = latestBestParams;
    }
    currentParams = p;
    // Write to APVTS so UI reflects
    *parameterTree.getRawParameterValue ("oscType") = (float)(int)p.oscType;
    *parameterTree.getRawParameterValue ("freq") = p.freq;
    *parameterTree.getRawParameterValue ("detune") = p.detune;
    *parameterTree.getRawParameterValue ("attack") = p.attack;
    *parameterTree.getRawParameterValue ("decay") = p.decay;
    *parameterTree.getRawParameterValue ("sustain") = p.sustain;
    *parameterTree.getRawParameterValue ("release") = p.release;
    *parameterTree.getRawParameterValue ("filterCutoff") = p.filterCutoff;
    *parameterTree.getRawParameterValue ("filterResonance") = p.filterResonance;
    *parameterTree.getRawParameterValue ("amplitude") = p.amplitude;
}

void GenopatchAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = parameterTree.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void GenopatchAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState (getXmlFromBinary (data, sizeInBytes));
    if (xmlState.get() != nullptr)
        parameterTree.replaceState (juce::ValueTree::fromXml (*xmlState));
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new GenopatchAudioProcessor();
}
