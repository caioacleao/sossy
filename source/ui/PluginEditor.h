#pragma once

#include <JuceHeader.h>

#include "../PluginProcessor.h"

class AudioPluginAudioProcessorEditor final : public juce::AudioProcessorEditor
{
public:
    explicit AudioPluginAudioProcessorEditor (AudioPluginAudioProcessor&);
    ~AudioPluginAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class KnobWithLabel final : public juce::Component
    {
    public:
        explicit KnobWithLabel (juce::String text);
        void resized() override;

        juce::Slider slider;
        juce::Label label;
    };

    class ComboWithLabel final : public juce::Component
    {
    public:
        explicit ComboWithLabel (juce::String text);
        void resized() override;

        juce::ComboBox combo;
        juce::Label label;
    };

    void configureSlider (KnobWithLabel& knob);
    void configureCombo (ComboWithLabel& combo);
    void configureBypassButton (juce::ToggleButton& button);
    void applyPreset (int presetIndex);

    AudioPluginAudioProcessor& processorRef;

    ComboWithLabel presetBox { "Preset" };

    KnobWithLabel inputGainKnob { "Pre" };
    KnobWithLabel filterLowKnob { "Low" };
    KnobWithLabel filterHighKnob { "High" };
    ComboWithLabel filterSlopeBox { "Slope" };
    ComboWithLabel filterModeBox { "Mode" };

    ComboWithLabel lossModeBox { "Profile" };
    KnobWithLabel lossKnob { "Loss" };
    KnobWithLabel speedKnob { "Speed" };
    KnobWithLabel jitterKnob { "Jitter" };
    KnobWithLabel bloomKnob { "Bloom" };
    KnobWithLabel lossGainKnob { "Gain" };
    ComboWithLabel weightingBox { "Weighting" };
    ComboWithLabel stereoBox { "Stereo" };

    KnobWithLabel autoGainKnob { "Auto" };
    KnobWithLabel gateKnob { "Gate" };
    KnobWithLabel mixKnob { "Mix" };

    juce::ToggleButton bypassInputButton { "Input" };
    juce::ToggleButton bypassFilterButton { "Filter" };
    juce::ToggleButton bypassLossButton { "Loss" };
    juce::ToggleButton bypassOutputButton { "Output" };

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    std::unique_ptr<SliderAttachment> inputGainAttachment;
    std::unique_ptr<SliderAttachment> filterLowAttachment;
    std::unique_ptr<SliderAttachment> filterHighAttachment;
    std::unique_ptr<SliderAttachment> lossAttachment;
    std::unique_ptr<SliderAttachment> speedAttachment;
    std::unique_ptr<SliderAttachment> jitterAttachment;
    std::unique_ptr<SliderAttachment> bloomAttachment;
    std::unique_ptr<SliderAttachment> lossGainAttachment;
    std::unique_ptr<SliderAttachment> autoGainAttachment;
    std::unique_ptr<SliderAttachment> gateAttachment;
    std::unique_ptr<SliderAttachment> mixAttachment;

    std::unique_ptr<ComboAttachment> filterSlopeAttachment;
    std::unique_ptr<ComboAttachment> filterModeAttachment;
    std::unique_ptr<ComboAttachment> lossModeAttachment;
    std::unique_ptr<ComboAttachment> weightingAttachment;
    std::unique_ptr<ComboAttachment> stereoAttachment;

    std::unique_ptr<ButtonAttachment> bypassInputAttachment;
    std::unique_ptr<ButtonAttachment> bypassFilterAttachment;
    std::unique_ptr<ButtonAttachment> bypassLossAttachment;
    std::unique_ptr<ButtonAttachment> bypassOutputAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioPluginAudioProcessorEditor)
};
