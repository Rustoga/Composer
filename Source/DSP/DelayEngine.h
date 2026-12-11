#pragma once

#include <juce_dsp/juce_dsp.h>
#include <vector>
#include <array>
#include <cmath>
#include <algorithm>

namespace OceanVoice {

enum class DelayMode : int
{
    Digital = 0,
    Analog  = 1,
    Tape    = 2,
    Echo    = 3,
    Liquid  = 4,
    Rainbow = 5,
    Crystal = 6,
    LowBit  = 7,
    Fuzzy   = 8,
    Real    = 9,
    Dyna    = 10,
    Galaxy  = 11,
    Mod     = 12,
    TriMod  = 13,
    ModInv  = 14
};

class DelayEngine
{
public:
    void prepare (const juce::dsp::ProcessSpec& spec)
    {
        sampleRate = spec.sampleRate;
        jassert (sampleRate > 0);

        maxBufferSamples = static_cast<int> (2.5 * sampleRate) + 32;
        const int pitchSize = static_cast<int> (0.085 * sampleRate);

        for (int ch = 0; ch < 2; ++ch)
        {
            delayBuf[ch].assign (maxBufferSamples, 0.0f);
            pitchBuf[ch].assign (pitchSize, 0.0f);
            toneFilter[ch].prepare ({ sampleRate, spec.maximumBlockSize, 1 });
            phaserFilter[ch].prepare ({ sampleRate, spec.maximumBlockSize, 1 });
            phaserFilter[ch].setType (juce::dsp::StateVariableTPTFilterType::bandpass);
            phaserFilter[ch].setResonance (2.5f);
        }

        reset();
    }

    void reset()
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            std::fill (delayBuf[ch].begin(), delayBuf[ch].end(), 0.0f);
            std::fill (pitchBuf[ch].begin(), pitchBuf[ch].end(), 0.0f);
            toneFilter[ch].reset();
            phaserFilter[ch].reset();
            lpFeedbackState[ch] = 0.0f;
            hpFeedbackState[ch] = 0.0f;
            holdSample[ch] = 0.0f;
            dynaEnv[ch] = 0.0f;
            galaxyEnv[ch] = 0.0f;
        }
        writeIdx = 0;
        pitchWriteIdx = 0;
        holdCounter = 0;
        lfoPhase = 0.0f;
        pitchPhasor = 0.0f;
    }

    void setParameters (DelayMode newMode, float timeKnob01, float feedbackKnob01,
                        float toneKnob01, bool highPassMode, float mixKnob01,
                        bool pingPongOn, bool freezeOn, float subP1, float subP2)
    {
        mode = newMode;
        pingPong = pingPongOn;
        isFrozen = freezeOn;
        p1 = juce::jlimit (0.0f, 1.0f, subP1);
        p2 = juce::jlimit (0.0f, 1.0f, subP2);

        float targetMs = 20.0f * std::pow (100.0f, juce::jlimit (0.0f, 1.0f, timeKnob01));
        targetDelaySamples = targetMs * 0.001f * static_cast<float> (sampleRate);

        float fbShaped = std::pow (juce::jlimit (0.0f, 1.0f, feedbackKnob01), 1.35f) * 0.96f;
        feedback = isFrozen ? 1.0f : fbShaped;

        mix = juce::jlimit (0.0f, 1.0f, mixKnob01);

        for (int ch = 0; ch < 2; ++ch)
        {
            toneFilter[ch].setType (highPassMode ? juce::dsp::StateVariableTPTFilterType::highpass
                                                 : juce::dsp::StateVariableTPTFilterType::lowpass);
            float cutoff = highPassMode ? juce::jmap (toneKnob01, 20.0f, 1400.0f)
                                        : juce::jmap (toneKnob01, 800.0f, 16000.0f);
            toneFilter[ch].setCutoffFrequency (cutoff);
        }
    }

    void process (juce::AudioBuffer<float>& buffer)
    {
        const int numChannels = std::min (2, buffer.getNumChannels());
        const int numSamples = buffer.getNumSamples();

        const float dryGain = std::cos (mix * juce::MathConstants<float>::halfPi);
        const float wetGain = std::sin (mix * juce::MathConstants<float>::halfPi);

        const float smoothCoeff = std::exp (-1.0f / (0.025f * static_cast<float> (sampleRate)));
        const float lfoRateHz = getLfoRate();
        const float lfoDepthSamples = getLfoDepthSamples();

        const int crushHoldSamples = std::max (1, static_cast<int> (juce::jmap (p1, 2.0f, 10.0f)));
        const float bitSteps = std::pow (2.0f, juce::jmap (p2, 12.0f, 5.0f));

        // SIMD-friendly: process samples in groups to enable compiler vectorization
        // Process each sample individually for now, with readDelayLinear optimized for auto-vectorization
        for (int n = 0; n < numSamples; ++n)
        {
            smoothedDelaySamples = smoothCoeff * smoothedDelaySamples + (1.0f - smoothCoeff) * targetDelaySamples;

            lfoPhase += lfoRateHz / static_cast<float> (sampleRate);
            if (lfoPhase >= 1.0f) lfoPhase -= 1.0f;

            float modL = 0.0f, modR = 0.0f;
            computeModulation (lfoDepthSamples, modL, modR);

            float inL = buffer.getSample (0, n);
            float inR = (numChannels > 1) ? buffer.getSample (1, n) : inL;

            // Read delayed samples with linear interpolation for both channels
            // The readDelayLinear function uses modulo and interpolation - compiler may vectorize
            float tapL = readDelayLinear (0, smoothedDelaySamples + modL);
            float tapR = readDelayLinear (1, smoothedDelaySamples + modR);

            if (mode == DelayMode::Echo)
            {
                tapL = 0.65f * tapL + 0.35f * readDelayLinear (0, smoothedDelaySamples * 0.5f);
                tapR = 0.65f * tapR + 0.35f * readDelayLinear (1, smoothedDelaySamples * 0.75f);
            }
            else if (mode == DelayMode::Galaxy || mode == DelayMode::Real)
            {
                tapL = 0.6f * tapL + 0.4f * readDelayLinear (0, smoothedDelaySamples * 0.618f + modR);
                tapR = 0.6f * tapR + 0.4f * readDelayLinear (1, smoothedDelaySamples * 0.382f + modL);
            }

            float fbL = processModeFeedback (0, tapL, inL, bitSteps);
            float fbR = processModeFeedback (1, tapR, inR, bitSteps);

            if (mode == DelayMode::LowBit)
            {
                if (holdCounter == 0)
                {
                    holdSample[0] = fbL;
                    holdSample[1] = fbR;
                }
                fbL = holdSample[0];
                fbR = holdSample[1];
                holdCounter = (holdCounter + 1) % crushHoldSamples;
            }

            fbL = toneFilter[0].processSample (0, fbL);
            fbR = toneFilter[1].processSample (1, fbR);

            if (mode == DelayMode::Analog || mode == DelayMode::Tape || mode == DelayMode::Liquid)
            {
                lpFeedbackState[0] = 0.55f * fbL + 0.45f * lpFeedbackState[0];
                lpFeedbackState[1] = 0.55f * fbR + 0.45f * lpFeedbackState[1];
                fbL = lpFeedbackState[0];
                fbR = lpFeedbackState[1];
            }

            float nextWriteL = isFrozen ? fbL : (inL + (pingPong ? fbR : fbL) * feedback);
            float nextWriteR = isFrozen ? fbR : ((pingPong ? 0.0f : inR) + (pingPong ? fbL : fbR) * feedback);

            delayBuf[0][writeIdx] = std::tanh (nextWriteL);
            delayBuf[1][writeIdx] = std::tanh (nextWriteR);

            writeIdx = (writeIdx + 1) % maxBufferSamples;
            pitchWriteIdx = (pitchWriteIdx + 1) % static_cast<int> (pitchBuf[0].size());
            pitchPhasor += 1.0f / static_cast<float> (pitchBuf[0].size());
            if (pitchPhasor >= 1.0f) pitchPhasor -= 1.0f;

            float wetScaleL = 1.0f, wetScaleR = 1.0f;
            if (mode == DelayMode::Dyna)
            {
                wetScaleL = computeDynaGain (0, inL);
                wetScaleR = computeDynaGain (1, inR);
            }
            else if (mode == DelayMode::Galaxy)
            {
                galaxyEnv[0] = 0.995f * galaxyEnv[0] + 0.005f * std::min (1.0f, std::abs (tapL) * 4.0f);
                galaxyEnv[1] = 0.995f * galaxyEnv[1] + 0.005f * std::min (1.0f, std::abs (tapR) * 4.0f);
                wetScaleL = galaxyEnv[0];
                wetScaleR = galaxyEnv[1];
            }

            buffer.setSample (0, n, inL * dryGain + tapL * wetGain * wetScaleL);
            if (numChannels > 1)
                buffer.setSample (1, n, inR * dryGain + tapR * wetGain * wetScaleR);
        }
    }

private:
    float readDelayLinear (int ch, float delaySamples) const
    {
        float clamped = juce::jlimit (1.0f, static_cast<float> (maxBufferSamples - 3), delaySamples);
        float readPos = static_cast<float> (writeIdx) - clamped;
        while (readPos < 0.0f) readPos += static_cast<float> (maxBufferSamples);

        int idx0 = static_cast<int> (readPos) % maxBufferSamples;
        int idx1 = (idx0 + 1) % maxBufferSamples;
        float frac = readPos - std::floor (readPos);
        return delayBuf[ch][idx0] * (1.0f - frac) + delayBuf[ch][idx1] * frac;
    }

    float getLfoRate() const
    {
        switch (mode)
        {
            case DelayMode::Tape:   return juce::jmap (p1, 0.3f, 3.5f);
            case DelayMode::Liquid: return juce::jmap (p2, 0.15f, 2.2f);
            case DelayMode::Mod:
            case DelayMode::ModInv: return juce::jmap (p1, 0.2f, 4.0f);
            case DelayMode::TriMod: return juce::jmap (p1, 0.4f, 3.0f);
            case DelayMode::Galaxy: return 0.35f;
            default:                return 0.0f;
        }
    }

    float getLfoDepthSamples() const
    {
        float srScale = static_cast<float> (sampleRate / 44100.0);
        switch (mode)
        {
            case DelayMode::Tape:   return juce::jmap (p2, 2.0f, 18.0f) * srScale;
            case DelayMode::Mod:
            case DelayMode::ModInv: return juce::jmap (p2, 5.0f, 55.0f) * srScale;
            case DelayMode::TriMod: return juce::jmap (p2, 12.0f, 80.0f) * srScale;
            case DelayMode::Galaxy: return 22.0f * srScale;
            default:                return 0.0f;
        }
    }

    void computeModulation (float depth, float& modL, float& modR) const
    {
        const float twoPi = juce::MathConstants<float>::twoPi;
        if (mode == DelayMode::TriMod)
        {
            float s1 = std::sin (twoPi * lfoPhase);
            float s2 = std::sin (twoPi * std::fmod (lfoPhase + 0.333f, 1.0f));
            float s3 = std::sin (twoPi * std::fmod (lfoPhase + 0.666f, 1.0f));
            modL = depth * 0.45f * (s1 + 0.7f * s2);
            modR = depth * 0.45f * (s2 + 0.7f * s3);
        }
        else if (mode == DelayMode::ModInv)
        {
            float s = std::sin (twoPi * lfoPhase);
            modL = depth * s;
            modR = -depth * s;
        }
        else
        {
            modL = depth * std::sin (twoPi * lfoPhase);
            modR = depth * std::cos (twoPi * lfoPhase);
        }
    }

    float processModeFeedback (int ch, float tap, float /*dryIn*/, float bitSteps)
    {
        switch (mode)
        {
            case DelayMode::Fuzzy:
            {
                float drive = juce::jmap (p1, 2.5f, 14.0f);
                return std::tanh (tap * drive) * 0.65f;
            }
            case DelayMode::LowBit:
                return std::round (tap * bitSteps) / bitSteps;
            case DelayMode::Liquid:
            {
                float sweepHz = 300.0f + 1800.0f * (0.5f + 0.5f * std::sin (juce::MathConstants<float>::twoPi * lfoPhase));
                phaserFilter[ch].setCutoffFrequency (sweepHz);
                return 0.6f * tap + 0.7f * phaserFilter[ch].processSample (ch, tap);
            }
            case DelayMode::Crystal:
            {
                float up   = pitchShiftOctaveOrFifth (ch, tap, 2.0f);     // +12st octave
                float down = pitchShiftOctaveOrFifth (ch, tap, 0.5f);     // -12st sub-octave
                float upMix   = juce::jmap (p1, 0.35f, 0.85f);
                float downMix = juce::jmap (p2, 0.0f, 0.40f);
                float dryMix  = juce::jlimit (0.0f, 1.0f, 1.0f - upMix - downMix);
                return tap * dryMix + up * upMix + down * downMix;
            }
            case DelayMode::Rainbow:
            {
                float ratio = (lfoPhase < 0.5f) ? 1.4983f : 2.0f;
                float shifted = pitchShiftOctaveOrFifth (ch, tap, ratio);
                return 0.35f * tap + 0.65f * shifted;
            }
            case DelayMode::ModInv:
            {
                float rev = pitchShiftOctaveOrFifth (ch, tap, -1.0f);
                return 0.3f * tap + 0.7f * rev;
            }
            default:
                return tap;
        }
    }

    float pitchShiftOctaveOrFifth (int ch, float input, float speedRatio)
    {
        auto& buf = pitchBuf[ch];
        const int sz = static_cast<int> (buf.size());
        const float fSz = static_cast<float> (sz);
        buf[pitchWriteIdx] = input;
        float rateDelta = (1.0f - speedRatio) / fSz;
        float phA = std::fmod (std::abs (pitchPhasor * std::abs (1.0f - speedRatio)), 1.0f);
        if (rateDelta == 0.0f) phA = pitchPhasor;
        float phB = std::fmod (phA + 0.5f, 1.0f);

        auto sampleGrain = [&] (float ph) {
            float offset = ph * (fSz - 4.0f);
            float pos = static_cast<float> (pitchWriteIdx) - offset;
            while (pos < 0.0f) pos += fSz;
            int i0 = static_cast<int> (pos) % sz;
            int i1 = (i0 + 1) % sz;
            float frac = pos - std::floor (pos);
            return buf[i0] * (1.0f - frac) + buf[i1] * frac;
        };

        const float twoPi = juce::MathConstants<float>::twoPi;
        float wA = 0.5f * (1.0f - std::cos (twoPi * phA));
        float wB = 0.5f * (1.0f - std::cos (twoPi * phB));
        return sampleGrain (phA) * wA + sampleGrain (phB) * wB;
    }

    float computeDynaGain (int ch, float dryIn)
    {
        float absIn = std::abs (dryIn);
        float coeff = (absIn > dynaEnv[ch]) ? 0.99f : 0.9992f;
        dynaEnv[ch] = coeff * dynaEnv[ch] + (1.0f - coeff) * absIn;
        float thresh = juce::jmap (p1, 0.15f, 0.015f);
        if (dynaEnv[ch] > thresh)
            return juce::jlimit (0.15f, 1.0f, thresh / (dynaEnv[ch] + 1e-5f));
        return 1.0f;
    }

    double sampleRate = 44100.0;
    int maxBufferSamples = 110250;
    DelayMode mode = DelayMode::Digital;
    float targetDelaySamples = 15000.0f;
    float smoothedDelaySamples = 15000.0f;
    float feedback = 0.45f, mix = 0.35f, p1 = 0.5f, p2 = 0.5f;
    bool pingPong = false, isFrozen = false;
    std::vector<float> delayBuf[2];
    std::vector<float> pitchBuf[2];
    int writeIdx = 0, pitchWriteIdx = 0, holdCounter = 0;
    float lfoPhase = 0.0f, pitchPhasor = 0.0f;
    float lpFeedbackState[2] { 0.0f, 0.0f };
    float hpFeedbackState[2] { 0.0f, 0.0f };
    float holdSample[2] { 0.0f, 0.0f };
    float dynaEnv[2] { 0.0f, 0.0f };
    float galaxyEnv[2] { 0.0f, 0.0f };
    juce::dsp::StateVariableTPTFilter<float> toneFilter[2];
    juce::dsp::StateVariableTPTFilter<float> phaserFilter[2];
    float tempoBpm = 120.0f;
    int subdivision = 6;

public:
    void setTempoBpm (float b) { tempoBpm = juce::jlimit (20.0f, 300.0f, b); applySubdivision(); }
    void setSubdivision (int idx) { subdivision = juce::jlimit (0, 14, idx); applySubdivision(); }

private:
    void applySubdivision()
    {
        if (tempoBpm <= 0.0f) return;

        // Index 14 = "Free-Sync" / Manual mode - use time knob value instead of tempo sync
        if (subdivision == 14)
            return;

        static constexpr float subdivBeats[15] =
        {
            4.0f,      // 0: whole
            3.0f,      // 1: dotted whole
            8.0f / 3.0f, // 2: half triplet
            2.0f,      // 3: half
            1.5f,      // 4: dotted half
            4.0f / 3.0f, // 5: quarter triplet
            1.0f,      // 6: quarter
            0.75f,     // 7: dotted quarter
            2.0f / 3.0f, // 8: eighth triplet
            0.5f,      // 9: eighth
            0.375f,    // 10: dotted eighth
            4.0f / 9.0f, // 11: 16th triplet
            0.25f,     // 12: 16th
            0.1875f,   // 13: dotted 16th
            0.125f     // 14: 32nd (not used when Free-Sync)
        };

        const float beatSeconds = 60.0f / tempoBpm;
        const float subdivisionMs = subdivBeats[subdivision] * beatSeconds * 1000.0f;
        targetDelaySamples = subdivisionMs * 0.001f * static_cast<float> (sampleRate);
        smoothedDelaySamples = targetDelaySamples;
    }
};

} // namespace OceanVoice
