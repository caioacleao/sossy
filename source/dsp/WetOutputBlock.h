#pragma once

#include <cmath>
#include <vector>

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

class WetOutputBlock
{
public:
    void prepare (double, int, int numChannels)
    {
        const auto channels = static_cast<size_t> (juce::jmax (1, numChannels));
        channelState.assign (channels, {});
        reset();
    }

    void reset()
    {
        for (auto& state : channelState)
            state = {};
    }

    void setParameters (float newLossGainDb,
                        float newAutoGain,
                        float newGateThresholdDb,
                        bool shouldBypass)
    {
        lossGainDb = juce::jlimit (-12.0f, 12.0f, newLossGainDb);
        autoGainAmount = juce::jlimit (0.0f, 1.0f, newAutoGain);
        gateThresholdDb = juce::jlimit (-72.0f, -12.0f, newGateThresholdDb);
        bypassed = shouldBypass;
    }

    void process (juce::AudioBuffer<float>& buffer)
    {
        if (bypassed)
            return;

        const auto referenceRms = computeBufferRms (buffer);
        const auto lossGainLinear = juce::Decibels::decibelsToGain (lossGainDb);
        buffer.applyGain (lossGainLinear);

        const auto wetRms = computeBufferRms (buffer);
        const auto compensationTarget = wetRms > 1.0e-6f ? referenceRms / wetRms : 1.0f;
        const auto compensationBlend = juce::jmap (autoGainAmount, 1.0f, compensationTarget);

        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            auto& state = channelState[static_cast<size_t> (channel)];
            auto* samples = buffer.getWritePointer (channel);

            state.autoGain += (compensationBlend - state.autoGain) * 0.04f;

            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            {
                auto processed = samples[sample] * state.autoGain;
                const auto squared = processed * processed;
                state.detector += (squared - state.detector) * 0.012f;

                const auto detectorDb = juce::Decibels::gainToDecibels (std::sqrt (state.detector) + 1.0e-7f, -120.0f);
                auto gateTarget = 1.0f;

                if (detectorDb < gateThresholdDb)
                {
                    const auto openWindow = juce::jlimit (0.0f, 1.0f, (detectorDb - (gateThresholdDb - 18.0f)) / 18.0f);
                    gateTarget = openWindow * openWindow * (3.0f - 2.0f * openWindow);
                }
                else
                {
                    state.holdSamples = holdDurationSamples;
                }

                if (detectorDb < gateThresholdDb && state.holdSamples > 0)
                {
                    --state.holdSamples;
                    gateTarget = 1.0f;
                }

                const auto smoothing = gateTarget > state.gateGain ? 0.16f : 0.035f;
                state.gateGain += (gateTarget - state.gateGain) * smoothing;
                processed *= state.gateGain;
                samples[sample] = std::tanh (processed * 0.92f);
            }
        }
    }

private:
    struct ChannelState
    {
        float autoGain = 1.0f;
        float detector = 0.0f;
        float gateGain = 1.0f;
        int holdSamples = 0;
    };

    static constexpr int holdDurationSamples = 2400;

    static float computeBufferRms (const juce::AudioBuffer<float>& buffer)
    {
        double sumSquares = 0.0;
        std::int64_t sampleCount = 0;

        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            const auto* samples = buffer.getReadPointer (channel);

            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            {
                const auto value = static_cast<double> (samples[sample]);
                sumSquares += value * value;
            }

            sampleCount += buffer.getNumSamples();
        }

        if (sampleCount <= 0)
            return 0.0f;

        return static_cast<float> (std::sqrt (sumSquares / static_cast<double> (sampleCount)));
    }

    std::vector<ChannelState> channelState;
    float lossGainDb = 0.0f;
    float autoGainAmount = 0.5f;
    float gateThresholdDb = -36.0f;
    bool bypassed = false;
};
