#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

class FinalLimiterBlock
{
public:
    void prepare (double sampleRate, int maxBlockSize, int numChannels)
    {
        juce::dsp::ProcessSpec spec
        {
            sampleRate,
            static_cast<juce::uint32> (juce::jmax (1, maxBlockSize)),
            static_cast<juce::uint32> (juce::jmax (1, numChannels))
        };

        limiter.prepare (spec);
        limiter.setThreshold (-1.0f);
        limiter.setRelease (80.0f);
        limiter.reset();
    }

    void reset()
    {
        limiter.reset();
    }

    void setBypassed (bool shouldBypass)
    {
        bypassed = shouldBypass;
    }

    void process (juce::AudioBuffer<float>& buffer)
    {
        if (bypassed)
            return;

        juce::dsp::AudioBlock<float> block (buffer);
        juce::dsp::ProcessContextReplacing<float> context (block);
        limiter.process (context);
    }

private:
    juce::dsp::Limiter<float> limiter;
    bool bypassed = true;
};
