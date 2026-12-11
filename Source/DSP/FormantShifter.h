#pragma once

#include <juce_dsp/juce_dsp.h>
#include <vector>
#include <array>
#include <cmath>
#include <algorithm>

namespace OceanVoice {

// Formant Shifter for vocal character (gender/age/creature transformation)
// Uses frequency warping via phase vocoder or LPC-based approach
class FormantShifter
{
public:
    enum class Mode : int
    {
        Off         = 0,
        Subtle      = 1,  // ±1 semitone formant shift
        Gender      = 2,  // Male <-> Female (≈ ±3-4 semitones)
        Creature    = 3,  // Monster/Alien (≈ ±6-12 semitones)
        Chipmunk    = 4,  // High formants (+12st)
        Deep        = 5   // Low formants (-12st)
    };

    void prepare (const juce::dsp::ProcessSpec& spec)
    {
        sampleRate = spec.sampleRate;
        fftSize = 1024;
        hopSize = 256;

        forwardFFT  = std::make_unique<juce::dsp::FFT> (juce::roundToInt (std::log2 (fftSize)));
        inverseFFT  = std::make_unique<juce::dsp::FFT> (juce::roundToInt (std::log2 (fftSize)));

        for (int ch = 0; ch < 2; ++ch)
        {
            timeBuffer[ch].assign (fftSize, 0.0f);
            freqBuffer[ch].assign (fftSize * 2, 0.0f);
            outputBuffer[ch].assign (fftSize, 0.0f);
            overlapBuffer[ch].assign (fftSize, 0.0f);
            windowBuffer[ch].assign (fftSize, 0.0f);
        }

        // Hann window
        for (int i = 0; i < fftSize; ++i)
        {
            const float w = 0.5f * (1.0f - std::cos (2.0f * juce::MathConstants<float>::pi * i / (fftSize - 1)));
            windowBuffer[0][i] = w;
            windowBuffer[1][i] = w;
        }

        // Pre-calculate frequency warping maps for each mode
        calculateWarpMaps();

        writePos = 0;
        reset();
    }

    void reset()
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            std::fill (timeBuffer[ch].begin(), timeBuffer[ch].end(), 0.0f);
            std::fill (outputBuffer[ch].begin(), outputBuffer[ch].end(), 0.0f);
            std::fill (overlapBuffer[ch].begin(), overlapBuffer[ch].end(), 0.0f);
        }
        writePos = 0;
    }

    void setParameters (Mode newMode, float shiftSemitones, float dryWet, float preservePitch)
    {
        mode = newMode;
        shiftSt = juce::jlimit (-24.0f, 24.0f, shiftSemitones);
        mix = juce::jlimit (0.0f, 1.0f, dryWet);
        pitchPreserve = juce::jlimit (0.0f, 1.0f, preservePitch);

        // Map mode to shift if not custom
        switch (mode)
        {
            case Mode::Subtle:    shiftSt = juce::jlimit (-2.0f, 2.0f, shiftSt); break;
            case Mode::Gender:    shiftSt = juce::jlimit (-5.0f, 5.0f, shiftSt); break;
            case Mode::Creature:  shiftSt = juce::jlimit (-12.0f, 12.0f, shiftSt); break;
            case Mode::Chipmunk:  shiftSt = 12.0f; break;
            case Mode::Deep:      shiftSt = -12.0f; break;
            default: break;
        }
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
                timeBuffer[ch][writePos] = input * windowBuffer[ch][writePos];
            }

            writePos++;
            if (writePos >= hopSize)
            {
                writePos = 0;
                processFrame();
            }

            // Output from overlap-add
            for (int ch = 0; ch < numChannels; ++ch)
            {
                const float dry = buffer.getSample (ch, n);
                const float wet = overlapBuffer[ch][writePos];
                buffer.setSample (ch, n, dry * (1.0f - mix) + wet * mix);
            }
        }
    }

private:
    void calculateWarpMaps()
    {
        const int numBins = fftSize / 2;
        warpMap.assign (numBins, 0);

        for (int i = 0; i < numBins; ++i)
        {
            // Map bin index to frequency
            const float freq = (float) i * sampleRate / fftSize;

            // Apply formant shift using mel-scale warping
            // Convert to mel, shift, convert back
            const float mel = 2595.0f * std::log10 (1.0f + freq / 700.0f);
            const float shiftRatio = std::pow (2.0f, shiftSt / 12.0f);
            const float shiftedMel = mel * shiftRatio;
            const float shiftedFreq = 700.0f * (std::pow (10.0f, shiftedMel / 2595.0f) - 1.0f);

            // Map back to bin index
            const int targetBin = juce::roundToInt (shiftedFreq * fftSize / sampleRate);
            warpMap[i] = juce::jlimit (0, numBins - 1, targetBin);
        }
    }

    void processFrame()
    {
        const int numBins = fftSize / 2;

        for (int ch = 0; ch < 2; ++ch)
        {
            // 1. Window and FFT
            for (int i = 0; i < fftSize; ++i)
            {
                freqBuffer[ch][i * 2]     = timeBuffer[ch][i];
                freqBuffer[ch][i * 2 + 1] = 0.0f;
            }

            forwardFFT->performRealOnlyForwardTransform (freqBuffer[ch].data());

            // 2. Extract magnitude and phase
            std::vector<float> mag (numBins);
            std::vector<float> phase (numBins);

            for (int i = 0; i < numBins; ++i)
            {
                const float real = freqBuffer[ch][i * 2];
                const float imag = freqBuffer[ch][i * 2 + 1];
                mag[i] = std::sqrt (real * real + imag * imag);
                phase[i] = std::atan2 (imag, real);
            }

            // 3. Apply frequency warping (formant shift)
            std::vector<float> warpedMag (numBins, 0.0f);
            std::vector<float> warpedPhase (numBins, 0.0f);

            if (pitchPreserve > 0.5f)
            {
                // Formant shifting only (preserve pitch)
                // Warp magnitude spectrum, keep phase coherence
                for (int i = 0; i < numBins; ++i)
                {
                    const int target = warpMap[i];
                    warpedMag[target] += mag[i];
                    warpedPhase[target] = phase[i]; // Simplified: could use phase vocoder
                }

                // Smooth the warped magnitude (spectral envelope preservation)
                for (int i = 1; i < numBins - 1; ++i)
                {
                    if (warpedMag[i] == 0.0f)
                        warpedMag[i] = (warpedMag[i-1] + warpedMag[i+1]) * 0.5f;
                }
            }
            else
            {
                // Full pitch+formant shift (resampling)
                const float ratio = std::pow (2.0f, shiftSt / 12.0f);
                for (int i = 0; i < numBins; ++i)
                {
                    const float srcIdx = i / ratio;
                    if (srcIdx >= 0 && srcIdx < numBins - 1)
                    {
                        const int i0 = static_cast<int> (srcIdx);
                        const float frac = srcIdx - i0;
                        warpedMag[i] = mag[i0] * (1.0f - frac) + mag[i0 + 1] * frac;
                        warpedPhase[i] = phase[i0] * (1.0f - frac) + phase[i0 + 1] * frac;
                    }
                }
            }

            // 4. Reconstruct complex spectrum
            for (int i = 0; i < numBins; ++i)
            {
                freqBuffer[ch][i * 2]     = warpedMag[i] * std::cos (warpedPhase[i]);
                freqBuffer[ch][i * 2 + 1] = warpedMag[i] * std::sin (warpedPhase[i]);
            }

            // 5. Inverse FFT
            inverseFFT->performRealOnlyInverseTransform (freqBuffer[ch].data());

            // 6. Scale and window
            const float scale = 2.0f / fftSize;
            for (int i = 0; i < fftSize; ++i)
            {
                outputBuffer[ch][i] = freqBuffer[ch][i * 2] * scale * windowBuffer[ch][i];
            }

            // 7. Overlap-add
            for (int i = 0; i < fftSize; ++i)
            {
                const int idx = (writePos + i) % fftSize;
                overlapBuffer[ch][idx] += outputBuffer[ch][i];
            }
        }
    }

    double sampleRate = 44100.0;
    int fftSize = 1024;
    int hopSize = 256;

    Mode mode = Mode::Off;
    float shiftSt = 0.0f, mix = 0.5f, pitchPreserve = 1.0f;

    std::unique_ptr<juce::dsp::FFT> forwardFFT;
    std::unique_ptr<juce::dsp::FFT> inverseFFT;

    std::vector<float> timeBuffer[2];
    std::vector<float> freqBuffer[2];
    std::vector<float> outputBuffer[2];
    std::vector<float> overlapBuffer[2];
    std::vector<float> windowBuffer[2];

    std::vector<int> warpMap;
    int writePos = 0;
};

} // namespace OceanVoice