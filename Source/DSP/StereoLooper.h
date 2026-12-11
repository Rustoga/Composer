#pragma once

#include <juce_dsp/juce_dsp.h>
#include <vector>
#include <array>
#include <cmath>
#include <algorithm>

namespace OceanVoice {

// Stereo looper: lock-free circular buffer, 44 seconds at 44.1 kHz (scaled to host SR).
// Supports Record/Overdub, Play/Pause/Stop, Clear, Half-Speed (-1 octave, doubles length), Reverse.
class StereoLooper
{
public:
    enum class State : int { Stopped = 0, Recording = 1, Overdubbing = 2, Playing = 3, Paused = 4 };

    void prepare (const juce::dsp::ProcessSpec& spec)
    {
        sampleRate = spec.sampleRate;

        // 44 seconds @ 44.1kHz scaled to host sample rate
        const int maxSamples = static_cast<int> (44.0 * sampleRate) + 512;
        bufferL.assign (maxSamples, 0.0f);
        bufferR.assign (maxSamples, 0.0f);

        writeIdx = 0;
        playIdx = 0;
        loopLength = 0;
        state = State::Stopped;
        halfSpeed = false;
        reverse = false;
        level = 0.75f; // Loop-Level CC 45 (0-60 mapped)

        reset();
    }

    void reset()
    {
        std::fill (bufferL.begin(), bufferL.end(), 0.0f);
        std::fill (bufferR.begin(), bufferR.end(), 0.0f);
        writeIdx = 0;
        playIdx = 0;
        loopLength = 0;
    }

    void setState (State s) { state = s; }
    State getState() const noexcept { return state; }
    void setHalfSpeed (bool hs) { halfSpeed = hs; }
    void setReverse (bool rev) { reverse = rev; }
    void setLevel (float lvl) { level = juce::jlimit (0.0f, 1.0f, lvl / 60.0f); } // CC 0-60 -> 0-1

    void clear()
    {
        std::fill (bufferL.begin(), bufferL.end(), 0.0f);
        std::fill (bufferR.begin(), bufferR.end(), 0.0f);
        loopLength = 0;
        writeIdx = 0;
        playIdx = 0;
    }

    void setLoopLengthMs (float ms)
    {
        loopLength = static_cast<int> (ms * 0.001f * sampleRate);
        loopLength = juce::jlimit (1, static_cast<int> (bufferL.size()), loopLength);
    }

    int getLoopLengthSamples() const noexcept { return loopLength; }
    float getLevel() const noexcept { return level; }

    // Call once per block from host; passes dry input in, returns wet loop mix.
    void process (juce::AudioBuffer<float>& buffer)
    {
        const int numChannels = std::min (2, buffer.getNumChannels());
        const int numSamples = buffer.getNumSamples();

        const float playRate = halfSpeed ? 0.5f : 1.0f;
        const float dir = reverse ? -1.0f : 1.0f;

        // ScopedNoDenormals should wrap processBlock in PluginProcessor
        for (int n = 0; n < numSamples; ++n)
        {
            float dryL = buffer.getSample (0, n);
            float dryR = (numChannels > 1) ? buffer.getSample (1, n) : dryL;

            float wetL = 0.0f, wetR = 0.0f;

            if ((state == State::Playing || state == State::Paused) && loopLength > 0)
            {
                // Read from loop buffer with optional reverse / half-speed
                int readIdx = static_cast<int> (playIdx);
                wetL = bufferL[readIdx];
                wetR = bufferR[readIdx];

                if (state == State::Playing)
                {
                    float step = playRate * dir;
                    playIdx += static_cast<int> (step);
                    if (playIdx < 0) playIdx += loopLength;
                    if (playIdx >= loopLength) playIdx -= loopLength;
                }
                // When Paused, playIdx stays at current position
            }

            // Record / Overdub: write dry + existing wet into buffer
            if (state == State::Recording || state == State::Overdubbing)
            {
                float recL = dryL + (state == State::Overdubbing ? wetL * 0.5f : 0.0f);
                float recR = dryR + (state == State::Overdubbing ? wetR * 0.5f : 0.0f);

                bufferL[writeIdx] = recL;
                bufferR[writeIdx] = recR;

                writeIdx = (writeIdx + 1) % static_cast<int> (bufferL.size());
                if (loopLength == 0)
                    loopLength = static_cast<int> (writeIdx);
            }

            // When transitioning from Recording to Playing, finalize loop length
            // This is handled externally via parameter changes

            buffer.setSample (0, n, dryL + wetL * level);
            if (numChannels > 1)
                buffer.setSample (1, n, dryR + wetR * level);
        }
    }

private:
    double sampleRate = 44100.0;
    std::vector<float> bufferL;
    std::vector<float> bufferR;
    size_t writeIdx = 0;
    int playIdx = 0;
    int loopLength = 0;
    State state = State::Stopped;
    bool halfSpeed = false;
    bool reverse = false;
    float level = 0.75f;
};

} // namespace OceanVoice
