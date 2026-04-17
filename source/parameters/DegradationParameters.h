#pragma once

#include <array>

#include <juce_core/juce_core.h>

#include "../dsp/DegradationSettings.h"

namespace DegradationParameters
{
struct FloatParameterSpec
{
    const char* id = "";
    const char* shortName = "";
    const char* fullName = "";
    juce::NormalisableRange<float> range;
    float defaultValue = 0.0f;
    juce::String (*stringFromValue) (float, int) = nullptr;
};

struct ChoiceParameterSpec
{
    const char* id = "";
    const char* shortName = "";
    const char* fullName = "";
    juce::StringArray choices;
    int defaultIndex = 0;
};

struct ToggleParameterSpec
{
    const char* id = "";
    const char* shortName = "";
    const char* fullName = "";
    bool defaultValue = false;
};

namespace Ids
{
inline constexpr auto inputGain = "inputGain";
inline constexpr auto filterLowHz = "filterLowHz";
inline constexpr auto filterHighHz = "filterHighHz";
inline constexpr auto filterSlope = "filterSlope";
inline constexpr auto filterMode = "filterMode";
inline constexpr auto lossMode = "lossMode";
inline constexpr auto lossAmount = "lossAmount";
inline constexpr auto lossSpeed = "lossSpeed";
inline constexpr auto jitterDepth = "jitterDepth";
inline constexpr auto preEchoBloom = "preEchoBloom";
inline constexpr auto lossGain = "lossGain";
inline constexpr auto weightingMode = "weightingMode";
inline constexpr auto stereoMode = "stereoMode";
inline constexpr auto autoGain = "autoGain";
inline constexpr auto gateThreshold = "gateThreshold";
inline constexpr auto mix = "mix";
inline constexpr auto bypassInputGain = "bypassInputGain";
inline constexpr auto bypassFilter = "bypassFilter";
inline constexpr auto bypassLossEngine = "bypassLossEngine";
inline constexpr auto bypassOutputStage = "bypassOutputStage";
}

inline juce::String formatLinear (float value, int)
{
    return juce::String (value, 2) + "x";
}

inline juce::String formatHertz (float value, int)
{
    return juce::String (juce::roundToInt (value)) + " Hz";
}

inline juce::String formatPercent (float value, int)
{
    return juce::String (juce::roundToInt (value * 100.0f)) + "%";
}

inline juce::String formatDecibels (float value, int)
{
    return juce::String (value, 1) + " dB";
}

inline juce::String formatToggle (float value, int)
{
    return value >= 0.5f ? "On" : "Off";
}

inline const FloatParameterSpec& inputGain()
{
    static const FloatParameterSpec spec { Ids::inputGain, "Pre", "Pre Gain", { 0.0f, 2.0f }, 1.0f, formatLinear };
    return spec;
}

inline const FloatParameterSpec& filterLowHz()
{
    static const FloatParameterSpec spec { Ids::filterLowHz, "Low", "Filter Low", { 20.0f, 3000.0f, 1.0f, 0.35f }, 20.0f, formatHertz };
    return spec;
}

inline const FloatParameterSpec& filterHighHz()
{
    static const FloatParameterSpec spec { Ids::filterHighHz, "High", "Filter High", { 1000.0f, 20000.0f, 1.0f, 0.35f }, 20000.0f, formatHertz };
    return spec;
}

inline const ChoiceParameterSpec& filterSlope()
{
    static const ChoiceParameterSpec spec { Ids::filterSlope, "Slope", "Filter Slope", { "12 dB", "24 dB", "36 dB", "48 dB" }, 1 };
    return spec;
}

inline const ChoiceParameterSpec& filterMode()
{
    static const ChoiceParameterSpec spec { Ids::filterMode, "Mode", "Filter Mode", { "Norm", "Invert" }, 0 };
    return spec;
}

inline const ChoiceParameterSpec& lossMode()
{
    static const ChoiceParameterSpec spec { Ids::lossMode, "Profile", "Loss Mode", { "Standard", "Portable", "Streaming", "Washed", "Digital Blizzard" }, 0 };
    return spec;
}

inline const FloatParameterSpec& lossAmount()
{
    static const FloatParameterSpec spec { Ids::lossAmount, "Loss", "Loss Amount", { 0.0f, 1.0f }, 0.35f, formatPercent };
    return spec;
}

inline const FloatParameterSpec& lossSpeed()
{
    static const FloatParameterSpec spec { Ids::lossSpeed, "Speed", "Loss Speed", { 0.0f, 1.0f }, 1.0f, formatPercent };
    return spec;
}

inline const FloatParameterSpec& jitterDepth()
{
    static const FloatParameterSpec spec { Ids::jitterDepth, "Jitter", "Jitter Depth", { 0.0f, 1.0f }, 0.0f, formatPercent };
    return spec;
}

inline const FloatParameterSpec& preEchoBloom()
{
    static const FloatParameterSpec spec { Ids::preEchoBloom, "Bloom", "Pre-Echo Bloom", { 0.0f, 1.0f }, 0.0f, formatPercent };
    return spec;
}

inline const FloatParameterSpec& lossGain()
{
    static const FloatParameterSpec spec { Ids::lossGain, "Gain", "Loss Gain", { -12.0f, 12.0f }, 0.0f, formatDecibels };
    return spec;
}

inline const ChoiceParameterSpec& weightingMode()
{
    static const ChoiceParameterSpec spec { Ids::weightingMode, "Weight", "Weighting", { "Perceptual", "Flat" }, 0 };
    return spec;
}

inline const ChoiceParameterSpec& stereoMode()
{
    static const ChoiceParameterSpec spec { Ids::stereoMode, "Stereo", "Stereo Mode", { "Mono", "Linked Stereo", "Dual Mono" }, 1 };
    return spec;
}

inline const FloatParameterSpec& autoGain()
{
    static const FloatParameterSpec spec { Ids::autoGain, "Auto", "Auto Gain", { 0.0f, 1.0f }, 0.5f, formatPercent };
    return spec;
}

inline const FloatParameterSpec& gateThreshold()
{
    static const FloatParameterSpec spec { Ids::gateThreshold, "Gate", "Gate Threshold", { -72.0f, -12.0f }, -36.0f, formatDecibels };
    return spec;
}

inline const FloatParameterSpec& mix()
{
    static const FloatParameterSpec spec { Ids::mix, "Mix", "Mix", { 0.0f, 1.0f }, 1.0f, formatPercent };
    return spec;
}

inline const ToggleParameterSpec& bypassInputGain()
{
    static const ToggleParameterSpec spec { Ids::bypassInputGain, "Input", "Bypass Input", false };
    return spec;
}

inline const ToggleParameterSpec& bypassFilter()
{
    static const ToggleParameterSpec spec { Ids::bypassFilter, "Filter", "Bypass Filter", false };
    return spec;
}

inline const ToggleParameterSpec& bypassLossEngine()
{
    static const ToggleParameterSpec spec { Ids::bypassLossEngine, "Loss", "Bypass Loss", false };
    return spec;
}

inline const ToggleParameterSpec& bypassOutputStage()
{
    static const ToggleParameterSpec spec { Ids::bypassOutputStage, "Output", "Bypass Output Control", false };
    return spec;
}

inline const std::array<const FloatParameterSpec*, 11>& floatParameters()
{
    static const std::array<const FloatParameterSpec*, 11> specs
    {
        &inputGain(),
        &filterLowHz(),
        &filterHighHz(),
        &lossAmount(),
        &lossSpeed(),
        &jitterDepth(),
        &preEchoBloom(),
        &lossGain(),
        &autoGain(),
        &gateThreshold(),
        &mix()
    };

    return specs;
}

inline const std::array<const ChoiceParameterSpec*, 5>& choiceParameters()
{
    static const std::array<const ChoiceParameterSpec*, 5> specs
    {
        &filterSlope(),
        &filterMode(),
        &lossMode(),
        &weightingMode(),
        &stereoMode()
    };

    return specs;
}

inline const std::array<const ToggleParameterSpec*, 4>& bypassParameters()
{
    static const std::array<const ToggleParameterSpec*, 4> specs
    {
        &bypassInputGain(),
        &bypassFilter(),
        &bypassLossEngine(),
        &bypassOutputStage()
    };

    return specs;
}

inline int clampChoiceIndex (int value, int maxIndex)
{
    return juce::jlimit (0, maxIndex, value);
}

inline DegradationSettings defaultSettings()
{
    DegradationSettings settings;
    settings.inputGain = inputGain().defaultValue;
    settings.filterLowHz = filterLowHz().defaultValue;
    settings.filterHighHz = filterHighHz().defaultValue;
    settings.filterSlope = static_cast<FilterSlope> (filterSlope().defaultIndex);
    settings.filterMode = static_cast<FilterMode> (filterMode().defaultIndex);
    settings.lossMode = static_cast<LossMode> (lossMode().defaultIndex);
    settings.lossAmount = lossAmount().defaultValue;
    settings.lossSpeed = lossSpeed().defaultValue;
    settings.jitterDepth = jitterDepth().defaultValue;
    settings.preEchoBloom = preEchoBloom().defaultValue;
    settings.lossGainDb = lossGain().defaultValue;
    settings.weightingMode = static_cast<WeightingMode> (weightingMode().defaultIndex);
    settings.stereoMode = static_cast<StereoMode> (stereoMode().defaultIndex);
    settings.autoGain = autoGain().defaultValue;
    settings.gateThresholdDb = gateThreshold().defaultValue;
    settings.mix = mix().defaultValue;
    settings.bypassInputGain = bypassInputGain().defaultValue;
    settings.bypassFilter = bypassFilter().defaultValue;
    settings.bypassLossEngine = bypassLossEngine().defaultValue;
    settings.bypassOutputStage = bypassOutputStage().defaultValue;
    return settings;
}

inline void clampSettings (DegradationSettings& settings)
{
    settings.inputGain = inputGain().range.snapToLegalValue (settings.inputGain);
    settings.filterLowHz = filterLowHz().range.snapToLegalValue (settings.filterLowHz);
    settings.filterHighHz = filterHighHz().range.snapToLegalValue (settings.filterHighHz);
    settings.lossAmount = lossAmount().range.snapToLegalValue (settings.lossAmount);
    settings.lossSpeed = lossSpeed().range.snapToLegalValue (settings.lossSpeed);
    settings.jitterDepth = jitterDepth().range.snapToLegalValue (settings.jitterDepth);
    settings.preEchoBloom = preEchoBloom().range.snapToLegalValue (settings.preEchoBloom);
    settings.lossGainDb = lossGain().range.snapToLegalValue (settings.lossGainDb);
    settings.autoGain = autoGain().range.snapToLegalValue (settings.autoGain);
    settings.gateThresholdDb = gateThreshold().range.snapToLegalValue (settings.gateThresholdDb);
    settings.mix = mix().range.snapToLegalValue (settings.mix);
    settings.filterHighHz = juce::jlimit (settings.filterLowHz + 100.0f, filterHighHz().range.end, settings.filterHighHz);
    settings.filterSlope = static_cast<FilterSlope> (clampChoiceIndex (static_cast<int> (settings.filterSlope),
                                                                       static_cast<int> (filterSlope().choices.size()) - 1));
    settings.filterMode = static_cast<FilterMode> (clampChoiceIndex (static_cast<int> (settings.filterMode),
                                                                     static_cast<int> (filterMode().choices.size()) - 1));
    settings.lossMode = static_cast<LossMode> (clampChoiceIndex (static_cast<int> (settings.lossMode),
                                                                 static_cast<int> (lossMode().choices.size()) - 1));
    settings.weightingMode = static_cast<WeightingMode> (clampChoiceIndex (static_cast<int> (settings.weightingMode),
                                                                           static_cast<int> (weightingMode().choices.size()) - 1));
    settings.stereoMode = static_cast<StereoMode> (clampChoiceIndex (static_cast<int> (settings.stereoMode),
                                                                     static_cast<int> (stereoMode().choices.size()) - 1));
}
}
