#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

class OutputGainBlock
{
public:
    void prepare (double, int, int) {}
    void reset() {}

    void setParameters (float newGain, bool shouldBypass)
    {
        gain = newGain;
        bypassed = shouldBypass;
    }

    void process (juce::AudioBuffer<float>& buffer) const
    {
        if (bypassed)
            return;

        buffer.applyGain (gain);
    }

private:
    float gain = 1.0f;
    bool bypassed = false;
};
