#pragma once

#include <cmath>

#include <juce_audio_basics/juce_audio_basics.h>

class MixBlock
{
public:
    void prepare (double, int, int) {}
    void reset() {}

    void setParameters (float newMix, bool shouldBypass)
    {
        mix = juce::jlimit (0.0f, 1.0f, newMix);
        bypassed = shouldBypass;
    }

    void process (juce::AudioBuffer<float>& wetBuffer, const juce::AudioBuffer<float>& dryBuffer) const
    {
        if (bypassed)
            return;

        const auto clampedMix = juce::jlimit (0.0f, 1.0f, mix);
        const auto angle = clampedMix * juce::MathConstants<float>::halfPi;
        auto dryGain = std::cos (angle);
        auto wetGain = std::sin (angle);
        const auto correlatedCompensation = 1.0f / juce::jmax (1.0f, dryGain + wetGain);
        dryGain *= correlatedCompensation;
        wetGain *= correlatedCompensation;

        for (int channel = 0; channel < wetBuffer.getNumChannels(); ++channel)
        {
            wetBuffer.applyGain (channel, 0, wetBuffer.getNumSamples(), wetGain);
            wetBuffer.addFrom (channel, 0, dryBuffer, channel, 0, wetBuffer.getNumSamples(), dryGain);
        }
    }

private:
    float mix = 0.7f;
    bool bypassed = false;
};
