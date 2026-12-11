#pragma once

#include <juce_dsp/juce_dsp.h>
#include <vector>
#include <array>
#include <cmath>
#include <algorithm>
#include <random>
#include "EnvelopeFollower.h"

namespace OceanVoice {

// Envelope Granular Engine (Reformer Pro-style)
// Uses vocal envelope to drive granular texture synthesis
class EnvelopeGranularEngine
{
public:
    enum class TextureType : int
    {
        Chains      = 0,  // Metallic chains rattling
        Paper       = 1,  // Crumpling paper
        Fire        = 2,  // Crackling fire
        Water       = 3,  // Water droplets/bubbles
        Vinyl       = 4,  // Vinyl crackle
        Static      = 5,  // Radio static
        Wind        = 6,  // Wind noise
        Custom      = 7   // User-loaded (placeholder)
    };

    struct Grain
    {
        int readPos = 0;
        int length = 0;
        float amplitude = 0.0f;
        float pan = 0.5f;
        bool active = false;
        int channel = 0;
    };

    void prepare (const juce::dsp::ProcessSpec& spec)
    {
        sampleRate = spec.sampleRate;
        maxGrains = 64;

        // Pre-generate texture buffers for each type
        generateTextures();

        // Grain pool
        grains.resize (maxGrains);
        for (auto& g : grains) g.active = false;

        // Envelope follower
        envFollowerL.prepare (sampleRate, 1.0f, 50.0f);
        envFollowerR.prepare (sampleRate, 1.0f, 50.0f);

        // Smoothing
        envSmoothL = 0.0f;
        envSmoothR = 0.0f;
        grainRate = 0.0f;
        grainRateTarget = 0.0f;

        // Parameters
        textureType = TextureType::Chains;
        density = 0.5f;
        grainSize = 0.1f; // 0.01 - 0.5 seconds
        pitchShift = 1.0f;
        spread = 0.5f;
        mix = 0.3f;

        // Random
        rng.seed (std::random_device{}());
        reset();
    }

    void reset()
    {
        for (auto& g : grains) g.active = false;
        envFollowerL.reset();
        envFollowerR.reset();
        envSmoothL = 0.0f;
        envSmoothR = 0.0f;
        grainRate = 0.0f;
        grainRateTarget = 0.0f;
    }

    void setParameters (TextureType type, float density01, float grainSize01, float pitchShift01,
                        float spread01, float mix01, float sensitivity)
    {
        textureType = type;
        density = juce::jlimit (0.0f, 1.0f, density01);
        grainSize = juce::jlimit (0.01f, 0.5f, grainSize01);
        pitchShift = juce::jlimit (0.25f, 4.0f, pitchShift01);
        spread = juce::jlimit (0.0f, 1.0f, spread01);
        mix = juce::jlimit (0.0f, 1.0f, mix01);

        // Update envelope follower sensitivity
        const float attackMs = juce::jmap (sensitivity, 0.01f, 1.0f, 20.0f, 1.0f);
        const float releaseMs = juce::jmap (sensitivity, 0.01f, 1.0f, 200.0f, 20.0f);
        envFollowerL.setAttackRelease (attackMs, releaseMs);
        envFollowerR.setAttackRelease (attackMs, releaseMs);
    }

    void process (juce::AudioBuffer<float>& buffer, const juce::AudioBuffer<float>& sidechain)
    {
        const int numChannels = std::min (2, buffer.getNumChannels());
        const int numSamples = buffer.getNumSamples();

        // Get texture buffer for current type
        const auto& texL = textureBuffersL[static_cast<int> (textureType)];
        const auto& texR = textureBuffersR[static_cast<int> (textureType)];
        const int texLen = textureLengths[static_cast<int> (textureType)];

        for (int n = 0; n < numSamples; ++n)
        {
            // 1. Extract envelope from sidechain (vocal input)
            float envL = 0.0f, envR = 0.0f;
            if (sidechain.getNumChannels() > 0)
            {
                envL = envFollowerL.processSample (std::abs (sidechain.getSample (0, n)));
                envR = (sidechain.getNumChannels() > 1) ?
                    envFollowerR.processSample (std::abs (sidechain.getSample (1, n))) : envL;
            }

            // 2. Smooth envelope for grain rate modulation
            envSmoothL = 0.99f * envSmoothL + 0.01f * envL;
            envSmoothR = 0.99f * envSmoothR + 0.01f * envR;
            const float avgEnv = (envSmoothL + envSmoothR) * 0.5f;

            // 3. Update grain rate target based on envelope
            grainRateTarget = juce::jmap (avgEnv * density, 0.0f, 1.0f, 0.0f, 200.0f); // grains/sec
            grainRate = 0.995f * grainRate + 0.005f * grainRateTarget;

            // 4. Spawn new grains based on rate
            const float grainsThisSample = grainRate / sampleRate;
            static float grainAccumulator = 0.0f;
            grainAccumulator += grainsThisSample;
            while (grainAccumulator >= 1.0f)
            {
                spawnGrain (texLen);
                grainAccumulator -= 1.0f;
            }

            // 5. Process active grains
            float grainOutL = 0.0f, grainOutR = 0.0f;

            for (auto& g : grains)
            {
                if (!g.active) continue;

                // Read from texture with pitch shifting
                const float readPosF = g.readPos;
                const int readPos0 = static_cast<int> (readPosF) % texLen;
                const int readPos1 = (readPos0 + 1) % texLen;
                const float frac = readPosF - std::floor (readPosF);

                float sampleL = texL[readPos0] * (1.0f - frac) + texL[readPos1] * frac;
                float sampleR = texR[readPos0] * (1.0f - frac) + texR[readPos1] * frac;

                // Apply grain envelope (Hann window)
                const float grainProgress = (float) g.readPos / (float) g.length;
                const float env = 0.5f * (1.0f - std::cos (2.0f * juce::MathConstants<float>::pi * grainProgress));

                sampleL *= env * g.amplitude;
                sampleR *= env * g.amplitude;

                // Pan
                const float panL = std::cos (g.pan * juce::MathConstants<float>::halfPi);
                const float panR = std::sin (g.pan * juce::MathConstants<float>::halfPi);

                grainOutL += sampleL * panL;
                grainOutR += sampleR * panR;

                // Advance grain position
                g.readPos += pitchShift;
                if (g.readPos >= g.length)
                {
                    g.active = false;
                }
            }

            // 6. Mix with dry
            for (int ch = 0; ch < numChannels; ++ch)
            {
                float dry = buffer.getSample (ch, n);
                float wet = (ch == 0) ? grainOutL : grainOutR;
                buffer.setSample (ch, n, dry * (1.0f - mix) + wet * mix);
            }
        }
    }

private:
    void generateTextures()
    {
        // Generate procedural textures for each type
        // In a real implementation, these would be loaded from samples

        const int maxTexLen = static_cast<int> (5.0 * sampleRate); // 5 seconds max

        for (int t = 0; t < 8; ++t)
        {
            const TextureType type = static_cast<TextureType> (t);
            int len = 0;

            switch (type)
            {
                case TextureType::Chains:      len = generateChains (maxTexLen); break;
                case TextureType::Paper:       len = generatePaper (maxTexLen); break;
                case TextureType::Fire:        len = generateFire (maxTexLen); break;
                case TextureType::Water:       len = generateWater (maxTexLen); break;
                case TextureType::Vinyl:       len = generateVinyl (maxTexLen); break;
                case TextureType::Static:      len = generateStatic (maxTexLen); break;
                case TextureType::Wind:        len = generateWind (maxTexLen); break;
                case TextureType::Custom:      len = generateChains (maxTexLen); break; // fallback
            }

            textureLengths[t] = len;
            textureBuffersL[t].resize (len);
            textureBuffersR[t].resize (len);

            // Normalize
            float maxVal = 0.0f;
            for (int i = 0; i < len; ++i)
                maxVal = std::max (maxVal, std::abs (textureBuffersL[t][i]));
            if (maxVal > 0.0f)
            {
                const float scale = 0.8f / maxVal;
                for (int i = 0; i < len; ++i)
                {
                    textureBuffersL[t][i] *= scale;
                    textureBuffersR[t][i] *= scale;
                }
            }
        }
    }

    int generateChains (int maxLen)
    {
        // Metallic chain rattles - short transient bursts
        std::uniform_real_distribution<float> dist (-1.0f, 1.0f);
        std::vector<float>& bufL = textureBuffersL[0];
        std::vector<float>& bufR = textureBuffersR[0];
        bufL.resize (maxLen);
        bufR.resize (maxLen);
        std::fill (bufL.begin(), bufL.end(), 0.0f);
        std::fill (bufR.begin(), bufR.end(), 0.0f);

        int pos = 0;
        const int numEvents = 200;
        for (int e = 0; e < numEvents && pos < maxLen - 1000; ++e)
        {
            pos += rng() % 2000 + 500;
            if (pos >= maxLen - 1000) break;

            const int eventLen = rng() % 500 + 200;
            for (int i = 0; i < eventLen && pos + i < maxLen; ++i)
            {
                const float t = (float) i / eventLen;
                const float env = std::exp (-t * 15.0f);
                const float metallic = std::sin (t * 500.0f + t * t * 50.0f);
                bufL[pos + i] = metallic * env * dist (rng) * 0.5f;
                bufR[pos + i] = metallic * env * dist (rng) * 0.5f;
            }
        }
        return maxLen;
    }

    int generatePaper (int maxLen)
    {
        // Paper crumpling - broadband noise with slow amplitude modulation
        std::uniform_real_distribution<float> dist (-1.0f, 1.0f);
        std::vector<float>& bufL = textureBuffersL[1];
        std::vector<float>& bufR = textureBuffersR[1];
        bufL.resize (maxLen);
        bufR.resize (maxLen);

        float modPhase = 0.0f;
        for (int i = 0; i < maxLen; ++i)
        {
            modPhase += 0.0001f;
            const float mod = 0.3f + 0.7f * (0.5f + 0.5f * std::sin (modPhase));
            bufL[i] = dist (rng) * mod * 0.1f;
            bufR[i] = dist (rng) * mod * 0.1f;
        }
        return maxLen;
    }

    int generateFire (int maxLen)
    {
        // Fire crackle - impulsive transients with low-frequency rumble
        std::uniform_real_distribution<float> dist (-1.0f, 1.0f);
        std::vector<float>& bufL = textureBuffersL[2];
        std::vector<float>& bufR = textureBuffersR[2];
        bufL.resize (maxLen);
        bufR.resize (maxLen);
        std::fill (bufL.begin(), bufL.end(), 0.0f);
        std::fill (bufR.begin(), bufR.end(), 0.0f);

        // Base rumble
        float lfo = 0.0f;
        for (int i = 0; i < maxLen; ++i)
        {
            lfo += 0.00005f;
            bufL[i] = dist (rng) * 0.02f + std::sin (lfo) * 0.01f;
            bufR[i] = dist (rng) * 0.02f + std::sin (lfo * 1.3f) * 0.01f;
        }

        // Crackle transients
        int pos = 0;
        for (int e = 0; e < 150 && pos < maxLen - 500; ++e)
        {
            pos += rng() % 3000 + 1000;
            if (pos >= maxLen - 500) break;

            const int eventLen = rng() % 300 + 100;
            for (int i = 0; i < eventLen && pos + i < maxLen; ++i)
            {
                const float t = (float) i / eventLen;
                const float env = std::exp (-t * 30.0f);
                bufL[pos + i] += dist (rng) * env * 0.3f;
                bufR[pos + i] += dist (rng) * env * 0.3f;
            }
        }
        return maxLen;
    }

    int generateWater (int maxLen)
    {
        // Water droplets - resonant clicks with pitch variation
        std::uniform_real_distribution<float> dist (-1.0f, 1.0f);
        std::vector<float>& bufL = textureBuffersL[3];
        std::vector<float>& bufR = textureBuffersR[3];
        bufL.resize (maxLen);
        bufR.resize (maxLen);
        std::fill (bufL.begin(), bufL.end(), 0.0f);
        std::fill (bufR.begin(), bufR.end(), 0.0f);

        int pos = 0;
        for (int e = 0; e < 100 && pos < maxLen - 1000; ++e)
        {
            pos += rng() % 4000 + 2000;
            if (pos >= maxLen - 1000) break;

            const float freq = 2000.0f + rng() % 3000;
            const int eventLen = rng() % 800 + 300;
            for (int i = 0; i < eventLen && pos + i < maxLen; ++i)
            {
                const float t = (float) i / eventLen;
                const float env = std::exp (-t * 10.0f);
                const float osc = std::sin (2.0f * juce::MathConstants<float>::pi * freq * t / sampleRate);
                bufL[pos + i] = osc * env * 0.4f;
                bufR[pos + i] = osc * env * 0.4f;
            }
        }
        return maxLen;
    }

    int generateVinyl (int maxLen)
    {
        // Vinyl crackle - periodic clicks with low-frequency wow
        std::uniform_real_distribution<float> dist (-1.0f, 1.0f);
        std::vector<float>& bufL = textureBuffersL[4];
        std::vector<float>& bufR = textureBuffersR[4];
        bufL.resize (maxLen);
        bufR.resize (maxLen);
        std::fill (bufL.begin(), bufL.end(), 0.0f);
        std::fill (bufR.begin(), bufR.end(), 0.0f);

        // Base noise
        for (int i = 0; i < maxLen; ++i)
        {
            bufL[i] = dist (rng) * 0.005f;
            bufR[i] = dist (rng) * 0.005f;
        }

        // Periodic clicks (33 RPM = 0.55 Hz)
        float phase = 0.0f;
        const float phaseInc = 2.0f * juce::MathConstants<float>::pi * 0.55f / sampleRate;
        for (int i = 0; i < maxLen; ++i)
        {
            phase += phaseInc;
            if (phase >= 2.0f * juce::MathConstants<float>::pi) phase -= 2.0f * juce::MathConstants<float>::pi;
            if (std::sin (phase) > 0.95f) // Click at peak
            {
                for (int j = 0; j < 50 && i + j < maxLen; ++j)
                {
                    const float env = std::exp (-j * 0.3f);
                    bufL[i + j] += dist (rng) * env * 0.5f;
                    bufR[i + j] += dist (rng) * env * 0.5f;
                }
            }
        }
        return maxLen;
    }

    int generateStatic (int maxLen)
    {
        // Radio static - broadband noise with AM modulation
        std::uniform_real_distribution<float> dist (-1.0f, 1.0f);
        std::vector<float>& bufL = textureBuffersL[5];
        std::vector<float>& bufR = textureBuffersR[5];
        bufL.resize (maxLen);
        bufR.resize (maxLen);

        float modPhase = 0.0f;
        for (int i = 0; i < maxLen; ++i)
        {
            modPhase += 0.001f;
            const float mod = 0.5f + 0.5f * std::sin (modPhase);
            bufL[i] = dist (rng) * mod * 0.1f;
            bufR[i] = dist (rng) * mod * 0.1f;
        }
        return maxLen;
    }

    int generateWind (int maxLen)
    {
        // Wind - filtered noise with slow spectral modulation
        std::uniform_real_distribution<float> dist (-1.0f, 1.0f);
        std::vector<float>& bufL = textureBuffersL[6];
        std::vector<float>& bufR = textureBuffersR[6];
        bufL.resize (maxLen);
        bufR.resize (maxLen);

        // Simple 1-pole lowpass for wind character
        float stateL = 0.0f, stateR = 0.0f;
        for (int i = 0; i < maxLen; ++i)
        {
            const float inputL = dist (rng);
            const float inputR = dist (rng);
            stateL = 0.99f * stateL + 0.01f * inputL;
            stateR = 0.99f * stateR + 0.01f * inputR;

            // Slow spectral modulation
            static float modPhase = 0.0f;
            modPhase += 0.00005f;
            const float mod = 0.5f + 0.5f * std::sin (modPhase);

            bufL[i] = stateL * mod * 0.15f;
            bufR[i] = stateR * mod * 0.15f;
        }
        return maxLen;
    }

    void spawnGrain (int texLen)
    {
        // Find inactive grain slot
        for (auto& g : grains)
        {
            if (!g.active)
            {
                g.active = true;
                g.channel = rng() % 2;
                g.length = static_cast<int> (grainSize * sampleRate);
                g.length = juce::jlimit (static_cast<int> (0.005 * sampleRate),
                                         static_cast<int> (0.5 * sampleRate), g.length);
                g.readPos = rng() % (texLen - g.length);
                g.amplitude = 0.3f + 0.7f * (float (rng()) / float (rng.max()));
                g.pan = spread * (float (rng()) / float (rng.max()));
                break;
            }
        }
    }

    double sampleRate = 44100.0;
    int maxGrains = 64;

    TextureType textureType = TextureType::Chains;
    float density = 0.5f, grainSize = 0.1f, pitchShift = 1.0f, spread = 0.5f, mix = 0.3f;

    std::vector<float> textureBuffersL[8];
    std::vector<float> textureBuffersR[8];
    int textureLengths[8] = {0};

    std::vector<Grain> grains;

    EnvelopeFollower envFollowerL, envFollowerR;
    float envSmoothL = 0.0f, envSmoothR = 0.0f;
    float grainRate = 0.0f, grainRateTarget = 0.0f;

    std::mt19937 rng;
};

} // namespace OceanVoice