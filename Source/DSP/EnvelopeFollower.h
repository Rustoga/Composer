#pragma once

#include <juce_dsp/juce_dsp.h>
#include <cmath>

// Simple exponential envelope follower for real-time DSP
class EnvelopeFollower
{
public:
    void prepare (double sr, float attackMs, float releaseMs)
    {
        sampleRate = sr;
        setAttackRelease (attackMs, releaseMs);
        state = 0.0f;
    }

    void setAttackRelease (float attackMs, float releaseMs)
    {
        attackCoeff = std::exp (-1.0f / (attackMs * 0.001f * sampleRate));
        releaseCoeff = std::exp (-1.0f / (releaseMs * 0.001f * sampleRate));
    }

    void reset() { state = 0.0f; }

    float processSample (float input)
    {
        const float absInput = std::abs (input);
        const float coeff = (absInput > state) ? attackCoeff : releaseCoeff;
        state = coeff * state + (1.0f - coeff) * absInput;
        return state;
    }

    float getState() const noexcept { return state; }

private:
    double sampleRate = 44100.0;
    float attackCoeff = 0.99f;
    float releaseCoeff = 0.999f;
    float state = 0.0f;
};
