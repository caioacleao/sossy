#pragma once

#include <JuceHeader.h>

#include "DegradationParameters.h"
#include "../dsp/DegradationSettings.h"

class PluginParameters
{
public:
    PluginParameters (juce::AudioProcessor& processor);

    juce::AudioProcessorValueTreeState& getState() noexcept { return apvts; }
    const juce::AudioProcessorValueTreeState& getState() const noexcept { return apvts; }

    DegradationSettings snapshot() const;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    static constexpr auto inputGainId = DegradationParameters::Ids::inputGain;
    static constexpr auto filterLowHzId = DegradationParameters::Ids::filterLowHz;
    static constexpr auto filterHighHzId = DegradationParameters::Ids::filterHighHz;
    static constexpr auto filterSlopeId = DegradationParameters::Ids::filterSlope;
    static constexpr auto filterModeId = DegradationParameters::Ids::filterMode;
    static constexpr auto lossModeId = DegradationParameters::Ids::lossMode;
    static constexpr auto lossAmountId = DegradationParameters::Ids::lossAmount;
    static constexpr auto lossSpeedId = DegradationParameters::Ids::lossSpeed;
    static constexpr auto jitterDepthId = DegradationParameters::Ids::jitterDepth;
    static constexpr auto preEchoBloomId = DegradationParameters::Ids::preEchoBloom;
    static constexpr auto lossGainId = DegradationParameters::Ids::lossGain;
    static constexpr auto weightingModeId = DegradationParameters::Ids::weightingMode;
    static constexpr auto stereoModeId = DegradationParameters::Ids::stereoMode;
    static constexpr auto autoGainId = DegradationParameters::Ids::autoGain;
    static constexpr auto gateThresholdId = DegradationParameters::Ids::gateThreshold;
    static constexpr auto mixId = DegradationParameters::Ids::mix;
    static constexpr auto bypassInputGainId = DegradationParameters::Ids::bypassInputGain;
    static constexpr auto bypassFilterId = DegradationParameters::Ids::bypassFilter;
    static constexpr auto bypassLossEngineId = DegradationParameters::Ids::bypassLossEngine;
    static constexpr auto bypassOutputStageId = DegradationParameters::Ids::bypassOutputStage;

private:
    struct RawParameters
    {
        std::atomic<float>* inputGain = nullptr;
        std::atomic<float>* filterLowHz = nullptr;
        std::atomic<float>* filterHighHz = nullptr;
        std::atomic<float>* filterSlope = nullptr;
        std::atomic<float>* filterMode = nullptr;
        std::atomic<float>* lossMode = nullptr;
        std::atomic<float>* lossAmount = nullptr;
        std::atomic<float>* lossSpeed = nullptr;
        std::atomic<float>* jitterDepth = nullptr;
        std::atomic<float>* preEchoBloom = nullptr;
        std::atomic<float>* lossGain = nullptr;
        std::atomic<float>* weightingMode = nullptr;
        std::atomic<float>* stereoMode = nullptr;
        std::atomic<float>* autoGain = nullptr;
        std::atomic<float>* gateThreshold = nullptr;
        std::atomic<float>* mix = nullptr;
        std::atomic<float>* bypassInputGain = nullptr;
        std::atomic<float>* bypassFilter = nullptr;
        std::atomic<float>* bypassLossEngine = nullptr;
        std::atomic<float>* bypassOutputStage = nullptr;
    };

    juce::AudioProcessorValueTreeState apvts;
    RawParameters rawParameters;
};
