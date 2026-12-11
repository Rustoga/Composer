#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include <iostream>
#include <cmath>

using namespace juce;

int main()
{
    const double sampleRate = 44100.0;
    const int durationSec = 5;
    const int numSamples = static_cast<int>(sampleRate * durationSec);
    const int numChannels = 2;

    AudioBuffer<float> buffer(numChannels, numSamples);
    buffer.clear();

    // Generate test signal: sine sweep + noise
    for (int ch = 0; ch < numChannels; ++ch)
    {
        float* data = buffer.getWritePointer(ch);
        for (int n = 0; n < numSamples; ++n)
        {
            float t = static_cast<float>(n) / sampleRate;
            float freq = 110.0f + 880.0f * t / durationSec; // sweep 110-990 Hz
            float sine = std::sin(2.0f * MathConstants<float>::pi * freq * t);
            float noise = 0.01f * (static_cast<float>(rand()) / RAND_MAX * 2.0f - 1.0f);
            float env = (t < 0.1f) ? t / 0.1f : ((t > 4.5f) ? (5.0f - t) / 0.5f : 1.0f);
            data[n] = (sine + noise) * env * 0.3f;
        }
    }

    // Simple delay test
    const int delaySamples = static_cast<int>(0.3f * sampleRate); // 300ms
    std::vector<float> delayL(delaySamples, 0.0f), delayR(delaySamples, 0.0f);
    int writePos = 0;
    float feedback = 0.4f;
    
    AudioBuffer<float> outBuffer(numChannels, numSamples);
    outBuffer.clear();
    
    for (int n = 0; n < numSamples; ++n)
    {
        float inL = buffer.getSample(0, n);
        float inR = buffer.getSample(1, n);
        
        float wetL = delayL[writePos];
        float wetR = delayR[writePos];
        
        delayL[writePos] = inL + wetL * feedback;
        delayR[writePos] = inR + wetR * feedback;
        writePos = (writePos + 1) % delaySamples;
        
        outBuffer.setSample(0, n, inL + wetL * 0.5f);
        outBuffer.setSample(1, n, inR + wetR * 0.5f);
    }

    // Write WAV
    File outputFile("/Users/shind/Documents/GitHub/Composer/test_output/simple_test.wav");
    outputFile.deleteFile();
    
    WavAudioFormat wavFormat;
    std::unique_ptr<AudioFormatWriter> writer(wavFormat.createWriterFor(
        new FileOutputStream(outputFile),
        sampleRate,
        numChannels,
        24,
        {},
        0
    ));
    
    if (writer)
    {
        writer->writeFromAudioSampleBuffer(outBuffer, 0, numSamples);
        std::cout << "SUCCESS: Wrote " << outputFile.getFullPathName() << std::endl;
        return 0;
    }
    std::cout << "FAILED" << std::endl;
    return 1;
}
