#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include <juce_core/juce_core.h>
#include <iostream>
#include <cmath>
#include <fstream>
#include <array>

#include "PluginProcessor.h"
#include "DSP/DelayEngine.h"
#include "DSP/ShimmerReverb.h"
#include "DSP/RoutingMatrix.h"
#include "DSP/VocalPreProcessor.h"
#include "DSP/StereoLooper.h"

using namespace juce;

int main (int argc, char** argv)
{
    if (argc < 3)
    {
        std::cerr << "Usage: OceanVoiceTest <input.wav> <output.wav>" << std::endl;
        return 1;
    }

    File inputFile (argv[1]);
    File outputFile (argv[2]);

    if (!inputFile.existsAsFile())
    {
        std::cerr << "Input file not found: " << inputFile.getFullPathName() << std::endl;
        return 1;
    }

    // --- Load input WAV ---
    AudioFormatManager formatManager;
    formatManager.registerBasicFormats();

    std::unique_ptr<AudioFormatReader> reader (formatManager.createReaderFor (inputFile));
    if (!reader)
    {
        std::cerr << "Could not read input file" << std::endl;
        return 1;
    }

    const int numChannels = reader->numChannels;
    const int totalSamples = reader->lengthInSamples;
    const double sampleRate = reader->sampleRate;

    std::cout << "Input: " << numChannels << " ch, " << totalSamples << " samples, "
              << sampleRate << " Hz" << std::endl;

    AudioBuffer<float> inputBuffer (numChannels, totalSamples);
    reader->read (&inputBuffer, 0, totalSamples, 0, true, true);

    // --- Create and prepare plugin ---
    OceanVoice::PluginProcessor processor;

    dsp::ProcessSpec spec { sampleRate, (uint32) 512, (uint32) numChannels };
    processor.prepareToPlay (sampleRate, 512);

    // Load preset if specified
    if (argc >= 4)
    {
        int presetIdx = std::atoi (argv[3]);
        processor.setCurrentProgram (presetIdx);
        std::cout << "Preset: " << presetIdx << " - " << processor.getProgramName (presetIdx) << std::endl;
    }
    else
    {
        std::cout << "Preset: 0 - " << processor.getProgramName (0) << std::endl;
    }

    // --- Process in blocks ---
    AudioBuffer<float> outputBuffer (numChannels, totalSamples);
    outputBuffer.clear();

    const int blockSize = 512;
    int samplesProcessed = 0;

    while (samplesProcessed < totalSamples)
    {
        const int samplesThisBlock = std::min (blockSize, totalSamples - samplesProcessed);

        // Copy input block
        AudioBuffer<float> block (numChannels, samplesThisBlock);
        for (int ch = 0; ch < numChannels; ++ch)
            block.copyFrom (ch, 0, inputBuffer, ch, samplesProcessed, samplesThisBlock);

        // Process
        MidiBuffer midi;
        processor.processBlock (block, midi);

        // Copy to output
        for (int ch = 0; ch < numChannels; ++ch)
            outputBuffer.copyFrom (ch, samplesProcessed, block, ch, 0, samplesThisBlock);

        samplesProcessed += samplesThisBlock;
    }

    processor.releaseResources();

    // --- Compute stats ---
    auto computeRMS = [] (const AudioBuffer<float>& buf) -> float {
        float sum = 0.0f;
        int count = 0;
        for (int ch = 0; ch < buf.getNumChannels(); ++ch)
            for (int i = 0; i < buf.getNumSamples(); ++i) {
                sum += buf.getSample (ch, i) * buf.getSample (ch, i);
                count++;
            }
        return count > 0 ? std::sqrt (sum / count) : 0.0f;
    };

    auto computePeak = [] (const AudioBuffer<float>& buf) -> float {
        float peak = 0.0f;
        for (int ch = 0; ch < buf.getNumChannels(); ++ch)
            for (int i = 0; i < buf.getNumSamples(); ++i)
                peak = std::max (peak, std::abs (buf.getSample (ch, i)));
        return peak;
    };

    float inRMS = computeRMS (inputBuffer);
    float outRMS = computeRMS (outputBuffer);
    float inPeak = computePeak (inputBuffer);
    float outPeak = computePeak (outputBuffer);

    std::cout << "\n--- Results ---" << std::endl;
    std::cout << "Input  RMS: " << inRMS << "  Peak: " << inPeak << std::endl;
    std::cout << "Output RMS: " << outRMS << "  Peak: " << outPeak << std::endl;
    std::cout << "RMS change: " << ((outRMS - inRMS) / inRMS * 100.0f) << "%" << std::endl;
    std::cout << "Peak change: " << ((outPeak - inPeak) / inPeak * 100.0f) << "%" << std::endl;

    bool changed = std::abs (outRMS - inRMS) > 0.001f || std::abs (outPeak - inPeak) > 0.001f;
    std::cout << "Audio CHANGED by effect: " << (changed ? "YES" : "NO") << std::endl;

    // --- Write output WAV ---
    WavAudioFormat wavFormat;
    std::unique_ptr<FileOutputStream> fileStream (outputFile.createOutputStream());
    std::unique_ptr<AudioFormatWriter> writer (wavFormat.createWriterFor (
        fileStream.get(), sampleRate, (uint32) numChannels, 16, {}, 0));

    if (writer)
    {
        // Write samples manually using int32 via const int**
        std::array<int, 8> intSamples {};
        const int* channelPtrs[8] = { nullptr };
        for (int i = 0; i < totalSamples; ++i)
        {
            for (int ch = 0; ch < numChannels; ++ch)
            {
                float s = outputBuffer.getSample (ch, i);
                intSamples[ch] = static_cast<int> (s * 2147483647.0f);
                channelPtrs[ch] = &intSamples[ch];
            }
            writer->write (channelPtrs, 1);
        }
        std::cout << "\nOutput written to: " << outputFile.getFullPathName() << std::endl;
    }
    else
    {
        std::cerr << "Could not write output file" << std::endl;
        return 1;
    }

    return changed ? 0 : 1;
}
