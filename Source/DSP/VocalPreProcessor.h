#pragma once

#include <juce_dsp/juce_dsp.h>
#include <cmath>
#include <algorithm>

namespace OceanVoice {

class VocalPreProcessor
{
public:
    void prepare (const juce::dsp::ProcessSpec& spec)
    {
        sampleRate = spec.sampleRate;

        juce::dsp::ProcessSpec monoSpec { spec.sampleRate, spec.maximumBlockSize, 1 };
        for (int ch = 0; ch < 2; ++ch)
        {
            hpf[ch].prepare (monoSpec);
            deEssBand[ch].prepare (monoSpec);
            deEssBand[ch].setType (juce::dsp::StateVariableTPTFilterType::bandpass);
            deEssBand[ch].setCutoffFrequency (6800.0f);
            deEssBand[ch].setResonance (2.2f);
        }
        reset();
    }

    void reset()
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            hpf[ch].reset();
            deEssBand[ch].reset();
            compEnv[ch] = 0.0f;
            deEssEnv[ch] = 0.0f;
        }
    }

    void setParameters (float hpfFreqHz, float compAmount01, float deEssAmount01)
    {
        hpfFreq = juce::jlimit (20.0f, 250.0f, hpfFreqHz);
        compAmt = juce::jlimit (0.0f, 1.0f, compAmount01);
        deEssAmt = juce::jlimit (0.0f, 1.0f, deEssAmount01);

        auto coeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass (sampleRate, hpfFreq, 0.707f);
        for (int ch = 0; ch < 2; ++ch)
            *hpf[ch].coefficients = *coeffs;
    }

    void process (juce::AudioBuffer<float>& buffer)
    {
        const int numChannels = std::min (2, buffer.getNumChannels());
        const int numSamples = buffer.getNumSamples();

        const float compAttack  = std::exp (-1.0f / (0.012f * static_cast<float> (sampleRate)));
        const float compRelease = std::exp (-1.0f / (0.140f * static_cast<float> (sampleRate)));
        const float deEssAtt    = std::exp (-1.0f / (0.002f * static_cast<float> (sampleRate)));
        const float deEssRel    = std::exp (-1.0f / (0.045f * static_cast<float> (sampleRate)));

        const float compThresh = juce::jmap (compAmt, 0.0f, 1.0f, 1.0f, 0.12f);
        const float ratio      = juce::jmap (compAmt, 0.0f, 1.0f, 1.0f, 4.0f);
        const float makeupGain = 1.0f + (compAmt * 0.65f);
        const float deEssThresh = juce::jmap (deEssAmt, 0.0f, 1.0f, 1.0f, 0.04f);

        for (int ch = 0; ch < numChannels; ++ch)
        {
            float* data = buffer.getWritePointer (ch);
            for (int i = 0; i < numSamples; ++i)
            {
                float x = hpf[ch].processSample (data[i]);

                float absX = std::abs (x);
                float coeff = (absX > compEnv[ch]) ? compAttack : compRelease;
                compEnv[ch] = coeff * compEnv[ch] + (1.0f - coeff) * absX;

                float compGain = 1.0f;
                if (compEnv[ch] > compThresh && compAmt > 0.001f)
                {
                    float over = compEnv[ch] / compThresh;
                    compGain = std::pow (over, (1.0f / ratio) - 1.0f);
                }
                x *= compGain * makeupGain;

                float sibilance = deEssBand[ch].processSample (ch, x);
                float absSib = std::abs (sibilance);
                float dCoeff = (absSib > deEssEnv[ch]) ? deEssAtt : deEssRel;
                deEssEnv[ch] = dCoeff * deEssEnv[ch] + (1.0f - dCoeff) * absSib;

                if (deEssEnv[ch] > deEssThresh && deEssAmt > 0.001f)
                {
                    float reduction = juce::jlimit (0.25f, 1.0f, deEssThresh / (deEssEnv[ch] + 1e-6f));
                    x -= sibilance * (1.0f - reduction);
                }

                data[i] = x;
            }
        }
    }

private:
    double sampleRate = 44100.0;
    float hpfFreq = 90.0f, compAmt = 0.35f, deEssAmt = 0.4f;
    juce::dsp::IIR::Filter<float> hpf[2];
    juce::dsp::StateVariableTPTFilter<float> deEssBand[2];
    float compEnv[2] { 0.0f, 0.0f };
    float deEssEnv[2] { 0.0f, 0.0f };
};

} // namespace OceanVoice
