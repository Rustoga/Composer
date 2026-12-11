#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <cmath>
#include <random>
#include <algorithm>

//==============================================================================
// VocAbysDSPVoice Implementation
//==============================================================================

VocAbysDSPVoice::VocAbysDSPVoice()
{
    envState = EnvOff;
    envLevel = 0.0f;
    masterVolume = 1.0f;
}

VocAbysDSPVoice::~VocAbysDSPVoice() {}

bool VocAbysDSPVoice::canPlaySound (juce::SynthesiserSound* sound)
{
    return dynamic_cast<VocAbysSound*> (sound) != nullptr;
}

void VocAbysDSPVoice::prepare (double sampleRate_, int /*samplesPerBlock*/)
{
    double sr = (sampleRate_ > 1000.0) ? sampleRate_ : 44100.0;
    sampleRate = sr;
    invSampleRate = 1.0f / (float)sr;

    noiseState[0] = 123456789u;
    noiseState[1] = 987654321u;
    brownState[0] = brownState[1] = 0.0f;
    for (int i = 0; i < 3; ++i) pinkPole[i][0] = pinkPole[i][1] = 0.0f;
    dcX[0] = dcX[1] = dcY[0] = dcY[1] = 0.0f;

    for (int i = 0; i < 4; ++i)
    {
        waveEnv[i].phase = 0.0f;
        waveEnv[i].swellValue = 0.0f;
        waveEnv[i].surfValue = 0.0f;
        waveEnv[i].inSurf = false;
        waveEnv[i].surfTimer = 0.0f;
    }

    subOscPhase[0] = 0.0f;
    subOscPhase[1] = 0.5f;
    for (int i = 0; i < 4; ++i) allpassState[i][0] = allpassState[i][1] = 0.0f;
    allpassPhase = 0.0f;

    for (int i = 0; i < maxDroplets; ++i) droplets[i].active = false;
    dropletTimer = 0.0f;
    windGustPhase = 0.0f;
    bubbleTimer = 0.0f;

    envState = EnvOff;
    envLevel = 0.0f;
    updateEnvelopeCoeffs();

    for (int i = 0; i < 2; ++i)
    {
        svfDeepS1[i] = svfDeepS2[i] = 0.0f;
        svfSurfS1[i] = svfSurfS2[i] = 0.0f;
        svfSprayS1[i] = svfSprayS2[i] = 0.0f;
        svfUnderLP1[i] = svfUnderLP2[i] = 0.0f;
        svfRainBedS1[i] = svfRainBedS2[i] = 0.0f;
        svfImpactS1[i] = svfImpactS2[i] = 0.0f;
        dropletState1[i] = dropletState2[i] = 0.0f;
    }
    for (int i = 0; i < maxDroplets; ++i) droplets[i].active = false;
    dropletTimer = 0.0f;
    windGustPhase = 0.0f;
    bubbleTimer = 0.0f;
}

void VocAbysDSPVoice::startNote (int midiNoteNumber, float velocity,
                                 juce::SynthesiserSound*, int /*currentPitchWheelPosition*/)
{
    currentNote = midiNoteNumber;
    currentVelocity = velocity;

    envTarget = 1.0f;
    envState = EnvAttack;
    envLevel = 0.05f;
    updateEnvelopeCoeffs();

    float phaseOffset = static_cast<float> (midiNoteNumber) * 0.1f;
    for (int i = 0; i < 4; ++i)
    {
        waveEnv[i].phase = phaseOffset + i * 0.25f;
        waveEnv[i].swellValue = 0.0f;
        waveEnv[i].surfValue = 0.0f;
        waveEnv[i].inSurf = false;
        waveEnv[i].surfTimer = 0.0f;
    }

    subOscPhase[0] = 0.0f;
    subOscPhase[1] = 0.5f;
    for (int i = 0; i < 4; ++i) allpassState[i][0] = allpassState[i][1] = 0.0f;
    allpassPhase = 0.0f;

    for (int i = 0; i < maxDroplets; ++i) droplets[i].active = false;
    dropletTimer = 0.0f;
    windGustPhase = 0.0f;
    bubbleTimer = 0.0f;

    noiseState[0] ^= (midiNoteNumber * 1000u);
    noiseState[1] ^= (midiNoteNumber * 100u);
}

void VocAbysDSPVoice::stopNote (float /*velocity*/, bool allowTailOff)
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

void VocAbysDSPVoice::updateEnvelopeCoeffs()
{
    auto makeCoeff = [this] (float timeSec)
    {
        if (timeSec <= 0.001f) return 0.0f;
        return std::expf (-1.0f / (timeSec * sampleRate));
    };

    envAttackCoeff  = makeCoeff (attack);
    envDecayCoeff   = makeCoeff (decay);
    envReleaseCoeff = makeCoeff (release);
}

void VocAbysDSPVoice::processEnvelope()
{
    switch (envState)
    {
        case EnvAttack:
            if (envAttackCoeff > 0.0f)
                envLevel += (envTarget - envLevel) * (1.0f - envAttackCoeff);
            else
                envLevel = envTarget;
            if (envLevel >= envTarget * 0.999f)
            {
                envLevel = envTarget;
                envState = EnvDecay;
            }
            break;

        case EnvDecay:
            if (envDecayCoeff > 0.0f)
                envLevel += (envTarget * sustain - envLevel) * (1.0f - envDecayCoeff);
            else
                envLevel = envTarget * sustain;
            if (std::abs (envLevel - envTarget * sustain) < 0.001f)
            {
                envLevel = envTarget * sustain;
                envState = EnvSustain;
            }
            break;

        case EnvSustain:
            envLevel = envTarget * sustain;
            break;

        case EnvRelease:
            envLevel *= envReleaseCoeff;
            if (envLevel < 0.0001f)
            {
                envLevel = 0.0f;
                envState = EnvOff;
                clearCurrentNote();
            }
            break;

        case EnvOff:
            envLevel = 0.0f;
            break;
    }
}

//==============================================================================
// Noise Generators
//==============================================================================

float VocAbysDSPVoice::whiteNoise (int ch)
{
    noiseState[ch] = noiseState[ch] * 1664525u + 1013904223u;
    return (static_cast<float> (noiseState[ch]) / 4294967296.0f) * 2.0f - 1.0f;
}

float VocAbysDSPVoice::brownNoise (int ch)
{
    float w = whiteNoise (ch);
    brownState[ch] = 0.997f * brownState[ch] + 0.003f * w;
    return brownState[ch] * 10.0f;
}

float VocAbysDSPVoice::pinkNoise (int ch, float input)
{
    static constexpr float pinkFreqs[3] = { 35.0f, 350.0f, 3500.0f };
    float out = input;
    for (int i = 0; i < 3; ++i)
    {
        float a = std::expf (-2.0f * juce::MathConstants<float>::pi * pinkFreqs[i] * invSampleRate);
        out = out * (1.0f - a) + pinkPole[i][ch] * a;
        pinkPole[i][ch] = out;
    }
    return out;
}

float VocAbysDSPVoice::dcBlocker (int ch, float input)
{
    float y = input - dcX[ch] + 0.995f * dcY[ch];
    dcX[ch] = input;
    dcY[ch] = y;
    return y;
}

//==============================================================================
// State Variable TPT Filters
//==============================================================================

float VocAbysDSPVoice::svfLowpass (int ch, float input, float& s1, float& s2, float freq, float q)
{
    float nyquist = 0.45f * (float)sampleRate;
    freq = juce::jlimit (20.0f, nyquist, freq);
    q = juce::jlimit (0.5f, 10.0f, q);

    float g = std::tan (juce::MathConstants<float>::pi * freq * invSampleRate);
    float k = 1.0f / q;
    float v1 = (1.0f - g * k) / (1.0f + g * k);
    float v2 = g / (1.0f + g * k);

    float hp = input - s1 * k - s2;
    float bp = v2 * hp + s1;
    float lp = v2 * bp + s2;

    s1 = v2 * hp + bp;
    s2 = v2 * bp + lp;

    return lp;
}

float VocAbysDSPVoice::svfBandpass (int ch, float input, float& s1, float& s2, float freq, float q)
{
    float nyquist = 0.45f * (float)sampleRate;
    freq = juce::jlimit (20.0f, nyquist, freq);
    q = juce::jlimit (0.5f, 10.0f, q);

    float g = std::tan (juce::MathConstants<float>::pi * freq * invSampleRate);
    float k = 1.0f / q;
    float v1 = (1.0f - g * k) / (1.0f + g * k);
    float v2 = g / (1.0f + g * k);

    float hp = input - s1 * k - s2;
    float bp = v2 * hp + s1;
    float lp = v2 * bp + s2;

    s1 = v2 * hp + bp;
    s2 = v2 * bp + lp;

    return bp;
}

float VocAbysDSPVoice::svfHighpass (int ch, float input, float& s1, float& s2, float freq, float q)
{
    float nyquist = 0.45f * (float)sampleRate;
    freq = juce::jlimit (20.0f, nyquist, freq);
    q = juce::jlimit (0.5f, 10.0f, q);

    float g = std::tan (juce::MathConstants<float>::pi * freq * invSampleRate);
    float k = 1.0f / q;
    float v1 = (1.0f - g * k) / (1.0f + g * k);
    float v2 = g / (1.0f + g * k);

    float hp = input - s1 * k - s2;
    float bp = v2 * hp + s1;
    float lp = v2 * bp + s2;

    s1 = v2 * hp + bp;
    s2 = v2 * bp + lp;

    return hp;
}

//==============================================================================
// All-pass Filter
//==============================================================================

float VocAbysDSPVoice::allpassFilter (int stage, int ch, float input, float freq, float depth)
{
    float modulatedFreq = freq * (1.0f + depth * std::sin (allpassPhase + stage * 0.5f));
    float nyquist = 0.45f * (float)sampleRate;
    modulatedFreq = juce::jlimit (20.0f, nyquist, modulatedFreq);

    float g = std::tan (juce::MathConstants<float>::pi * modulatedFreq * invSampleRate);
    float a1 = (1.0f - g) / (1.0f + g);

    float out = a1 * input + allpassState[stage][ch];
    allpassState[stage][ch] = input - a1 * out;

    return out;
}

//==============================================================================
// Wave Envelope (Asymmetric)
//==============================================================================

float VocAbysDSPVoice::processWaveEnvelope (WaveEnvelope& env, float rate, float depth,
                                            float surfAmt, float sprayAmt, bool isLeft)
{
    float dt = invSampleRate;
    env.phase += rate * dt;
    if (env.phase >= 1.0f) env.phase -= 1.0f;

    float swellPhase = env.phase;
    float surfThreshold = 0.7f;
    float decayEnd = 0.9f;

    float swellOut = 0.0f, surfOut = 0.0f, sprayOut = 0.0f;

    if (swellPhase < surfThreshold)
    {
        float t = swellPhase / surfThreshold;
        swellOut = depth * std::log1pf (t * 9.0f) / std::log1pf (9.0f);
    }
    else if (swellPhase < decayEnd)
    {
        float t = (swellPhase - surfThreshold) / (decayEnd - surfThreshold);
        surfOut = surfAmt * (1.0f - t) * (1.0f - t);
        swellOut = depth * (1.0f - t * 0.5f);

        if (!env.inSurf && t < 0.2f)
        {
            env.inSurf = true;
            env.surfTimer = 0.0f;
        }
        if (env.inSurf)
        {
            env.surfTimer += invSampleRate;
            sprayOut = sprayAmt * std::expf (-env.surfTimer * 150.0f) * whiteNoise (0);
            if (env.surfTimer > 0.05f) env.inSurf = false;
        }
    }
    else
    {
        swellOut = 0.0f;
        env.inSurf = false;
    }

    env.swellValue = swellOut;
    env.surfValue = surfOut;

    return swellOut + surfOut + sprayOut;
}

//==============================================================================
// Sub-harmonic Oscillator
//==============================================================================

float VocAbysDSPVoice::processSubOsc (int ch, float freq, float depth)
{
    float dt = invSampleRate;
    subOscPhase[ch] += freq * dt;
    if (subOscPhase[ch] >= 1.0f) subOscPhase[ch] -= 1.0f;

    float osc = std::sin (2.0f * juce::MathConstants<float>::pi * subOscPhase[ch]);
    return osc * depth;
}

//==============================================================================
// All-pass Chain
//==============================================================================

float VocAbysDSPVoice::processAllpassChain (int ch, float input, float depth, float rate)
{
    float dt = invSampleRate;
    allpassPhase += rate * dt;
    if (allpassPhase >= 1.0f) allpassPhase -= 1.0f;

    float signal = input;
    static constexpr float baseFreqs[4] = { 200.0f, 400.0f, 800.0f, 1600.0f };
    for (int i = 0; i < 4; ++i)
    {
        signal = allpassFilter (i, ch, signal, baseFreqs[i], depth);
    }
    return signal;
}

//==============================================================================
// Droplet Generator
//==============================================================================

void VocAbysDSPVoice::spawnDroplets (float rate, float density, float dt)
{
    float prob = rate * dt * density;
    dropletTimer += dt;

    if (dropletTimer >= 1.0f / rate)
    {
        dropletTimer = 0.0f;
        for (int i = 0; i < maxDroplets; ++i)
        {
            if (!droplets[i].active)
            {
                droplets[i].active = true;
                droplets[i].envelope = 1.0f;
                droplets[i].decay = juce::jmap (density, 0.0f, 1.0f, 0.005f, 0.025f);
                droplets[i].freq = juce::jmap (density, 0.0f, 1.0f, 1000.0f, 5000.0f);
                droplets[i].pan = static_cast<float> (noiseState[0]) / 4294967296.0f;
                break;
            }
        }
    }

    if (static_cast<float> (noiseState[0]) / 4294967296.0f < prob)
    {
        for (int i = 0; i < maxDroplets; ++i)
        {
            if (!droplets[i].active)
            {
                droplets[i].active = true;
                droplets[i].envelope = 1.0f;
                droplets[i].decay = juce::jmap (density, 0.0f, 1.0f, 0.005f, 0.025f);
                droplets[i].freq = juce::jmap (density, 0.0f, 1.0f, 1000.0f, 5000.0f);
                droplets[i].pan = static_cast<float> (noiseState[1]) / 4294967296.0f;
                break;
            }
        }
    }
}

float VocAbysDSPVoice::processDroplets (int ch, float dt)
{
    float out = 0.0f;
    for (int i = 0; i < maxDroplets; ++i)
    {
        if (!droplets[i].active) continue;

        droplets[i].envelope *= std::expf (-droplets[i].decay * sampleRate * dt);
        if (droplets[i].envelope < 0.001f)
        {
            droplets[i].active = false;
            continue;
        }

        float bp = svfBandpass (ch, whiteNoise (ch), dropletState1[ch], dropletState2[ch],
                                droplets[i].freq, 10.0f);

        float panL = std::cos (droplets[i].pan * juce::MathConstants<float>::halfPi);
        float panR = std::sin (droplets[i].pan * juce::MathConstants<float>::halfPi);
        float pan = (ch == 0) ? panL : panR;

        out += bp * droplets[i].envelope * pan;
    }
    return out;
}

float VocAbysDSPVoice::windGustLFO (float rate, float depth)
{
    float dt = invSampleRate;
    windGustPhase += rate * dt;
    if (windGustPhase >= 1.0f) windGustPhase -= 1.0f;

    float lfo = std::sin (2.0f * juce::MathConstants<float>::pi * windGustPhase);
    return 1.0f + depth * lfo * 0.5f;
}

float VocAbysDSPVoice::getPitchScale (int midiNote) const
{
    float semitones = static_cast<float> (midiNote) - pitchCenter;
    float octaves = semitones / 12.0f;
    octaves = juce::jlimit (-2.0f, 2.0f, octaves);
    return std::pow (2.0f, octaves);
}

float VocAbysDSPVoice::getVelocityScale (float velocity) const
{
    return 0.3f + 0.7f * velocity;
}

//==============================================================================
// Main Render Loop
//==============================================================================

void VocAbysDSPVoice::renderNextBlock (juce::AudioBuffer<float>& outputBuffer, int startSample, int numSamples)
{
    if (!isVoiceActive()) return;

    auto* chL = outputBuffer.getWritePointer (0);
    auto* chR = outputBuffer.getWritePointer (1);

    Mode currentMode = static_cast<Mode> (static_cast<int> (mode));
    float pitchScale = getPitchScale (currentNote);
    float velScale = getVelocityScale (currentVelocity);

    for (int i = 0; i < numSamples; ++i)
    {
        int idx = startSample + i;
        float dt = invSampleRate;

        processEnvelope();
        float env = envLevel * 0.3f * masterVolume;

        float wL = whiteNoise (0);
        float wR = whiteNoise (1);
        float bL = brownNoise (0);
        float bR = brownNoise (1);
        float pL = dcBlocker (0, pinkNoise (0, wL));
        float pR = dcBlocker (1, pinkNoise (1, wR));

        float outL = 0.0f, outR = 0.0f;

        switch (currentMode)
        {
            case Mode::AbyssalWaves:
            {
                float swellL = processWaveEnvelope (waveEnv[0], swellRate * pitchScale,
                                                    swellDepth * velScale, surfAmount, sprayAmount, true);
                float swellR = processWaveEnvelope (waveEnv[1], swellRate * pitchScale * 1.05f,
                                                    swellDepth * velScale, surfAmount, sprayAmount, false);
                float surfL = waveEnv[0].surfValue;
                float surfR = waveEnv[1].surfValue;

                float rumbleFreq = 60.0f + 120.0f * swellL;
                float deepL = svfLowpass (0, pL, svfDeepS1[0], svfDeepS2[0], rumbleFreq, 1.0f);
                float deepR = svfLowpass (1, pR, svfDeepS1[1], svfDeepS2[1], rumbleFreq, 1.0f);

                float surfFreq = 150.0f + 4350.0f * surfL;
                float surfQ = 2.0f + 3.0f * surfL;
                float surfBandL = svfBandpass (0, wL, svfSurfS1[0], svfSurfS2[0], surfFreq, surfQ);
                float surfBandR = svfBandpass (1, wR, svfSurfS1[1], svfSurfS2[1], surfFreq, surfQ);
                surfBandL *= surfL * surfAmount * velScale;
                surfBandR *= surfR * surfAmount * velScale;

                float sprayL = svfHighpass (0, wL, svfSprayS1[0], svfSprayS2[0], 3000.0f, 0.7f);
                float sprayR = svfHighpass (1, wR, svfSprayS1[1], svfSprayS2[1], 3000.0f, 0.7f);
                sprayL *= waveEnv[0].surfValue * sprayAmount;
                sprayR *= waveEnv[1].surfValue * sprayAmount;

                float coreMix = 0.4f, surfMix = 0.5f, sprayMix = 0.3f;
                outL = deepL * coreMix + surfBandL * surfMix + sprayL * sprayMix;
                outR = deepR * coreMix + surfBandR * surfMix + sprayR * sprayMix;

                float mid = (outL + outR) * 0.5f;
                float side = (outL - outR) * 0.5f * stereoWidth;
                outL = mid + side;
                outR = mid - side;
                break;
            }

            case Mode::DeepTrench:
            {
                float brownL = bL * brownMix;
                float brownR = bR * brownMix;

                float subL = processSubOsc (0, subFreq * pitchScale * 0.5f, subDepth);
                float subR = processSubOsc (1, subFreq * pitchScale * 0.5f, subDepth);
                subL *= (1.0f - brownMix);
                subR *= (1.0f - brownMix);

                float sumL = brownL + subL;
                float sumR = brownR + subR;

                float lpFreq = 80.0f + 170.0f * (brownMix * 0.5f + subDepth * 0.5f);
                float deepOutL = svfLowpass (0, sumL, svfDeepS1[0], svfDeepS2[0], lpFreq, resonanceQ);
                float deepOutR = svfLowpass (1, sumR, svfDeepS1[1], svfDeepS2[1], lpFreq, resonanceQ);

                float dt = invSampleRate;
                allpassPhase += phaseDrift * dt;
                if (allpassPhase >= 1.0f) allpassPhase -= 1.0f;

                float driftFreq = 50.0f + 500.0f * std::sin (2.0f * juce::MathConstants<float>::pi * allpassPhase);
                float g = std::tan (juce::MathConstants<float>::pi * driftFreq * invSampleRate);
                float a1 = (1.0f - g) / (1.0f + g);

                float driftL = a1 * deepOutL + allpassState[0][0];
                allpassState[0][0] = deepOutL - a1 * driftL;
                float driftR = a1 * deepOutR + allpassState[0][1];
                allpassState[0][1] = deepOutR - a1 * driftR;

                outL = driftL;
                outR = driftR;
                break;
            }

            case Mode::Submerged:
            {
                float pL = dcBlocker (0, pinkNoise (0, wL));
                float pR = dcBlocker (1, pinkNoise (1, wR));

                float lpFreq = lpCutoff * pitchScale;
                float lp1L = svfLowpass (0, pL, svfUnderLP1[0], svfUnderLP2[0], lpFreq, lpResonance);
                float lp1R = svfLowpass (1, pR, svfUnderLP1[1], svfUnderLP2[1], lpFreq, lpResonance);
                float lp2L = svfLowpass (0, lp1L, svfUnderLP1[0], svfUnderLP2[0], lpFreq, lpResonance);
                float lp2R = svfLowpass (1, lp1R, svfUnderLP1[1], svfUnderLP2[1], lpFreq, lpResonance);

                float dispL = processAllpassChain (0, lp2L, allpassDepth, allpassRate);
                float dispR = processAllpassChain (1, lp2R, allpassDepth, allpassRate);

                float bubbleL = 0.0f, bubbleR = 0.0f;
                bubbleTimer += invSampleRate;
                if (bubbleTimer > 1.0f / bubbleRate)
                {
                    bubbleTimer = 0.0f;
                    if (whiteNoise (0) > 0.7f)
                    {
                        bubbleL = brownNoise (0) * bubbleAmount * velScale;
                        bubbleR = brownNoise (1) * bubbleAmount * velScale;
                    }
                }

                outL = dispL + bubbleL;
                outR = dispR + bubbleR;
                break;
            }

            case Mode::LightMist:
            {
                spawnDroplets (dropletRate * pitchScale * 0.5f, dropletDensity * 0.3f, invSampleRate);
                float dropsL = processDroplets (0, invSampleRate);
                float dropsR = processDroplets (1, invSampleRate);

                float airL = pL * 0.1f * rainBedMix;
                float airR = pR * 0.1f * rainBedMix;

                outL = dropsL + airL;
                outR = dropsR + airR;
                break;
            }

            case Mode::SteadyRain:
            {
                spawnDroplets (dropletRate * pitchScale, dropletDensity, invSampleRate);
                float dropsL = processDroplets (0, invSampleRate);
                float dropsR = processDroplets (1, invSampleRate);

                float bedFreq = rainBedFreq * pitchScale;
                float bedL = svfBandpass (0, pL, svfRainBedS1[0], svfRainBedS2[0], bedFreq, 2.0f);
                float bedR = svfBandpass (1, pR, svfRainBedS1[1], svfRainBedS2[1], bedFreq, 2.0f);
                bedL *= rainBedMix * rainBedWidth;
                bedR *= rainBedMix * rainBedWidth;

                float microLFO = 1.0f + 0.02f * std::sin (2.0f * juce::MathConstants<float>::pi * 0.3f * 0 * invSampleRate);

                outL = (dropsL + bedL) * microLFO;
                outR = (dropsR + bedR) * microLFO;
                break;
            }

            case Mode::StormSurge:
            {
                spawnDroplets (dropletRate * pitchScale * 2.0f, dropletDensity * 1.5f, invSampleRate);
                float dropsL = processDroplets (0, invSampleRate);
                float dropsR = processDroplets (1, invSampleRate);

                float sheetL = pL * 0.6f;
                float sheetR = pR * 0.6f;

                float impactFreq = 120.0f + 280.0f * impactMix;
                float impactL = svfBandpass (0, bL, svfImpactS1[0], svfImpactS2[0], impactFreq, 1.5f);
                float impactR = svfBandpass (1, bR, svfImpactS1[1], svfImpactS2[1], impactFreq, 1.5f);
                impactL *= impactMix * velScale;
                impactR *= impactMix * velScale;

                float windGust = windGustLFO (windGustRate, windGustDepth);
                float windLPFreq = 500.0f + 3000.0f * (windGust - 1.0f);
                float windL = svfLowpass (0, sheetL, svfDeepS1[0], svfDeepS2[0], windLPFreq, 0.7f);
                float windR = svfLowpass (1, sheetR, svfDeepS1[1], svfDeepS2[1], windLPFreq, 0.7f);

                outL = dropsL + windL + impactL;
                outR = dropsR + windR + impactR;
                break;
            }

            default:
                outL = wL * 0.5f;
                outR = wR * 0.5f;
                break;
        }

        outL *= env;
        outR *= env;

        outL = std::tanhf (outL);
        outR = std::tanhf (outR);

        if (!std::isfinite (outL)) outL = 0.0f;
        if (!std::isfinite (outR)) outR = 0.0f;

        outputBuffer.addSample (0, startSample + i, outL);
        outputBuffer.addSample (1, startSample + i, outR);

        float absL = std::abs (outL);
        peakLevel = std::max (peakLevel * 0.995f, absL);
        rmsLevel = rmsLevel * 0.999f + absL * absL * 0.001f;
    }
}


//==============================================================================
// VocAbysAudioProcessor Implementation
//==============================================================================

VocAbysAudioProcessor::VocAbysAudioProcessor()
    : AudioProcessor (BusesProperties()
                      .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
    , parameterTree (*this, nullptr, juce::Identifier ("VocAbys"),
        juce::AudioProcessorValueTreeState::ParameterLayout (
            std::make_unique<juce::AudioParameterInt> ("mode", "Mode", 0,
                static_cast<int> (VocAbysDSPVoice::Mode::ModeCount) - 1, 0),

            // Mode 0: Abyssal Waves
            std::make_unique<juce::AudioParameterFloat> ("waveDepth", "Wave Depth", 0.0f, 1.0f, 0.5f),
            std::make_unique<juce::AudioParameterFloat> ("swellRate", "Swell Rate", 0.05f, 2.0f, 0.3f),
            std::make_unique<juce::AudioParameterFloat> ("swellDepth", "Swell Depth", 0.0f, 1.0f, 0.7f),
            std::make_unique<juce::AudioParameterFloat> ("surfAmount", "Surf Amount", 0.0f, 1.0f, 0.5f),
            std::make_unique<juce::AudioParameterFloat> ("sprayAmount", "Spray Amount", 0.0f, 1.0f, 0.3f),
            std::make_unique<juce::AudioParameterFloat> ("stereoWidth", "Stereo Width", 0.0f, 1.0f, 0.8f),

            // Mode 1: Deep Trench
            std::make_unique<juce::AudioParameterFloat> ("brownMix", "Brown Mix", 0.0f, 1.0f, 0.7f),
            std::make_unique<juce::AudioParameterFloat> ("subFreq", "Sub Freq", 30.0f, 250.0f, 80.0f),
            std::make_unique<juce::AudioParameterFloat> ("subDepth", "Sub Depth", 0.0f, 1.0f, 0.5f),
            std::make_unique<juce::AudioParameterFloat> ("resonanceQ", "Resonance Q", 0.5f, 5.0f, 2.0f),
            std::make_unique<juce::AudioParameterFloat> ("phaseDrift", "Phase Drift", 0.0f, 1.0f, 0.2f),

            // Mode 2: Submerged
            std::make_unique<juce::AudioParameterFloat> ("lpCutoff", "LP Cutoff", 180.0f, 550.0f, 350.0f),
            std::make_unique<juce::AudioParameterFloat> ("lpResonance", "LP Resonance", 0.0f, 1.0f, 0.3f),
            std::make_unique<juce::AudioParameterFloat> ("allpassDepth", "Allpass Depth", 0.0f, 1.0f, 0.4f),
            std::make_unique<juce::AudioParameterFloat> ("allpassRate", "Allpass Rate", 0.01f, 1.0f, 0.15f),
            std::make_unique<juce::AudioParameterFloat> ("bubbleRate", "Bubble Rate", 0.1f, 5.0f, 0.5f),
            std::make_unique<juce::AudioParameterFloat> ("bubbleAmount", "Bubble Amount", 0.0f, 1.0f, 0.3f),

            // Rain Modes
            std::make_unique<juce::AudioParameterFloat> ("dropletRate", "Droplet Rate", 1.0f, 100.0f, 15.0f),
            std::make_unique<juce::AudioParameterFloat> ("dropletDensity", "Droplet Density", 0.0f, 1.0f, 0.5f),
            std::make_unique<juce::AudioParameterFloat> ("dropletFreq", "Droplet Freq", 500.0f, 8000.0f, 3000.0f),
            std::make_unique<juce::AudioParameterFloat> ("dropletDecay", "Droplet Decay", 0.001f, 0.1f, 0.015f),
            std::make_unique<juce::AudioParameterFloat> ("rainBedMix", "Rain Bed Mix", 0.0f, 1.0f, 0.4f),
            std::make_unique<juce::AudioParameterFloat> ("rainBedFreq", "Rain Bed Freq", 200.0f, 5000.0f, 1500.0f),
            std::make_unique<juce::AudioParameterFloat> ("rainBedWidth", "Rain Bed Width", 0.0f, 1.0f, 0.5f),
            std::make_unique<juce::AudioParameterFloat> ("impactMix", "Impact Mix", 0.0f, 1.0f, 0.3f),
            std::make_unique<juce::AudioParameterFloat> ("windGustRate", "Wind Gust Rate", 0.01f, 0.5f, 0.05f),
            std::make_unique<juce::AudioParameterFloat> ("windGustDepth", "Wind Gust Depth", 0.0f, 1.0f, 0.3f),

            // Global ADSR
            std::make_unique<juce::AudioParameterFloat> ("attack", "Attack", 0.001f, 5.0f, 0.05f),
            std::make_unique<juce::AudioParameterFloat> ("decay", "Decay", 0.001f, 5.0f, 0.2f),
            std::make_unique<juce::AudioParameterFloat> ("sustain", "Sustain", 0.0f, 1.0f, 0.6f),
            std::make_unique<juce::AudioParameterFloat> ("release", "Release", 0.001f, 10.0f, 0.5f),

            // Master Volume
            std::make_unique<juce::AudioParameterFloat> ("masterVolume", "Master Volume", 0.0f, 1.0f, 1.0f),

            // Space/Room
            std::make_unique<juce::AudioParameterInt> ("spaceType", "Space", 0, 
                static_cast<int> (SpaceType::SpaceCount) - 1, 0),
            std::make_unique<juce::AudioParameterFloat> ("spaceMix", "Space Mix", 0.0f, 1.0f, 0.0f),
            std::make_unique<juce::AudioParameterBool> ("spaceEnabled", "Space Enabled", false),

            // Effects
            std::make_unique<juce::AudioParameterBool> ("delayEnabled", "Delay Enabled", false),
            std::make_unique<juce::AudioParameterFloat> ("delayMix", "Delay Mix", 0.0f, 1.0f, 0.3f),
            std::make_unique<juce::AudioParameterFloat> ("delayTime", "Delay Time", 0.0f, 1.0f, 0.3f),
            std::make_unique<juce::AudioParameterFloat> ("delayFeedback", "Delay Feedback", 0.0f, 1.0f, 0.3f),

            std::make_unique<juce::AudioParameterBool> ("distortionEnabled", "Distortion Enabled", false),
            std::make_unique<juce::AudioParameterFloat> ("distortionMix", "Distortion Mix", 0.0f, 1.0f, 0.3f),
            std::make_unique<juce::AudioParameterFloat> ("distortionDrive", "Distortion Drive", 0.0f, 1.0f, 0.3f),
            std::make_unique<juce::AudioParameterFloat> ("distortionTone", "Distortion Tone", 0.0f, 1.0f, 0.5f),

            std::make_unique<juce::AudioParameterBool> ("chorusEnabled", "Chorus Enabled", false),
            std::make_unique<juce::AudioParameterFloat> ("chorusMix", "Chorus Mix", 0.0f, 1.0f, 0.3f),
            std::make_unique<juce::AudioParameterFloat> ("chorusRate", "Chorus Rate", 0.0f, 1.0f, 0.5f),
            std::make_unique<juce::AudioParameterFloat> ("chorusDepth", "Chorus Depth", 0.0f, 1.0f, 0.5f),

            // Limiter
            std::make_unique<juce::AudioParameterBool> ("limiterEnabled", "Limiter Enabled", true),
            std::make_unique<juce::AudioParameterFloat> ("limiterCeiling", "Limiter Ceiling", -6.0f, 0.0f, -0.3f),

            // Global ADSR
            std::make_unique<juce::AudioParameterFloat> ("attack", "Attack", 0.001f, 5.0f, 0.05f),
            std::make_unique<juce::AudioParameterFloat> ("decay", "Decay", 0.001f, 5.0f, 0.2f),
            std::make_unique<juce::AudioParameterFloat> ("sustain", "Sustain", 0.0f, 1.0f, 0.6f),
            std::make_unique<juce::AudioParameterFloat> ("release", "Release", 0.001f, 10.0f, 0.5f),

            // Master Volume
            std::make_unique<juce::AudioParameterFloat> ("masterVolume", "Master Volume", 0.0f, 1.0f, 1.0f),

            // Drone / Hold mode
            std::make_unique<juce::AudioParameterBool> ("droneMode", "Drone / Hold", false),

            // Sample Player
            std::make_unique<juce::AudioParameterBool> ("sampleLoop", "Sample Loop", false),
            std::make_unique<juce::AudioParameterFloat> ("sampleGain", "Sample Gain", 0.0f, 1.0f, 0.5f)
        ))
{
    synthesiser.addSound (new VocAbysSound());
    for (int i = 0; i < 16; ++i)
    {
        auto* voice = new VocAbysDSPVoice();
        synthesiser.addVoice (voice);
    }

    // Generate default space IRs
    currentSpace = SpaceType::None;
}

VocAbysAudioProcessor::~VocAbysAudioProcessor() {}

void VocAbysAudioProcessor::prepareToPlay (double sampleRate_, int samplesPerBlock)
{
    synthesiser.setCurrentPlaybackSampleRate (sampleRate_);
    for (int i = 0; i < synthesiser.getNumVoices(); ++i)
    {
        if (auto* voice = dynamic_cast<VocAbysDSPVoice*> (synthesiser.getVoice (i)))
            voice->prepare (sampleRate_, samplesPerBlock);
    }

    audioFileHandler.prepare (sampleRate_);
    effects.prepare (sampleRate_, samplesPerBlock);
    convolution.prepare (sampleRate_, samplesPerBlock);
    limiter.prepare (sampleRate_);

    // Generate default space IR for default space type
    if (currentSpace != SpaceType::None)
    {
        auto ir = SpaceIRGenerator::generate (currentSpace, sampleRate_, 3.0f);
        convolution.loadIR (ir);
        convolution.setEnabled (spaceEnabled);
        convolution.setMix (spaceMix);
    }

    limiterEnabled = true;
}

void VocAbysAudioProcessor::releaseResources() {}

void VocAbysAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    auto totalNumOutputChannels = getTotalNumOutputChannels();

    // Clear ALL output channels FIRST (synth has no audio input)
    for (int ch = 0; ch < totalNumOutputChannels; ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    // Update all voice parameters from APVTS
    float modeVal = *parameterTree.getRawParameterValue ("mode");
    float masterVol = *parameterTree.getRawParameterValue ("masterVolume");

    // Mode 0: Abyssal Waves
    float waveDepthVal = *parameterTree.getRawParameterValue ("waveDepth");
    float swellRateVal = *parameterTree.getRawParameterValue ("swellRate");
    float swellDepthVal = *parameterTree.getRawParameterValue ("swellDepth");
    float surfAmountVal = *parameterTree.getRawParameterValue ("surfAmount");
    float sprayAmountVal = *parameterTree.getRawParameterValue ("sprayAmount");
    float stereoWidthVal = *parameterTree.getRawParameterValue ("stereoWidth");

    // Mode 1: Deep Trench
    float brownMixVal = *parameterTree.getRawParameterValue ("brownMix");
    float subFreqVal = *parameterTree.getRawParameterValue ("subFreq");
    float subDepthVal = *parameterTree.getRawParameterValue ("subDepth");
    float resonanceQVal = *parameterTree.getRawParameterValue ("resonanceQ");
    float phaseDriftVal = *parameterTree.getRawParameterValue ("phaseDrift");

    // Mode 2: Submerged
    float lpCutoffVal = *parameterTree.getRawParameterValue ("lpCutoff");
    float lpResonanceVal = *parameterTree.getRawParameterValue ("lpResonance");
    float allpassDepthVal = *parameterTree.getRawParameterValue ("allpassDepth");
    float allpassRateVal = *parameterTree.getRawParameterValue ("allpassRate");
    float bubbleRateVal = *parameterTree.getRawParameterValue ("bubbleRate");
    float bubbleAmountVal = *parameterTree.getRawParameterValue ("bubbleAmount");

    // Rain Modes
    float dropletRateVal = *parameterTree.getRawParameterValue ("dropletRate");
    float dropletDensityVal = *parameterTree.getRawParameterValue ("dropletDensity");
    float dropletFreqVal = *parameterTree.getRawParameterValue ("dropletFreq");
    float dropletDecayVal = *parameterTree.getRawParameterValue ("dropletDecay");
    float rainBedMixVal = *parameterTree.getRawParameterValue ("rainBedMix");
    float rainBedFreqVal = *parameterTree.getRawParameterValue ("rainBedFreq");
    float rainBedWidthVal = *parameterTree.getRawParameterValue ("rainBedWidth");
    float impactMixVal = *parameterTree.getRawParameterValue ("impactMix");
    float windGustRateVal = *parameterTree.getRawParameterValue ("windGustRate");
    float windGustDepthVal = *parameterTree.getRawParameterValue ("windGustDepth");

    // Global ADSR
    float attackVal = *parameterTree.getRawParameterValue ("attack");
    float decayVal = *parameterTree.getRawParameterValue ("decay");
    float sustainVal = *parameterTree.getRawParameterValue ("sustain");
    float releaseVal = *parameterTree.getRawParameterValue ("release");

    // Master Volume
    masterVolume = masterVol;

    // Space
    int spaceTypeVal = *parameterTree.getRawParameterValue ("spaceType");
    currentSpace = static_cast<SpaceType> (spaceTypeVal);
    spaceMix = *parameterTree.getRawParameterValue ("spaceMix");
    spaceEnabled = *parameterTree.getRawParameterValue ("spaceEnabled");

    // Effects
    delayState.enabled = *parameterTree.getRawParameterValue ("delayEnabled") > 0.5f;
    delayState.mix = *parameterTree.getRawParameterValue ("delayMix");
    delayState.param1 = *parameterTree.getRawParameterValue ("delayTime");
    delayState.param2 = *parameterTree.getRawParameterValue ("delayFeedback");

    distortionState.enabled = *parameterTree.getRawParameterValue ("distortionEnabled") > 0.5f;
    distortionState.mix = *parameterTree.getRawParameterValue ("distortionMix");
    distortionState.param1 = *parameterTree.getRawParameterValue ("distortionDrive");
    distortionState.param2 = *parameterTree.getRawParameterValue ("distortionTone");

    chorusState.enabled = *parameterTree.getRawParameterValue ("chorusEnabled") > 0.5f;
    chorusState.mix = *parameterTree.getRawParameterValue ("chorusMix");
    chorusState.param1 = *parameterTree.getRawParameterValue ("chorusRate");
    chorusState.param2 = *parameterTree.getRawParameterValue ("chorusDepth");

    // Limiter
    limiterEnabled = *parameterTree.getRawParameterValue ("limiterEnabled") > 0.5f;

    // Global ADSR
    float attackVal = *parameterTree.getRawParameterValue ("attack");
    float decayVal = *parameterTree.getRawParameterValue ("decay");
    float sustainVal = *parameterTree.getRawParameterValue ("sustain");
    float releaseVal = *parameterTree.getRawParameterValue ("release");

    // Master Volume
    masterVolume = *parameterTree.getRawParameterValue ("masterVolume");

    // Drone mode
    bool droneMode = *parameterTree.getRawParameterValue ("droneMode") > 0.5f;
    bool sampleLoop = *parameterTree.getRawParameterValue ("sampleLoop") > 0.5f;
    float sampleGain = *parameterTree.getRawParameterValue ("sampleGain");

    for (int i = 0; i < synthesiser.getNumVoices(); ++i)
    {
        if (auto* voice = dynamic_cast<VocAbysDSPVoice*> (synthesiser.getVoice (i)))
        {
            voice->mode = modeVal;
            voice->masterVolume = masterVolume;

            voice->waveDepth = waveDepthVal;
            voice->swellRate = swellRateVal;
            voice->swellDepth = swellDepthVal;
            voice->surfAmount = surfAmountVal;
            voice->sprayAmount = sprayAmountVal;
            voice->stereoWidth = stereoWidthVal;

            voice->brownMix = brownMixVal;
            voice->subFreq = subFreqVal;
            voice->subDepth = subDepthVal;
            voice->resonanceQ = resonanceQVal;
            voice->phaseDrift = phaseDriftVal;

            voice->lpCutoff = lpCutoffVal;
            voice->lpResonance = lpResonanceVal;
            voice->allpassDepth = allpassDepthVal;
            voice->allpassRate = allpassRateVal;
            voice->bubbleRate = bubbleRateVal;
            voice->bubbleAmount = bubbleAmountVal;

            voice->dropletRate = dropletRateVal;
            voice->dropletDensity = dropletDensityVal;
            voice->dropletFreq = dropletFreqVal;
            voice->dropletDecay = dropletDecayVal;
            voice->rainBedMix = rainBedMixVal;
            voice->rainBedFreq = rainBedFreqVal;
            voice->rainBedWidth = rainBedWidthVal;
            voice->impactMix = impactMixVal;
            voice->windGustRate = windGustRateVal;
            voice->windGustDepth = windGustDepthVal;

            voice->setEnvelopeParams (attackVal, decayVal, sustainVal, releaseVal);
        }
    }

    // Handle drone mode
    bool droneMode = *parameterTree.getRawParameterValue ("droneMode") > 0.5f;
    
    if (droneMode != droneModeActive)
    {
        if (droneMode)
        {
            synthesiser.noteOn (1, droneNote, droneVelocity);
        }
        else
        {
            synthesiser.noteOff (1, droneNote, 0.0f, true);
        }
        droneModeActive = droneMode;
    }

    // Safety: if drone mode is ON but no voices active, force a noteOn
    if (droneMode)
    {
        int activeVoices = 0;
        for (int i = 0; i < synthesiser.getNumVoices(); ++i)
            if (synthesiser.getVoice (i)->isVoiceActive()) ++activeVoices;
        
        if (activeVoices == 0)
        {
            synthesiser.noteOn (1, droneNote, droneVelocity);
        }
    }

    // Process keyboard state for on-screen keyboard
    keyboardState.processNextMidiBuffer (midiMessages, 0, buffer.getNumSamples(), true);

    // Render audio from synth
    synthesiser.renderNextBlock (buffer, midiMessages, 0, buffer.getNumSamples());

    // Process loaded sample
    if (audioFileHandler.hasSampleLoaded())
    {
        audioFileHandler.setLooping (sampleLoop);
        if (isPlaying)
            audioFileHandler.process (buffer, *parameterTree.getRawParameterValue ("sampleGain"));
    }

    // Apply effects
    if (delayState.enabled || distortionState.enabled || chorusState.enabled)
    {
        effects.process (buffer, delayState, distortionState, 
                         {false, 0, 0, 0}, chorusState);
    }

    // Apply space convolution
    if (spaceEnabled && spaceMix > 0.0f)
    {
        if (currentSpace != SpaceType::None)
        {
            auto ir = SpaceIRGenerator::generate (currentSpace, getSampleRate(), 3.0f);
            convolution.loadIR (ir);
            convolution.setEnabled (true);
            convolution.setMix (spaceMix);
        }
        convolution.process (buffer);
    }

    // Apply limiter
    if (limiterEnabled)
    {
        limiter.process (buffer, -0.3f);
        limiterActive = true; // simplified
    }

    // Apply master volume
    buffer.applyGain (masterVolume);

    // Process keyboard state for on-screen keyboard
    keyboardState.processNextMidiBuffer (midiMessages, 0, buffer.getNumSamples(), true);

    // Copy output to visualizer ring buffer
    auto* leftChannel = buffer.getReadPointer (0);
    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        scopeBuffer[scopeWritePos.load (std::memory_order_relaxed)] = leftChannel[i];
        scopeWritePos.store ((scopeWritePos.load (std::memory_order_relaxed) + 1) % 512, std::memory_order_relaxed);
    }

    // Track overall peak level
    float maxPeak = 0.0f;
    for (int ch = 0; ch < getTotalNumOutputChannels(); ++ch)
    {
        auto* data = buffer.getReadPointer (ch);
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            float abs = std::fabsf (data[i]);
            if (abs > maxPeak) maxPeak = abs;
        }
    }
    peakLevel = std::fmaxf (peakLevel * 0.95f, maxPeak);
}

//==============================================================================
// Drag-and-Drop Support
//==============================================================================

bool VocAbysAudioProcessor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& file : files)
    {
        juce::File f (file);
        if (f.hasFileExtension (".wav") || f.hasFileExtension (".aiff") || 
            f.hasFileExtension (".aif") || f.hasFileExtension (".flac"))
            return true;
    }
    return false;
}

void VocAbysAudioProcessor::filesDropped (const juce::StringArray& files, int, int)
{
    for (const auto& file : files)
    {
        juce::File f (file);
        if (f.hasFileExtension (".wav") || f.hasFileExtension (".aiff") || 
            f.hasFileExtension (".aif") || f.hasFileExtension (".flac"))
        {
            if (audioFileHandler.loadFile (f))
            {
                sampleLoaded = true;
            }
        }
    }
}

//==============================================================================
// State Management
//==============================================================================

void VocAbysAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = parameterTree.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void VocAbysAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState (getXmlFromBinary (data, sizeInBytes));
    if (xmlState.get() != nullptr)
        parameterTree.replaceState (juce::ValueTree::fromXml (*xmlState));
}

void VocAbysAudioProcessor::resetToDefaults()
{
    parameterTree.state = parameterTree.copyState().createCopy();
    // Reset to default values would need to be implemented per parameter
}

//==============================================================================
// Standard AudioProcessor overrides
//==============================================================================

juce::AudioProcessorEditor* VocAbysAudioProcessor::createEditor()
{
    return new VocAbysAudioProcessorEditor (*this);
}

bool VocAbysAudioProcessor::hasEditor() const { return true; }

const juce::String VocAbysAudioProcessor::getName() const { return "VocAbys"; }
bool VocAbysAudioProcessor::acceptsMidi() const { return true; }
bool VocAbysAudioProcessor::producesMidi() const { return false; }
bool VocAbysAudioProcessor::isMidiEffect() const { return false; }
double VocAbysAudioProcessor::getTailLengthSeconds() const { return 5.0; }

int VocAbysAudioProcessor::getNumPrograms() { return 1; }
int VocAbysAudioProcessor::getCurrentProgram() { return 0; }
void VocAbysAudioProcessor::setCurrentProgram (int) {}
const juce::String VocAbysAudioProcessor::getProgramName (int) { return {}; }
void VocAbysAudioProcessor::changeProgramName (int, const juce::String&) {}

void VocAbysAudioProcessor::setPlaying (bool playing) { isPlaying = playing; }
bool VocAbysAudioProcessor::getPlaying() const { return isPlaying; }

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VocAbysAudioProcessor();
}