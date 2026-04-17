#include "PluginParameters.h"

PluginParameters::PluginParameters (juce::AudioProcessor& processor)
    : apvts (processor, nullptr, "PARAMETERS", createParameterLayout())
{
    rawParameters.inputGain = apvts.getRawParameterValue (inputGainId);
    rawParameters.filterLowHz = apvts.getRawParameterValue (filterLowHzId);
    rawParameters.filterHighHz = apvts.getRawParameterValue (filterHighHzId);
    rawParameters.filterSlope = apvts.getRawParameterValue (filterSlopeId);
    rawParameters.filterMode = apvts.getRawParameterValue (filterModeId);
    rawParameters.lossMode = apvts.getRawParameterValue (lossModeId);
    rawParameters.lossAmount = apvts.getRawParameterValue (lossAmountId);
    rawParameters.lossSpeed = apvts.getRawParameterValue (lossSpeedId);
    rawParameters.jitterDepth = apvts.getRawParameterValue (jitterDepthId);
    rawParameters.preEchoBloom = apvts.getRawParameterValue (preEchoBloomId);
    rawParameters.lossGain = apvts.getRawParameterValue (lossGainId);
    rawParameters.weightingMode = apvts.getRawParameterValue (weightingModeId);
    rawParameters.stereoMode = apvts.getRawParameterValue (stereoModeId);
    rawParameters.autoGain = apvts.getRawParameterValue (autoGainId);
    rawParameters.gateThreshold = apvts.getRawParameterValue (gateThresholdId);
    rawParameters.mix = apvts.getRawParameterValue (mixId);
    rawParameters.bypassInputGain = apvts.getRawParameterValue (bypassInputGainId);
    rawParameters.bypassFilter = apvts.getRawParameterValue (bypassFilterId);
    rawParameters.bypassLossEngine = apvts.getRawParameterValue (bypassLossEngineId);
    rawParameters.bypassOutputStage = apvts.getRawParameterValue (bypassOutputStageId);
}

DegradationSettings PluginParameters::snapshot() const
{
    DegradationSettings settings;
    settings.inputGain = rawParameters.inputGain->load();
    settings.filterLowHz = rawParameters.filterLowHz->load();
    settings.filterHighHz = rawParameters.filterHighHz->load();
    settings.filterSlope = static_cast<FilterSlope> (juce::roundToInt (rawParameters.filterSlope->load()));
    settings.filterMode = static_cast<FilterMode> (juce::roundToInt (rawParameters.filterMode->load()));
    settings.lossMode = static_cast<LossMode> (juce::roundToInt (rawParameters.lossMode->load()));
    settings.lossAmount = rawParameters.lossAmount->load();
    settings.lossSpeed = rawParameters.lossSpeed->load();
    settings.jitterDepth = rawParameters.jitterDepth->load();
    settings.preEchoBloom = rawParameters.preEchoBloom->load();
    settings.lossGainDb = rawParameters.lossGain->load();
    settings.weightingMode = static_cast<WeightingMode> (juce::roundToInt (rawParameters.weightingMode->load()));
    settings.stereoMode = static_cast<StereoMode> (juce::roundToInt (rawParameters.stereoMode->load()));
    settings.autoGain = rawParameters.autoGain->load();
    settings.gateThresholdDb = rawParameters.gateThreshold->load();
    settings.mix = rawParameters.mix->load();
    settings.bypassInputGain = rawParameters.bypassInputGain->load() >= 0.5f;
    settings.bypassFilter = rawParameters.bypassFilter->load() >= 0.5f;
    settings.bypassLossEngine = rawParameters.bypassLossEngine->load() >= 0.5f;
    settings.bypassOutputStage = rawParameters.bypassOutputStage->load() >= 0.5f;
    DegradationParameters::clampSettings (settings);
    return settings;
}

juce::AudioProcessorValueTreeState::ParameterLayout PluginParameters::createParameterLayout()
{
    using Parameter = juce::AudioProcessorValueTreeState::Parameter;
    using Attributes = juce::AudioProcessorValueTreeStateParameterAttributes;

    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    auto addFloat = [&layout] (const DegradationParameters::FloatParameterSpec& spec)
    {
        layout.add (std::make_unique<Parameter> (juce::ParameterID { spec.id, 1 },
                                                 spec.fullName,
                                                 spec.range,
                                                 spec.defaultValue,
                                                 Attributes().withStringFromValueFunction (spec.stringFromValue)));
    };

    auto addChoice = [&layout] (const DegradationParameters::ChoiceParameterSpec& spec)
    {
        layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { spec.id, 1 },
                                                                  spec.fullName,
                                                                  spec.choices,
                                                                  spec.defaultIndex));
    };

    auto addBool = [&layout] (const DegradationParameters::ToggleParameterSpec& spec)
    {
        layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { spec.id, 1 },
                                                                spec.fullName,
                                                                spec.defaultValue,
                                                                juce::AudioParameterBoolAttributes().withStringFromValueFunction (DegradationParameters::formatToggle)));
    };

    for (const auto* spec : DegradationParameters::floatParameters())
        addFloat (*spec);

    for (const auto* spec : DegradationParameters::choiceParameters())
        addChoice (*spec);

    for (const auto* spec : DegradationParameters::bypassParameters())
        addBool (*spec);

    return layout;
}
