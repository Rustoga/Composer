#pragma once

#include <juce_dsp/juce_dsp.h>
#include <array>
#include <algorithm>
#include <cmath>

namespace OceanVoice {

enum class BlockID : int
{
    DelayA = 0,
    DelayB = 1,
    Reverb = 2,
    Looper = 3
};

class RoutingMatrix
{
public:
    void prepare (const juce::dsp::ProcessSpec& spec)
    {
        sampleRate = spec.sampleRate;
        dryCopy.setSize (2, static_cast<int> (spec.maximumBlockSize));
        parallelScratch.setSize (2, static_cast<int> (spec.maximumBlockSize));
        duckerEnv = 0.0f;
        currentGainReductionDb = 0.0f;
    }

    void setOrder (BlockID slot0, BlockID slot1, BlockID slot2, BlockID slot3)
    {
        chainOrder = { slot0, slot1, slot2, slot3 };
    }

    void setParallelDelays (bool isParallel) { parallelDelays = isParallel; }

    void setVocalDucker (float amount01, float releaseMs)
    {
        duckAmount = juce::jlimit (0.0f, 1.0f, amount01);
        duckReleaseMs = juce::jlimit (20.0f, 1000.0f, releaseMs);
    }

    float getGainReductionDb() const noexcept { return currentGainReductionDb; }

    template <typename DelayAFn, typename DelayBFn, typename ReverbFn, typename LooperFn>
    void process (juce::AudioBuffer<float>& buffer,
                  DelayAFn&& runDelayA,
                  DelayBFn&& runDelayB,
                  ReverbFn&& runReverb,
                  LooperFn&& runLooper)
    {
        const int numChannels = std::min (2, buffer.getNumChannels());
        const int numSamples = buffer.getNumSamples();

        // Save dry (pre-FX) copy for ducking sidechain and master mix blend
        for (int ch = 0; ch < numChannels; ++ch)
            dryCopy.copyFrom (ch, 0, buffer, ch, 0, numSamples);

        auto executeBlock = [&] (BlockID id, juce::AudioBuffer<float>& target) {
            switch (id)
            {
                case BlockID::DelayA: runDelayA (target); break;
                case BlockID::DelayB: runDelayB (target); break;
                case BlockID::Reverb: runReverb (target); break;
                case BlockID::Looper: runLooper (target); break;
            }
        };

        bool handledParallel = false;
        for (int slot = 0; slot < 4; ++slot)
        {
            BlockID current = chainOrder[slot];

            if (parallelDelays && !handledParallel &&
                (current == BlockID::DelayA || current == BlockID::DelayB))
            {
                // Parallel: run both delays on the same input, sum with equal-power
                for (int ch = 0; ch < numChannels; ++ch)
                    parallelScratch.copyFrom (ch, 0, buffer, ch, 0, numSamples);
                runDelayA (buffer);
                runDelayB (parallelScratch);

                for (int ch = 0; ch < numChannels; ++ch)
                    buffer.addFrom (ch, 0, parallelScratch, ch, 0, numSamples, 0.707f);
                handledParallel = true;
            }
            else if (parallelDelays && handledParallel &&
                     (current == BlockID::DelayA || current == BlockID::DelayB))
            {
                continue; // Skip second delay in parallel mode
            }
            else
            {
                executeBlock (current, buffer);
            }
        }

        // Sidechain ducking: duck wet when dry input is active
        if (duckAmount > 0.001f)
        {
            const float attCoeff = std::exp (-1.0f / (0.005f * static_cast<float> (sampleRate)));
            const float relCoeff = std::exp (-1.0f / (duckReleaseMs * 0.001f * static_cast<float> (sampleRate)));
            const float thresh = 0.03f;
            const float maxDuck = juce::jmap (duckAmount, 0.0f, 1.0f, 1.0f, 0.12f);

            float minGain = 1.0f;
            for (int n = 0; n < numSamples; ++n)
            {
                float key = 0.0f;
                for (int ch = 0; ch < numChannels; ++ch)
                    key = std::max (key, std::abs (dryCopy.getSample (ch, n)));

                float coeff = (key > duckerEnv) ? attCoeff : relCoeff;
                duckerEnv = coeff * duckerEnv + (1.0f - coeff) * key;

                float wetGain = 1.0f;
                if (duckerEnv > thresh)
                {
                    float over = juce::jlimit (0.0f, 1.0f, (duckerEnv - thresh) * 4.0f);
                    wetGain = juce::jmap (over, 0.0f, 1.0f, 1.0f, maxDuck);
                }
                minGain = std::min (minGain, wetGain);

                for (int ch = 0; ch < numChannels; ++ch)
                {
                    float dry = dryCopy.getSample (ch, n);
                    float wet = buffer.getSample (ch, n) - dry;
                    buffer.setSample (ch, n, dry + (wet * wetGain));
                }
            }
            currentGainReductionDb = juce::Decibels::gainToDecibels (minGain);
        }
        else
        {
            currentGainReductionDb = 0.0f;
        }
    }

private:
    double sampleRate = 44100.0;
    std::array<BlockID, 4> chainOrder { BlockID::DelayA, BlockID::DelayB, BlockID::Reverb, BlockID::Looper };
    bool parallelDelays = false;
    float duckAmount = 0.0f;
    float duckReleaseMs = 220.0f;
    float duckerEnv = 0.0f;
    float currentGainReductionDb = 0.0f;

    juce::AudioBuffer<float> dryCopy;
    juce::AudioBuffer<float> parallelScratch;
};

} // namespace OceanVoice
