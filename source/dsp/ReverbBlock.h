#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

class ReverbBlock
{
public:
    void prepare (double sampleRate, int maxBlockSize, int numChannels)
    {
        juce::dsp::ProcessSpec spec
        {
            sampleRate,
            static_cast<juce::uint32> (maxBlockSize),
            static_cast<juce::uint32> (juce::jmax (1, numChannels))
        };

        reverb.prepare (spec);
        reverb.reset();
        updateParameters();
    }

    void reset()
    {
        reverb.reset();
    }

    void setParameters (float newReverbAmount, bool shouldBypass)
    {
        amount = juce::jlimit (0.0f, 1.0f, newReverbAmount);
        bypassed = shouldBypass;
        updateParameters();
    }

    void process (juce::AudioBuffer<float>& buffer)
    {
        juce::dsp::AudioBlock<float> block (buffer);
        juce::dsp::ProcessContextReplacing<float> context (block);
        context.isBypassed = bypassed;
        reverb.process (context);
    }

private:
    void updateParameters()
    {
        juce::dsp::Reverb::Parameters parameters;
        const auto shapedAmount = juce::jlimit (0.0f, 1.0f, amount * 0.75f + amount * amount * 0.25f);
        parameters.roomSize = juce::jmap (shapedAmount, 0.25f, 0.92f);
        parameters.wetLevel = juce::jmap (shapedAmount, 0.03f, 0.78f);
        parameters.dryLevel = juce::jmap (shapedAmount, 1.0f, 0.62f);
        parameters.damping = juce::jmap (shapedAmount, 0.10f, 0.72f);
        parameters.width = 1.0f;
        parameters.freezeMode = 0.0f;
        reverb.setParameters (parameters);
    }

    juce::dsp::Reverb reverb;
    float amount = 0.20f;
    bool bypassed = false;
};
