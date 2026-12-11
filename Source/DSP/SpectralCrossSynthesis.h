#pragma once

#include <juce_dsp/juce_dsp.h>
#include <vector>
#include <array>
#include <cmath>
#include <algorithm>
#include "EnvelopeFollower.h"

namespace OceanVoice {

// Spectral Cross-Synthesis Engine (Dehumaniser-style)
// Combines voice spectral envelope with texture/noise spectral content
class SpectralCrossSynthesis
{
public:
    static constexpr int maxFFTSize = 2048;
    static constexpr int maxHopSize = 512;

    enum class TextureMode : int
    {
        Noise       = 0,  // White noise carrier
        PinkNoise   = 1,  // Pink noise carrier
        BrownNoise  = 2,  // Brownian noise carrier
        GrainCloud  = 3,  // Granular cloud (pre-generated)
        External    = 4   // External sidechain input (future)
    };

    void prepare (const juce::dsp::ProcessSpec& spec)
    {
        sampleRate = spec.sampleRate;
        fftSize = 1024;
        hopSize = 256;
        overlapFactor = fftSize / hopSize;

        // Initialize FFT
        forwardFFT  = std::make_unique<juce::dsp::FFT> (juce::roundToInt (std::log2 (fftSize)));
        inverseFFT  = std::make_unique<juce::dsp::FFT> (juce::roundToInt (std::log2 (fftSize)));

        // Allocate buffers
        const int numChannels = 2;
        for (int ch = 0; ch < numChannels; ++ch)
        {
            timeBuffer[ch].assign (fftSize, 0.0f);
            freqBuffer[ch].assign (fftSize * 2, 0.0f); // Real + Imag
            magnitude[ch].assign (fftSize / 2, 0.0f);
            phase[ch].assign (fftSize / 2, 0.0f);
            textureMag[ch].assign (fftSize / 2, 0.0f);
            texturePhase[ch].assign (fftSize / 2, 0.0f);
            outputTimeBuffer[ch].assign (fftSize, 0.0f);
            overlapBuffer[ch].assign (fftSize, 0.0f);
            windowBuffer[ch].assign (fftSize, 0.0f);
        }

        // Generate Hann window
        for (int i = 0; i < fftSize; ++i)
        {
            const float w = 0.5f * (1.0f - std::cos (2.0f * juce::MathConstants<float>::pi * i / (fftSize - 1)));
            windowBuffer[0][i] = w;
            windowBuffer[1][i] = w;
        }

        // Pre-generate texture spectra for different modes
        generateTextureSpectra();

        // Envelope follower for mix modulation
        envFollowerL.prepare (sampleRate, 10.0f, 100.0f); // 10ms attack, 100ms release
        envFollowerR.prepare (sampleRate, 10.0f, 100.0f);
        envSmoothL = 0.0f;
        envSmoothR = 0.0f;

        writePos = 0;
        frameCount = 0;
        reset();
    }

    void reset()
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            std::fill (timeBuffer[ch].begin(), timeBuffer[ch].end(), 0.0f);
            std::fill (outputTimeBuffer[ch].begin(), outputTimeBuffer[ch].end(), 0.0f);
            std::fill (overlapBuffer[ch].begin(), overlapBuffer[ch].end(), 0.0f);
        }
        envFollowerL.reset();
        envFollowerR.reset();
        envSmoothL = 0.0f;
        envSmoothR = 0.0f;
        writePos = 0;
        frameCount = 0;
    }

    void setParameters (TextureMode newMode, float mix01, float sensitivity, float textureDensity, float spectralTilt)
    {
        mode = newMode;
        mix = juce::jlimit (0.0f, 1.0f, mix01);
        sens = juce::jlimit (0.01f, 1.0f, sensitivity);
        density = juce::jlimit (0.0f, 1.0f, textureDensity);
        tilt = juce::jlimit (-1.0f, 1.0f, spectralTilt);

        // Update envelope follower speed based on sensitivity
        const float attackMs = juce::jmap (sens, 0.01f, 1.0f, 50.0f, 5.0f);
        const float releaseMs = attackMs * 10.0f;
        envFollowerL.setAttackRelease (attackMs, releaseMs);
        envFollowerR.setAttackRelease (attackMs, releaseMs);
    }

    void process (juce::AudioBuffer<float>& buffer)
    {
        const int numChannels = std::min (2, buffer.getNumChannels());
        const int numSamples = buffer.getNumSamples();

        for (int n = 0; n < numSamples; ++n)
        {
            for (int ch = 0; ch < numChannels; ++ch)
            {
                const float input = buffer.getSample (ch, n);

                // Envelope follower on input (for dynamic mix)
                float env = (ch == 0) ? envFollowerL.processSample (input) : envFollowerR.processSample (input);
                float& envSmooth = (ch == 0) ? envSmoothL : envSmoothR;
                envSmooth = 0.995f * envSmooth + 0.005f * env;

                // Fill time buffer
                timeBuffer[ch][writePos] = input * windowBuffer[ch][writePos];
            }

            writePos++;
            if (writePos >= fftSize)
            {
                writePos = 0;
                processFrame();
            }

            // Output from overlap-add buffer
            for (int ch = 0; ch < numChannels; ++ch)
            {
                const float dry = buffer.getSample (ch, n);
                const float wet = overlapBuffer[ch][writePos];
                const float dynamicMix = mix * (0.3f + 0.7f * ((ch == 0) ? envSmoothL : envSmoothR));
                buffer.setSample (ch, n, dry * (1.0f - dynamicMix) + wet * dynamicMix);
            }
        }
    }

private:
    void generateTextureSpectra()
    {
        // Generate spectral profiles for different texture modes
        const int numBins = fftSize / 2;
        std::vector<float> tempMag (numBins);
        std::vector<float> tempPhase (numBins);

        // Mode 0: White noise - flat spectrum
        for (int i = 0; i < numBins; ++i)
        {
            tempMag[i] = 1.0f;
            tempPhase[i] = 0.0f;
        }
        storeTextureSpectrum (TextureMode::Noise, tempMag, tempPhase);

        // Mode 1: Pink noise - 3dB/oct rolloff
        for (int i = 0; i < numBins; ++i)
        {
            const float freq = (float) i * sampleRate / fftSize;
            tempMag[i] = (freq > 20.0f) ? 1.0f / std::sqrt (freq / 20.0f) : 1.0f;
            tempPhase[i] = 0.0f;
        }
        storeTextureSpectrum (TextureMode::PinkNoise, tempMag, tempPhase);

        // Mode 2: Brown noise - 6dB/oct rolloff
        for (int i = 0; i < numBins; ++i)
        {
            const float freq = (float) i * sampleRate / fftSize;
            tempMag[i] = (freq > 20.0f) ? 1.0f / (freq / 20.0f) : 1.0f;
            tempPhase[i] = 0.0f;
        }
        storeTextureSpectrum (TextureMode::BrownNoise, tempMag, tempPhase);

        // Mode 3: Grain cloud - resonant peaks (formant-like)
        for (int i = 0; i < numBins; ++i)
        {
            const float freq = (float) i * sampleRate / fftSize;
            float mag = 0.1f; // Base noise floor
            const float formants[] = { 800, 1200, 2400, 3200, 4800, 6400 };
            for (float f : formants)
            {
                const float bw = f * 0.1f;
                mag += 1.0f / (1.0f + std::pow ((freq - f) / bw, 2));
            }
            tempMag[i] = mag;
            tempPhase[i] = 0.0f;
        }
        storeTextureSpectrum (TextureMode::GrainCloud, tempMag, tempPhase);

        // Mode 4: External - placeholder (flat)
        for (int i = 0; i < numBins; ++i)
        {
            tempMag[i] = 1.0f;
            tempPhase[i] = 0.0f;
        }
        storeTextureSpectrum (TextureMode::External, tempMag, tempPhase);
    }

    void storeTextureSpectrum (TextureMode m, const std::vector<float>& mag, const std::vector<float>& phase)
    {
        const int idx = static_cast<int> (m);
        for (int ch = 0; ch < 2; ++ch)
        {
            textureSpectraMag[idx][ch] = mag;
            textureSpectraPhase[idx][ch] = phase;
        }
    }

    void processFrame()
    {
        const int numBins = fftSize / 2;

        for (int ch = 0; ch < 2; ++ch)
        {
            // 1. Copy time buffer to FFT input (real part)
            for (int i = 0; i < fftSize; ++i)
                freqBuffer[ch][i * 2] = timeBuffer[ch][i];
            for (int i = 0; i < fftSize; ++i)
                freqBuffer[ch][i * 2 + 1] = 0.0f; // Imag = 0

            // 2. Forward FFT
            forwardFFT->performRealOnlyForwardTransform (freqBuffer[ch].data());

            // 3. Extract magnitude and phase
            for (int i = 0; i < numBins; ++i)
            {
                const float real = freqBuffer[ch][i * 2];
                const float imag = freqBuffer[ch][i * 2 + 1];
                magnitude[ch][i] = std::sqrt (real * real + imag * imag);
                phase[ch][i] = std::atan2 (imag, real);
            }

            // 4. Get texture spectrum for current mode
            const int modeIdx = static_cast<int> (mode);
            const auto& texMag = textureSpectraMag[modeIdx][ch];
            const auto& texPhase = textureSpectraPhase[modeIdx][ch];

            // 5. Apply spectral tilt (tilt EQ)
            for (int i = 0; i < numBins; ++i)
            {
                const float freqRatio = (float) i / (float) numBins;
                const float tiltGain = std::pow (freqRatio + 0.001f, tilt * 2.0f);
                magnitude[ch][i] *= tiltGain;
            }

            // 6. Cross-synthesis: Voice magnitude * Texture phase (Dehumaniser core)
            // Or: Voice magnitude shaped by texture magnitude envelope
            for (int i = 0; i < numBins; ++i)
            {
                // Blend between pure cross-synthesis (voice mag * tex phase)
                // and spectral envelope shaping (voice mag * tex mag)
                const float blend = density; // 0 = pure phase vocoder, 1 = spectral envelope
                const float tMag = texMag[i];
                const float vMag = magnitude[ch][i];

                if (blend < 0.5f)
                {
                    // Phase vocoder approach: keep voice magnitude, use texture phase
                    // This preserves vocal intelligibility but adds texture character
                    float outMag = vMag;
                    float outPhase = (1.0f - blend * 2.0f) * phase[ch][i] + (blend * 2.0f) * texPhase[i];

                    freqBuffer[ch][i * 2]     = outMag * std::cos (outPhase);
                    freqBuffer[ch][i * 2 + 1] = outMag * std::sin (outPhase);
                }
                else
                {
                    // Spectral envelope approach: voice magnitude shaped by texture envelope
                    float outMag = vMag * (0.5f + 0.5f * tMag * (blend - 0.5f) * 2.0f);
                    float outPhase = phase[ch][i];

                    freqBuffer[ch][i * 2]     = outMag * std::cos (outPhase);
                    freqBuffer[ch][i * 2 + 1] = outMag * std::sin (outPhase);
                }
            }

            // 7. Inverse FFT
            inverseFFT->performRealOnlyInverseTransform (freqBuffer[ch].data());

            // 8. Scale and window output (FFT scaling)
            const float scale = 2.0f / fftSize;
            for (int i = 0; i < fftSize; ++i)
            {
                outputTimeBuffer[ch][i] = freqBuffer[ch][i * 2] * scale * windowBuffer[ch][i];
            }

            // 9. Overlap-add
            for (int i = 0; i < fftSize; ++i)
            {
                const int idx = (writePos + i) % fftSize;
                overlapBuffer[ch][idx] += outputTimeBuffer[ch][i];
            }
        }

        frameCount++;
    }

    double sampleRate = 44100.0;
    int fftSize = 1024;
    int hopSize = 256;
    int overlapFactor = 4;

    TextureMode mode = TextureMode::Noise;
    float mix = 0.5f, sens = 0.5f, density = 0.5f, tilt = 0.0f;

    std::unique_ptr<juce::dsp::FFT> forwardFFT;
    std::unique_ptr<juce::dsp::FFT> inverseFFT;

    // Per-channel buffers
    std::vector<float> timeBuffer[2];
    std::vector<float> freqBuffer[2];
    std::vector<float> magnitude[2];
    std::vector<float> phase[2];
    std::vector<float> textureMag[2];
    std::vector<float> texturePhase[2];
    std::vector<float> outputTimeBuffer[2];
    std::vector<float> overlapBuffer[2];
    std::vector<float> windowBuffer[2];

    // Texture spectra storage [mode][channel]
    std::array<std::array<std::vector<float>, 2>, 5> textureSpectraMag;
    std::array<std::array<std::vector<float>, 2>, 5> textureSpectraPhase;

    // Envelope followers
    EnvelopeFollower envFollowerL, envFollowerR;
    float envSmoothL = 0.0f, envSmoothR = 0.0f;

    int writePos = 0;
    int frameCount = 0;
};

} // namespace OceanVoice