#include "PluginEditor.h"

#include "../parameters/PluginParameters.h"
#include "../presets/FactoryPresets.h"

AudioPluginAudioProcessorEditor::KnobWithLabel::KnobWithLabel (juce::String text)
{
    label.setText (std::move (text), juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (slider);
    addAndMakeVisible (label);
}

void AudioPluginAudioProcessorEditor::KnobWithLabel::resized()
{
    auto bounds = getLocalBounds();
    label.setBounds (bounds.removeFromBottom (20));
    slider.setBounds (bounds);
}

AudioPluginAudioProcessorEditor::ComboWithLabel::ComboWithLabel (juce::String text)
{
    label.setText (std::move (text), juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (combo);
    addAndMakeVisible (label);
}

void AudioPluginAudioProcessorEditor::ComboWithLabel::resized()
{
    auto bounds = getLocalBounds();
    label.setBounds (bounds.removeFromTop (18));
    combo.setBounds (bounds);
}

AudioPluginAudioProcessorEditor::AudioPluginAudioProcessorEditor (AudioPluginAudioProcessor& pluginProcessor)
    : AudioProcessorEditor (&pluginProcessor),
      processorRef (pluginProcessor)
{
    auto& state = processorRef.getPluginParameters().getState();

    for (auto* knob : { &inputGainKnob, &filterLowKnob, &filterHighKnob, &lossKnob, &speedKnob, &jitterKnob, &bloomKnob, &lossGainKnob, &autoGainKnob, &gateKnob, &mixKnob })
    {
        configureSlider (*knob);
        addAndMakeVisible (*knob);
    }

    for (auto* combo : { &presetBox, &filterSlopeBox, &filterModeBox, &lossModeBox, &weightingBox, &stereoBox })
    {
        configureCombo (*combo);
        addAndMakeVisible (*combo);
    }

    for (auto* button : { &bypassInputButton, &bypassFilterButton, &bypassLossButton, &bypassOutputButton })
    {
        configureBypassButton (*button);
        addAndMakeVisible (*button);
    }

    presetBox.combo.addItem ("Custom", 1);
    int presetId = 2;
    for (const auto& preset : FactoryPresets::all())
        presetBox.combo.addItem (preset.name, presetId++);

    presetBox.combo.onChange = [this]
    {
        const auto selectedId = presetBox.combo.getSelectedId();

        if (selectedId >= 2)
            applyPreset (selectedId - 2);
    };

    inputGainAttachment = std::make_unique<SliderAttachment> (state, PluginParameters::inputGainId, inputGainKnob.slider);
    filterLowAttachment = std::make_unique<SliderAttachment> (state, PluginParameters::filterLowHzId, filterLowKnob.slider);
    filterHighAttachment = std::make_unique<SliderAttachment> (state, PluginParameters::filterHighHzId, filterHighKnob.slider);
    lossAttachment = std::make_unique<SliderAttachment> (state, PluginParameters::lossAmountId, lossKnob.slider);
    speedAttachment = std::make_unique<SliderAttachment> (state, PluginParameters::lossSpeedId, speedKnob.slider);
    jitterAttachment = std::make_unique<SliderAttachment> (state, PluginParameters::jitterDepthId, jitterKnob.slider);
    bloomAttachment = std::make_unique<SliderAttachment> (state, PluginParameters::preEchoBloomId, bloomKnob.slider);
    lossGainAttachment = std::make_unique<SliderAttachment> (state, PluginParameters::lossGainId, lossGainKnob.slider);
    autoGainAttachment = std::make_unique<SliderAttachment> (state, PluginParameters::autoGainId, autoGainKnob.slider);
    gateAttachment = std::make_unique<SliderAttachment> (state, PluginParameters::gateThresholdId, gateKnob.slider);
    mixAttachment = std::make_unique<SliderAttachment> (state, PluginParameters::mixId, mixKnob.slider);

    filterSlopeAttachment = std::make_unique<ComboAttachment> (state, PluginParameters::filterSlopeId, filterSlopeBox.combo);
    filterModeAttachment = std::make_unique<ComboAttachment> (state, PluginParameters::filterModeId, filterModeBox.combo);
    lossModeAttachment = std::make_unique<ComboAttachment> (state, PluginParameters::lossModeId, lossModeBox.combo);
    weightingAttachment = std::make_unique<ComboAttachment> (state, PluginParameters::weightingModeId, weightingBox.combo);
    stereoAttachment = std::make_unique<ComboAttachment> (state, PluginParameters::stereoModeId, stereoBox.combo);

    bypassInputAttachment = std::make_unique<ButtonAttachment> (state, PluginParameters::bypassInputGainId, bypassInputButton);
    bypassFilterAttachment = std::make_unique<ButtonAttachment> (state, PluginParameters::bypassFilterId, bypassFilterButton);
    bypassLossAttachment = std::make_unique<ButtonAttachment> (state, PluginParameters::bypassLossEngineId, bypassLossButton);
    bypassOutputAttachment = std::make_unique<ButtonAttachment> (state, PluginParameters::bypassOutputStageId, bypassOutputButton);

    setSize (1100, 720);
}

AudioPluginAudioProcessorEditor::~AudioPluginAudioProcessorEditor() = default;

void AudioPluginAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour::fromRGB (18, 20, 24));

    auto bounds = getLocalBounds().reduced (20);
    g.setColour (juce::Colour::fromRGB (230, 232, 235));
    g.setFont (juce::FontOptions (30.0f, juce::Font::bold));
    g.drawText ("Sossy", bounds.removeFromTop (36), juce::Justification::left);

    g.setColour (juce::Colour::fromRGB (102, 180, 255));
    g.setFont (juce::FontOptions (14.0f));
    g.drawText ("Lossy pedal prototype: filter, codec loss, gate, and presets.", bounds.removeFromTop (22), juce::Justification::left);

    auto card = getLocalBounds().reduced (16).withTrimmedTop (72).toFloat();
    g.setColour (juce::Colour::fromRGB (32, 36, 43));
    g.fillRoundedRectangle (card, 18.0f);

    g.setColour (juce::Colour::fromRGB (255, 123, 94));
    g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    g.drawText ("Filter", 42, 138, 160, 24, juce::Justification::left);
    g.drawText ("Loss", 42, 322, 160, 24, juce::Justification::left);
    g.drawText ("Output Control", 42, 524, 220, 24, juce::Justification::left);
}

void AudioPluginAudioProcessorEditor::resized()
{
    auto bounds = getLocalBounds().reduced (28);
    bounds.removeFromTop (74);

    auto presetArea = bounds.removeFromTop (54);
    presetBox.setBounds (presetArea.removeFromLeft (300));

    auto bypassArea = presetArea.removeFromRight (420);
    juce::Grid bypassGrid;
    using Track = juce::Grid::TrackInfo;
    using Fr = juce::Grid::Fr;

    bypassGrid.templateRows = { Track (Fr (1)) };
    bypassGrid.templateColumns = { Track (Fr (1)), Track (Fr (1)), Track (Fr (1)), Track (Fr (1)) };
    bypassGrid.columnGap = juce::Grid::Px (10.0f);
    bypassGrid.items = {
        juce::GridItem (bypassInputButton),
        juce::GridItem (bypassFilterButton),
        juce::GridItem (bypassLossButton),
        juce::GridItem (bypassOutputButton)
    };
    bypassGrid.performLayout (bypassArea);

    bounds.removeFromTop (18);

    auto filterArea = bounds.removeFromTop (160);
    juce::Grid filterGrid;
    filterGrid.templateRows = { Track (Fr (1)) };
    filterGrid.templateColumns = { Track (Fr (1)), Track (Fr (1)), Track (Fr (1)), Track (Fr (1)), Track (Fr (1)) };
    filterGrid.columnGap = juce::Grid::Px (12.0f);
    filterGrid.items = {
        juce::GridItem (inputGainKnob),
        juce::GridItem (filterLowKnob),
        juce::GridItem (filterHighKnob),
        juce::GridItem (filterSlopeBox),
        juce::GridItem (filterModeBox)
    };
    filterGrid.performLayout (filterArea);

    bounds.removeFromTop (28);

    auto lossArea = bounds.removeFromTop (170);
    juce::Grid lossGrid;
    lossGrid.templateRows = { Track (Fr (1)), Track (Fr (1)) };
    lossGrid.templateColumns = { Track (Fr (1)), Track (Fr (1)), Track (Fr (1)), Track (Fr (1)) };
    lossGrid.columnGap = juce::Grid::Px (12.0f);
    lossGrid.rowGap = juce::Grid::Px (12.0f);
    lossGrid.items = {
        juce::GridItem (lossModeBox),
        juce::GridItem (weightingBox),
        juce::GridItem (stereoBox),
        juce::GridItem (lossKnob),
        juce::GridItem (speedKnob),
        juce::GridItem (jitterKnob),
        juce::GridItem (bloomKnob),
        juce::GridItem (lossGainKnob)
    };
    lossGrid.performLayout (lossArea);

    bounds.removeFromTop (28);

    auto outputArea = bounds.removeFromTop (160);
    juce::Grid outputGrid;
    outputGrid.templateRows = { Track (Fr (1)) };
    outputGrid.templateColumns = { Track (Fr (1)), Track (Fr (1)), Track (Fr (1)) };
    outputGrid.columnGap = juce::Grid::Px (12.0f);
    outputGrid.items = {
        juce::GridItem (autoGainKnob),
        juce::GridItem (gateKnob),
        juce::GridItem (mixKnob)
    };
    outputGrid.performLayout (outputArea);
}

void AudioPluginAudioProcessorEditor::configureSlider (KnobWithLabel& knob)
{
    knob.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    knob.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 82, 20);
    knob.slider.setColour (juce::Slider::rotarySliderFillColourId, juce::Colour::fromRGB (102, 180, 255));
    knob.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    knob.label.setColour (juce::Label::textColourId, juce::Colour::fromRGB (220, 222, 226));
}

void AudioPluginAudioProcessorEditor::configureCombo (ComboWithLabel& control)
{
    control.label.setColour (juce::Label::textColourId, juce::Colour::fromRGB (220, 222, 226));
    control.combo.setColour (juce::ComboBox::backgroundColourId, juce::Colour::fromRGB (24, 28, 33));
    control.combo.setColour (juce::ComboBox::outlineColourId, juce::Colour::fromRGB (65, 73, 86));
    control.combo.setColour (juce::ComboBox::textColourId, juce::Colour::fromRGB (230, 232, 235));
}

void AudioPluginAudioProcessorEditor::configureBypassButton (juce::ToggleButton& button)
{
    button.setClickingTogglesState (true);
    button.setColour (juce::ToggleButton::textColourId, juce::Colour::fromRGB (220, 222, 226));
    button.setColour (juce::ToggleButton::tickColourId, juce::Colour::fromRGB (255, 123, 94));
}

void AudioPluginAudioProcessorEditor::applyPreset (int presetIndex)
{
    if (! juce::isPositiveAndBelow (presetIndex, static_cast<int> (FactoryPresets::all().size())))
        return;

    const auto& preset = FactoryPresets::all()[static_cast<size_t> (presetIndex)].settings;
    auto& state = processorRef.getPluginParameters().getState();

    FactoryPresets::setParameterValue (state, PluginParameters::inputGainId, preset.inputGain);
    FactoryPresets::setParameterValue (state, PluginParameters::filterLowHzId, preset.filterLowHz);
    FactoryPresets::setParameterValue (state, PluginParameters::filterHighHzId, preset.filterHighHz);
    FactoryPresets::setParameterValue (state, PluginParameters::filterSlopeId, static_cast<float> (static_cast<int> (preset.filterSlope)));
    FactoryPresets::setParameterValue (state, PluginParameters::filterModeId, static_cast<float> (static_cast<int> (preset.filterMode)));
    FactoryPresets::setParameterValue (state, PluginParameters::lossModeId, static_cast<float> (static_cast<int> (preset.lossMode)));
    FactoryPresets::setParameterValue (state, PluginParameters::lossAmountId, preset.lossAmount);
    FactoryPresets::setParameterValue (state, PluginParameters::lossSpeedId, preset.lossSpeed);
    FactoryPresets::setParameterValue (state, PluginParameters::jitterDepthId, preset.jitterDepth);
    FactoryPresets::setParameterValue (state, PluginParameters::preEchoBloomId, preset.preEchoBloom);
    FactoryPresets::setParameterValue (state, PluginParameters::lossGainId, preset.lossGainDb);
    FactoryPresets::setParameterValue (state, PluginParameters::weightingModeId, static_cast<float> (static_cast<int> (preset.weightingMode)));
    FactoryPresets::setParameterValue (state, PluginParameters::stereoModeId, static_cast<float> (static_cast<int> (preset.stereoMode)));
    FactoryPresets::setParameterValue (state, PluginParameters::autoGainId, preset.autoGain);
    FactoryPresets::setParameterValue (state, PluginParameters::gateThresholdId, preset.gateThresholdDb);
    FactoryPresets::setParameterValue (state, PluginParameters::mixId, preset.mix);
}
