#pragma once

#include <juce_dsp/juce_dsp.h>
#include <array>
#include <vector>
#include <cmath>
#include <algorithm>

namespace OceanVoice {

enum class ReverbMode : int
{
    Room     = 0,
    Hall     = 1,
    Plate    = 2,
    DistVerb = 3,
    FLVerb   = 4,
    Filter   = 5,
    Reverse  = 6,
    Spring   = 7,
    Mod      = 8
};

class ShimmerReverb
{
public:
    static constexpr int kNumLines = 8;

    void prepare (const juce::dsp::ProcessSpec& spec)
    {
        sampleRate = spec.sampleRate;
        const double srScale = sampleRate / 44100.0;

        constexpr std::array<int, kNumLines> baseLengths = { 1187, 1361, 1559, 1777, 1993, 2237, 2473, 2749 };
        for (int i = 0; i < kNumLines; ++i)
        {
            int len = static_cast<int> (baseLengths[i] * srScale) + 32;
            fdnBuffers[i].assign (len, 0.0f);
            fdnDelays[i] = static_cast<float> (baseLengths[i] * srScale);
            writeIdx[i] = 0;
            dampState[i] = 0.0f;
            lfoPhases[i] = static_cast<float> (i) / static_cast<float> (kNumLines);
        }

        int maxPreBuf = static_cast<int> (0.30 * sampleRate) + 32;
        preDelayBuf[0].assign (maxPreBuf, 0.0f);
        preDelayBuf[1].assign (maxPreBuf, 0.0f);
        preDelayWrite = 0;

        shimmerBufSize = static_cast<int> (0.090 * sampleRate);
        shimmerBuf.assign (shimmerBufSize, 0.0f);
        shimmerWrite = 0;
        phasor = 0.0f;

        juce::dsp::ProcessSpec monoSpec { sampleRate, spec.maximumBlockSize, 1 };
        for (int ch = 0; ch < 2; ++ch)
        {
            toneFilter[ch].prepare (monoSpec);
            fxFilter[ch].prepare (monoSpec);
            acCoupleHpf[ch].prepare (monoSpec);
            auto hpCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass (sampleRate, 15.0f, 0.707f);
            *acCoupleHpf[ch].coefficients = *hpCoeffs;
        }
        reset();
    }

    void reset()
    {
        for (int i = 0; i < kNumLines; ++i)
        {
            std::fill (fdnBuffers[i].begin(), fdnBuffers[i].end(), 0.0f);
            dampState[i] = 0.0f;
        }
        std::fill (preDelayBuf[0].begin(), preDelayBuf[0].end(), 0.0f);
        std::fill (preDelayBuf[1].begin(), preDelayBuf[1].end(), 0.0f);
        std::fill (shimmerBuf.begin(), shimmerBuf.end(), 0.0f);
        for (int ch = 0; ch < 2; ++ch)
        {
            toneFilter[ch].reset();
            fxFilter[ch].reset();
            acCoupleHpf[ch].reset();
        }
    }

    void setParameters (ReverbMode newMode, float preDelayMs, float decay01, float shimmer01,
                        float tone01, bool highPassMode, float mix01, bool freezeActive,
                        float subP1 = 0.5f, float subP2 = 0.5f)
    {
        mode = newMode;
        preDelaySamples = static_cast<int> (juce::jlimit (0.0f, 250.0f, preDelayMs) * 0.001f * sampleRate);
        p1 = juce::jlimit (0.0f, 1.0f, subP1);
        p2 = juce::jlimit (0.0f, 1.0f, subP2);

        float maxFb = (mode == ReverbMode::Room || mode == ReverbMode::Spring) ? 0.86f : 0.968f;
        feedback = freezeActive ? 1.0f : juce::jmap (juce::jlimit (0.0f, 1.0f, decay01), 0.0f, 1.0f, 0.42f, maxFb);
        shimmerAmt = juce::jlimit (0.0f, 1.0f, shimmer01) * 0.48f;
        wetMix = juce::jlimit (0.0f, 1.0f, mix01);
        isFrozen = freezeActive;

        for (int ch = 0; ch < 2; ++ch)
        {
            toneFilter[ch].setType (highPassMode ? juce::dsp::StateVariableTPTFilterType::highpass
                                                 : juce::dsp::StateVariableTPTFilterType::lowpass);
            float cutoff = highPassMode ? juce::jmap (tone01, 20.0f, 1200.0f)
                                        : juce::jmap (tone01, 900.0f, 16000.0f);
            toneFilter[ch].setCutoffFrequency (cutoff);
        }
    }

    void process (juce::AudioBuffer<float>& buffer)
    {
        const int numSamples = buffer.getNumSamples();
        const int numChannels = std::min (2, buffer.getNumChannels());
        const int pdSize = static_cast<int> (preDelayBuf[0].size());
        const float srScale = static_cast<float> (sampleRate / 44100.0);

        const float dryGain = std::cos (wetMix * juce::MathConstants<float>::halfPi);
        const float wetGain = std::sin (wetMix * juce::MathConstants<float>::halfPi);

        constexpr std::array<int, 6> erOffsets = { 310, 540, 815, 1120, 1480, 1860 };
        constexpr std::array<float, 6> erGains = { 0.42f, 0.35f, 0.28f, 0.22f, 0.16f, 0.12f };

        const float modDepth = (mode == ReverbMode::Mod || mode == ReverbMode::FLVerb)
                               ? juce::jmap (p2, 3.0f, 7.0f) * srScale
                               : 5.0f * srScale;
        const float modRate = (mode == ReverbMode::Mod || mode == ReverbMode::FLVerb)
                              ? juce::jmap (p1, 0.15f, 1.8f)
                              : 0.28f;

        for (int n = 0; n < numSamples; ++n)
        {
            float dryL = buffer.getSample (0, n);
            float dryR = (numChannels > 1) ? buffer.getSample (1, n) : dryL;

            preDelayBuf[0][preDelayWrite] = isFrozen ? 0.0f : dryL;
            preDelayBuf[1][preDelayWrite] = isFrozen ? 0.0f : dryR;

            int pdRead = (preDelayWrite - preDelaySamples + pdSize) % pdSize;
            float inL = preDelayBuf[0][pdRead];
            float inR = preDelayBuf[1][pdRead];

            float erL = 0.0f, erR = 0.0f;
            for (int t = 0; t < 6; ++t)
            {
                int tapDist = preDelaySamples + static_cast<int> (erOffsets[t] * srScale);
                int idx = (preDelayWrite - tapDist + pdSize) % pdSize;
                if (t % 2 == 0) erL += preDelayBuf[0][idx] * erGains[t];
                else            erR += preDelayBuf[1][idx] * erGains[t];
            }
            preDelayWrite = (preDelayWrite + 1) % pdSize;

            std::array<float, kNumLines> taps {};
            for (int i = 0; i < kNumLines; ++i)
            {
                lfoPhases[i] += (modRate * (1.0f + 0.07f * i)) / static_cast<float> (sampleRate);
                if (lfoPhases[i] >= 1.0f) lfoPhases[i] -= 1.0f;

                float modOffset = modDepth * std::sin (juce::MathConstants<float>::twoPi * lfoPhases[i]);
                float readDelay = fdnDelays[i] + modOffset;

                int sz = static_cast<int> (fdnBuffers[i].size());
                float rPos = static_cast<float> (writeIdx[i]) - readDelay;
                while (rPos < 0.0f) rPos += static_cast<float> (sz);
                int i0 = static_cast<int> (rPos) % sz;
                int i1 = (i0 + 1) % sz;
                float frac = rPos - std::floor (rPos);
                float rawTap = fdnBuffers[i][i0] * (1.0f - frac) + fdnBuffers[i][i1] * frac;

                dampState[i] = 0.74f * rawTap + 0.26f * dampState[i];
                taps[i] = isFrozen ? rawTap : dampState[i];
            }

            float tankMono = 0.25f * (taps[0] + taps[2] + taps[4] + taps[6]);
            float shimmerSig = (shimmerAmt > 0.001f) ? processDevinShimmer (tankMono) : 0.0f;

            hadamard8 (taps);

            float distDrive = (mode == ReverbMode::DistVerb) ? juce::jmap (p1, 2.0f, 9.0f) : 1.0f;
            for (int i = 0; i < kNumLines; ++i)
            {
                float stereoIn = (i % 2 == 0) ? (inL + erL * 0.45f) : (inR + erR * 0.45f);
                float shimmerInject = isFrozen ? 0.0f : (shimmerSig * shimmerAmt);
                float nextVal = (stereoIn * 0.32f) + (taps[i] * feedback) + shimmerInject;

                if (mode == ReverbMode::DistVerb)
                    nextVal = std::tanh (nextVal * distDrive) * 0.65f;
                else
                    nextVal = std::tanh (nextVal);

                fdnBuffers[i][writeIdx[i]] = nextVal;
                writeIdx[i] = (writeIdx[i] + 1) % static_cast<int> (fdnBuffers[i].size());
            }

            float wetL = 0.34f * (taps[0] + taps[2] - taps[4] + taps[6]) + erL * 0.35f;
            float wetR = 0.34f * (taps[1] - taps[3] + taps[5] + taps[7]) + erR * 0.35f;

            if (mode == ReverbMode::Filter)
            {
                float sweep = 350.0f + 2400.0f * (0.5f + 0.5f * std::sin (juce::MathConstants<float>::twoPi * lfoPhases[0]));
                fxFilter[0].setType (juce::dsp::StateVariableTPTFilterType::bandpass);
                fxFilter[1].setType (juce::dsp::StateVariableTPTFilterType::bandpass);
                fxFilter[0].setCutoffFrequency (sweep);
                fxFilter[1].setCutoffFrequency (sweep);
                fxFilter[0].setResonance (juce::jmap (p2, 1.0f, 5.0f));
                fxFilter[1].setResonance (juce::jmap (p2, 1.0f, 5.0f));
                wetL = 0.4f * wetL + 1.2f * fxFilter[0].processSample (0, wetL);
                wetR = 0.4f * wetR + 1.2f * fxFilter[1].processSample (1, wetR);
            }

            wetL = toneFilter[0].processSample (0, wetL);
            wetR = toneFilter[1].processSample (1, wetR);

            wetL = acCoupleHpf[0].processSample (wetL);
            wetR = acCoupleHpf[1].processSample (wetR);
            wetL = wetL - 0.035f * (wetL * wetL * wetL);
            wetR = wetR - 0.035f * (wetR * wetR * wetR);

            buffer.setSample (0, n, dryL * dryGain + wetL * wetGain);
            if (numChannels > 1)
                buffer.setSample (1, n, dryR * dryGain + wetR * wetGain);
        }
    }

private:
    float processDevinShimmer (float input)
    {
        shimmerBuf[shimmerWrite] = input;
        const float fSize = static_cast<float> (shimmerBufSize);
        phasor += 1.0f / fSize;
        if (phasor >= 1.0f) phasor -= 1.0f;

        auto readWindowedTap = [&] (float ph, float speedRatio) {
            float delay = (1.0f - ph) * (fSize - 4.0f);
            float pos = static_cast<float> (shimmerWrite) - delay;
            while (pos < 0.0f) pos += fSize;
            int idx0 = static_cast<int> (pos) % shimmerBufSize;
            int idx1 = (idx0 + 1) % shimmerBufSize;
            float frac = pos - std::floor (pos);
            float sample = shimmerBuf[idx0] * (1.0f - frac) + shimmerBuf[idx1] * frac;
            float win = 0.5f * (1.0f - std::cos (juce::MathConstants<float>::twoPi * ph));
            return sample * win;
        };

        // +12st Octave (speedRatio = 2.0)
        float phOctA = phasor;
        float phOctB = std::fmod (phasor + 0.5f, 1.0f);
        float octaveUp = readWindowedTap (phOctA, 2.0f) + readWindowedTap (phOctB, 2.0f);

        // +7st Fifth (speedRatio = 1.4983)
        float phFifthA = std::fmod (phasor * 0.4983f, 1.0f);
        float phFifthB = std::fmod (phFifthA + 0.5f, 1.0f);
        float fifthUp = readWindowedTap (phFifthA, 1.4983f) + readWindowedTap (phFifthB, 1.4983f);

        // Micro-detune: slightly detuned octave (~+12.5st) for thickness
        float microDetuneRatio = 2.0f * std::pow (2.0f, 0.5f / 12.0f); // +12.5 semitones
        float phMicroA = std::fmod (phasor * (1.0f / microDetuneRatio), 1.0f);
        float phMicroB = std::fmod (phMicroA + 0.5f, 1.0f);
        float microDetune = readWindowedTap (phMicroA, microDetuneRatio) + readWindowedTap (phMicroB, microDetuneRatio);

        shimmerWrite = (shimmerWrite + 1) % shimmerBufSize;
        return 0.65f * octaveUp + 0.25f * fifthUp + 0.10f * microDetune;
    }

    static void hadamard8 (std::array<float, kNumLines>& x)
{
    constexpr float norm = 0.35355339f;
    
    // Stage 1: step=1, process pairs (0,1), (2,3), (4,5), (6,7)
    {
        float a0 = x[0], b0 = x[1]; x[0] = a0 + b0; x[1] = a0 - b0;
        float a2 = x[2], b2 = x[3]; x[2] = a2 + b2; x[3] = a2 - b2;
        float a4 = x[4], b4 = x[5]; x[4] = a4 + b4; x[5] = a4 - b4;
        float a6 = x[6], b6 = x[7]; x[6] = a6 + b6; x[7] = a6 - b6;
    }
    
    // Stage 2: step=2, process pairs (0,2), (1,3), (4,6), (5,7)
    {
        float a0 = x[0], b2 = x[2]; x[0] = a0 + b2; x[2] = a0 - b2;
        float a1 = x[1], b3 = x[3]; x[1] = a1 + b3; x[3] = a1 - b3;
        float a4 = x[4], b6 = x[6]; x[4] = a4 + b6; x[6] = a4 - b6;
        float a5 = x[5], b7 = x[7]; x[5] = a5 + b7; x[7] = a5 - b7;
    }
    
    // Stage 3: step=4, process pairs (0,4), (1,5), (2,6), (3,7)
    {
        float a0 = x[0], b4 = x[4]; x[0] = a0 + b4; x[4] = a0 - b4;
        float a1 = x[1], b5 = x[5]; x[1] = a1 + b5; x[5] = a1 - b5;
        float a2 = x[2], b6 = x[6]; x[2] = a2 + b6; x[6] = a2 - b6;
        float a3 = x[3], b7 = x[7]; x[3] = a3 + b7; x[7] = a3 - b7;
    }
    
    for (auto& v : x) v *= norm;
}

    double sampleRate = 44100.0;
    ReverbMode mode = ReverbMode::Hall;
    int preDelaySamples = 2000;
    float feedback = 0.84f, shimmerAmt = 0.25f, wetMix = 0.4f, p1 = 0.5f, p2 = 0.5f;
    bool isFrozen = false;
    std::array<std::vector<float>, kNumLines> fdnBuffers;
    std::array<float, kNumLines> fdnDelays {}, dampState {}, lfoPhases {};
    std::array<int, kNumLines> writeIdx {};
    std::vector<float> preDelayBuf[2];
    int preDelayWrite = 0;
    std::vector<float> shimmerBuf;
    int shimmerBufSize = 4096, shimmerWrite = 0;
    float phasor = 0.0f;
    juce::dsp::StateVariableTPTFilter<float> toneFilter[2];
    juce::dsp::StateVariableTPTFilter<float> fxFilter[2];
    juce::dsp::IIR::Filter<float> acCoupleHpf[2];
};

} // namespace OceanVoice
