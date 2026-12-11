#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include "Source/DSP/VocalPreProcessor.h"
#include "Source/DSP/DelayEngine.h"
#include "Source/DSP/ShimmerReverb.h"

using namespace OceanVoice;
using namespace juce;

int main()
{
    const double sampleRate = 44100.0;
    const int durationSec = 5;
    const int numSamples = static_cast<int>(sampleRate * durationSec);
    const int numChannels = 2;

    AudioBuffer<float> buffer(numChannels, numSamples);
    buffer.clear();

    // Generate test signal: vocal-like (fundamental + formants + noise)
    for (int ch = 0; ch < numChannels; ++ch)
    {
        float* data = buffer.getWritePointer(ch);
        for (int n = 0; n < numSamples; ++n)
        {
            float t = static_cast<float>(n) / sampleRate;
            float fundamental = std::sin(2.0f * MathConstants<float>::pi * 110.0f * t);
            float formant1 = 0.5f * std::sin(2.0f * MathConstants<float>::pi * 800.0f * t);
            float formant2 = 0.3f * std::sin(2.0f * MathConstants<float>::pi * 2400.0f * t);
            float noise = 0.05f * (static_cast<float>(rand()) / (RAND_MAX + 1.0f) * 2.0f - 1.0f);
            float env = (t < 0.1f) ? t / 0.1f : ((t > 4.5f) ? (5.0f - t) / 0.5f : 1.0f);
            data[n] = (fundamental + formant1 + formant2 + noise) * env * 0.3f;
        }
    }

    dsp::ProcessSpec spec{sampleRate, static_cast<uint32>(512), 2};

    // Initialize core DSP chain
    VocalPreProcessor vocalPre;
    vocalPre.prepare(spec);
    vocalPre.setParameters(95.0f, 0.4f, 0.55f);

    DelayEngine delayA;
    delayA.prepare(spec);
    delayA.setParameters(DelayMode::Tape, 0.48f, 0.42f, 0.6f, false, 0.28f, true, false, 0.5f, 0.5f);
    delayA.setSubdivision(14);
    delayA.setTempoBpm(120.0f);

    DelayEngine delayB;
    delayB.prepare(spec);
    delayB.setParameters(DelayMode::TriMod, 0.71f, 0.48f, 0.55f, false, 0.35f, true, false, 0.5f, 0.5f);
    delayB.setSubdivision(14);
    delayB.setTempoBpm(120.0f);

    ShimmerReverb reverb;
    reverb.prepare(spec);
    reverb.setParameters(ReverbMode::Hall, 65.0f, 0.65f, 0.32f, 0.75f, true, 0.45f, false, 0.5f, 0.5f);

    // Process in blocks
    const int blockSize = 512;
    
    for (int blockStart = 0; blockStart < numSamples; blockStart += blockSize)
    {
        int blockEnd = jmin(blockStart + blockSize, numSamples);
        int blockSamples = blockEnd - blockStart;
        
        AudioBuffer<float> blockBuffer(numChannels, blockSamples);
        for (int ch = 0; ch < numChannels; ++ch)
            blockBuffer.copyFrom(ch, 0, buffer, ch, blockStart, blockSamples);

        // Vocal pre-processing
        vocalPre.process(blockBuffer);

        // Delay A
        delayA.process(blockBuffer);

        // Delay B
        delayB.process(blockBuffer);

        // Reverb
        reverb.process(blockBuffer);

        // Write back
        for (int ch = 0; ch < numChannels; ++ch)
            buffer.copyFrom(ch, blockStart, blockBuffer, ch, 0, blockSamples);
    }

    // Check output levels
    float maxLevel = 0.0f;
    for (int ch = 0; ch < numChannels; ++ch)
    {
        for (int n = 0; n < numSamples; ++n)
            maxLevel = jmax(maxLevel, std::abs(buffer.getSample(ch, n)));
    }
    
    std::cout << "Max output level: " << maxLevel << std::endl;
    
    if (maxLevel > 0.001f && maxLevel < 2.0f)
    {
        std::cout << "SUCCESS: Core DSP chain working, output level = " << maxLevel << std::endl;
        return 0;
    }
    else
    {
        std::cout << "FAILED: Output level out of expected range: " << maxLevel << std::endl;
        return 1;
    }
}