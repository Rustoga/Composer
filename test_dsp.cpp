#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include "Source/DSP/VocalPreProcessor.h"
#include "Source/DSP/DelayEngine.h"
#include "Source/DSP/ShimmerReverb.h"
#include "Source/DSP/StereoLooper.h"
#include "Source/DSP/RoutingMatrix.h"
#include "Source/DSP/SpectralCrossSynthesis.h"
#include "Source/DSP/EnvelopeGranularEngine.h"
#include "Source/DSP/FormantShifter.h"

using namespace OceanVoice;

int main()
{
    const double sampleRate = 44100.0;
    const int durationSec = 10;
    const int numSamples = static_cast<int>(sampleRate * durationSec);
    const int numChannels = 2;

    // Create test buffer with vocal-like signal (sine sweep + noise)
    juce::AudioBuffer<float> buffer(numChannels, numSamples);
    buffer.clear();

    // Generate test signal: sine sweep + noise burst (simulates vocal)
    for (int ch = 0; ch < numChannels; ++ch)
    {
        float* data = buffer.getWritePointer(ch);
        for (int n = 0; n < numSamples; ++n)
        {
            float t = static_cast<float>(n) / sampleRate;
            
            // Vocal-like: fundamental + formants
            float fundamental = std::sin(2.0f * juce::MathConstants<float>::pi * 110.0f * t); // A2
            float formant1 = 0.5f * std::sin(2.0f * juce::MathConstants<float>::pi * 800.0f * t);
            float formant2 = 0.3f * std::sin(2.0f * juce::MathConstants<float>::pi * 2400.0f * t);
            
            // Add some noise for breathiness
            float noise = 0.05f * (static_cast<float>(rand()) / RAND_MAX * 2.0f - 1.0f);
            
            // Envelope: attack, sustain, release
            float env = 1.0f;
            if (t < 0.1f) env = t / 0.1f;  // 100ms attack
            if (t > 8.0f) env = (10.0f - t) / 2.0f;  // 2s release
            
            data[n] = (fundamental + formant1 + formant2 + noise) * env * 0.3f;
        }
    }

    juce::dsp::ProcessSpec spec{sampleRate, static_cast<juce::uint32>(512), 2};

    // Initialize DSP chain
    VocalPreProcessor vocalPre;
    vocalPre.prepare(spec);
    vocalPre.setParameters(95.0f, 0.4f, 0.55f); // HPF 95Hz, Comp 40%, DeEss 55%

    DelayEngine delayA;
    delayA.prepare(spec);
    delayA.setParameters(DelayEngine::DelayMode::Tape, 0.48f, 0.42f, 0.6f, false, 0.28f, true, false, 0.5f, 0.5f);
    delayA.setSubdivision(14); // Free-sync
    delayA.setTempoBpm(120.0f);

    DelayEngine delayB;
    delayB.prepare(spec);
    delayB.setParameters(DelayEngine::DelayMode::TriMod, 0.71f, 0.48f, 0.55f, false, 0.35f, true, false, 0.5f, 0.5f);
    delayB.setSubdivision(14);
    delayB.setTempoBpm(120.0f);

    ShimmerReverb reverb;
    reverb.prepare(spec);
    reverb.setParameters(ShimmerReverb::ReverbMode::Hall, 65.0f, 0.65f, 0.32f, 0.75f, true, 0.45f, false, 0.5f, 0.5f);

    StereoLooper looper;
    looper.prepare(spec);

    RoutingMatrix routing;
    routing.prepare(spec);
    std::array<RoutingMatrix::BlockID, RoutingMatrix::numSlots> order = {
        RoutingMatrix::BlockID::DelayA,
        RoutingMatrix::BlockID::DelayB,
        RoutingMatrix::BlockID::Reverb,
        RoutingMatrix::BlockID::Looper,
        RoutingMatrix::BlockID::Spectral,
        RoutingMatrix::BlockID::Granular,
        RoutingMatrix::BlockID::Formant
    };
    routing.setOrder(order);
    routing.setParallelDelays(false);
    routing.setVocalDucker(0.35f, 220.0f);

    SpectralCrossSynthesis spectral;
    spectral.prepare(spec);
    spectral.setParameters(SpectralCrossSynthesis::TextureMode::GrainCloud, 0.3f, 0.5f, 0.5f, 0.0f);

    EnvelopeGranularEngine granular;
    granular.prepare(spec);
    granular.setParameters(EnvelopeGranularEngine::TextureType::Chains, 0.5f, 0.1f, 1.0f, 0.5f, 0.3f, 0.5f);

    FormantShifter formant;
    formant.prepare(spec);
    formant.setParameters(FormantShifter::Mode::Gender, 3.0f, 0.5f, 1.0f);

    // Process in blocks
    const int blockSize = 512;
    juce::AudioBuffer<float> dryBuffer(2, blockSize);
    
    for (int blockStart = 0; blockStart < numSamples; blockStart += blockSize)
    {
        int blockEnd = juce::jmin(blockStart + blockSize, numSamples);
        int blockSamples = blockEnd - blockStart;
        
        // Extract block
        juce::AudioBuffer<float> blockBuffer(numChannels, blockSamples);
        for (int ch = 0; ch < numChannels; ++ch)
            blockBuffer.copyFrom(ch, 0, buffer, ch, blockStart, blockSamples);

        // Vocal pre-processing
        vocalPre.process(blockBuffer);

        // Save dry for mix
        dryBuffer.setSize(numChannels, blockSamples, false, true, true);
        for (int ch = 0; ch < numChannels; ++ch)
            dryBuffer.copyFrom(ch, 0, blockBuffer, ch, 0, blockSamples);

        // Routing matrix
        routing.setVocalDucker(0.35f, 220.0f);
        routing.process(
            blockBuffer,
            dryBuffer,
            [&](juce::AudioBuffer<float>& b) { delayA.process(b); },
            [&](juce::AudioBuffer<float>& b) { delayB.process(b); },
            [&](juce::AudioBuffer<float>& b) { reverb.process(b); },
            [&](juce::AudioBuffer<float>& b) { looper.process(b); },
            [&](juce::AudioBuffer<float>& b) { spectral.process(b); },
            [&](juce::AudioBuffer<float>& b, const juce::AudioBuffer<float>& sc) { granular.process(b, sc); },
            [&](juce::AudioBuffer<float>& b) { formant.process(b); }
        );

        // Master mix (equal power)
        const float masterMix = 0.6f;
        const float dryGain = std::cos(masterMix * juce::MathConstants<float>::halfPi);
        const float wetGain = std::sin(masterMix * juce::MathConstants<float>::halfPi);
        
        for (int ch = 0; ch < numChannels; ++ch)
        {
            for (int n = 0; n < blockSamples; ++n)
            {
                float dry = dryBuffer.getSample(ch, n);
                float wet = blockBuffer.getSample(ch, n);
                blockBuffer.setSample(ch, n, dry * dryGain + wet * wetGain);
            }
        }

        // Write back
        for (int ch = 0; ch < numChannels; ++ch)
            buffer.copyFrom(ch, blockStart, blockBuffer, ch, 0, blockSamples);
    }

    // Write WAV
    juce::File outputFile("/Users/shind/Documents/GitHub/Composer/test_output/oceanvoice_test.wav");
    outputFile.deleteFile();
    
    juce::WavAudioFormat wavFormat;
    std::unique_ptr<juce::AudioFormatWriter> writer(wavFormat.createWriterFor(
        new juce::FileOutputStream(outputFile),
        sampleRate,
        numChannels,
        24,
        {},
        0
    ));
    
    if (writer)
    {
        writer->writeFromAudioSampleBuffer(buffer, 0, numSamples);
        std::cout << "SUCCESS: Wrote test WAV to " << outputFile.getFullPathName() << std::endl;
        std::cout << "Duration: " << durationSec << "s, Sample Rate: " << sampleRate << ", Channels: " << numChannels << std::endl;
    }
    else
    {
        std::cout << "FAILED: Could not create WAV writer" << std::endl;
        return 1;
    }

    return 0;
}