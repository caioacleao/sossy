#pragma once

#include <array>
#include <vector>

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

#include "DegradationSettings.h"

class BandLimitBlock
{
public:
    void prepare (double newSampleRate, int maxBlockSize, int numChannels)
    {
        sampleRate = juce::jmax (1.0, newSampleRate);
        maximumBlockSize = juce::jmax (1, maxBlockSize);
        const auto channelCount = static_cast<size_t> (juce::jmax (1, numChannels));
        filters.clear();
        filters.resize (channelCount);
        filteredBuffer.setSize (static_cast<int> (channelCount), maximumBlockSize, false, true, true);
        updateCoefficients();
        reset();
    }

    void reset()
    {
        for (auto& channelFilters : filters)
        {
            for (auto& filter : channelFilters.highPass)
                filter.reset();

            for (auto& filter : channelFilters.lowPass)
                filter.reset();
        }

        filteredBuffer.clear();
    }

    void setParameters (float newLowCutHz,
                        float newHighCutHz,
                        FilterSlope newSlope,
                        FilterMode newMode,
                        bool shouldBypass)
    {
        lowCutHz = juce::jlimit (20.0f, 3000.0f, newLowCutHz);
        highCutHz = juce::jlimit (lowCutHz + 100.0f, 20000.0f, newHighCutHz);
        slope = newSlope;
        mode = newMode;
        bypassed = shouldBypass;
        updateCoefficients();
    }

    void split (const juce::AudioBuffer<float>& inputBuffer,
                juce::AudioBuffer<float>& selectedBuffer,
                juce::AudioBuffer<float>& residualBuffer)
    {
        selectedBuffer.makeCopyOf (inputBuffer, true);
        residualBuffer.setSize (inputBuffer.getNumChannels(), inputBuffer.getNumSamples(), false, true, true);
        residualBuffer.clear();

        if (bypassed)
            return;

        ensureFilteredBufferSize (inputBuffer.getNumChannels(), inputBuffer.getNumSamples());
        filteredBuffer.makeCopyOf (inputBuffer, true);

        const auto activeStages = getActiveStages();

        for (int channel = 0; channel < filteredBuffer.getNumChannels(); ++channel)
        {
            auto* samples = filteredBuffer.getWritePointer (channel);
            auto& channelFilters = filters[static_cast<size_t> (channel)];

            for (int sample = 0; sample < filteredBuffer.getNumSamples(); ++sample)
            {
                auto filteredSample = samples[sample];

                for (int stage = 0; stage < activeStages; ++stage)
                {
                    filteredSample = channelFilters.highPass[static_cast<size_t> (stage)].processSample (filteredSample);
                    filteredSample = channelFilters.lowPass[static_cast<size_t> (stage)].processSample (filteredSample);
                }

                samples[sample] = filteredSample;
            }
        }

        selectedBuffer.makeCopyOf (filteredBuffer, true);
        residualBuffer.makeCopyOf (inputBuffer, true);

        for (int channel = 0; channel < residualBuffer.getNumChannels(); ++channel)
            residualBuffer.addFrom (channel, 0, selectedBuffer, channel, 0, residualBuffer.getNumSamples(), -1.0f);

        if (mode == FilterMode::invert)
            std::swap (selectedBuffer, residualBuffer);
    }

private:
    using Filter = juce::dsp::IIR::Filter<float>;

    struct ChannelFilters
    {
        std::array<Filter, 4> highPass;
        std::array<Filter, 4> lowPass;
    };

    int getActiveStages() const
    {
        switch (slope)
        {
            case FilterSlope::db12: return 1;
            case FilterSlope::db24: return 2;
            case FilterSlope::db36: return 3;
            case FilterSlope::db48: return 4;
        }

        return 2;
    }

    void ensureFilteredBufferSize (int numChannels, int numSamples)
    {
        if (filteredBuffer.getNumChannels() == numChannels && filteredBuffer.getNumSamples() >= numSamples)
            return;

        filteredBuffer.setSize (numChannels, juce::jmax (numSamples, maximumBlockSize), false, true, true);
    }

    void updateCoefficients()
    {
        if (sampleRate <= 0.0)
            return;

        const auto highPassState = juce::dsp::IIR::Coefficients<float>::makeHighPass (sampleRate, lowCutHz);
        const auto lowPassState = juce::dsp::IIR::Coefficients<float>::makeLowPass (sampleRate, highCutHz);

        for (auto& channelFilters : filters)
        {
            for (auto& filter : channelFilters.highPass)
                filter.coefficients = highPassState;

            for (auto& filter : channelFilters.lowPass)
                filter.coefficients = lowPassState;
        }
    }

    std::vector<ChannelFilters> filters;
    juce::AudioBuffer<float> filteredBuffer;
    double sampleRate = 44100.0;
    int maximumBlockSize = 512;
    float lowCutHz = 20.0f;
    float highCutHz = 20000.0f;
    FilterSlope slope = FilterSlope::db24;
    FilterMode mode = FilterMode::norm;
    bool bypassed = false;
};
