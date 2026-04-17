#include "MainComponent.h"

#include "presets/FactoryPresets.h"

namespace
{
juce::File getDefaultLoopFile()
{
   #ifdef SOSSY_REPO_ROOT
    return juce::File { juce::String { SOSSY_REPO_ROOT } }.getChildFile ("teste").getChildFile ("mkassio.wav");
   #else
    return {};
   #endif
}
}

DegradationSettings DebugLoopAppMainComponent::AtomicDegradationSettings::snapshot() const noexcept
{
    DegradationSettings snapshotSettings;
    snapshotSettings.inputGain = inputGain.load();
    snapshotSettings.filterLowHz = filterLowHz.load();
    snapshotSettings.filterHighHz = filterHighHz.load();
    snapshotSettings.filterSlope = static_cast<FilterSlope> (filterSlope.load());
    snapshotSettings.filterMode = static_cast<FilterMode> (filterMode.load());
    snapshotSettings.lossMode = static_cast<LossMode> (lossMode.load());
    snapshotSettings.lossAmount = lossAmount.load();
    snapshotSettings.lossSpeed = lossSpeed.load();
    snapshotSettings.jitterDepth = jitterDepth.load();
    snapshotSettings.preEchoBloom = preEchoBloom.load();
    snapshotSettings.lossGainDb = lossGain.load();
    snapshotSettings.weightingMode = static_cast<WeightingMode> (weightingMode.load());
    snapshotSettings.stereoMode = static_cast<StereoMode> (stereoMode.load());
    snapshotSettings.autoGain = autoGain.load();
    snapshotSettings.gateThresholdDb = gateThreshold.load();
    snapshotSettings.mix = mix.load();
    snapshotSettings.bypassInputGain = bypassInputGain.load();
    snapshotSettings.bypassFilter = bypassFilter.load();
    snapshotSettings.bypassLossEngine = bypassLossEngine.load();
    snapshotSettings.bypassOutputStage = bypassOutputStage.load();
    DegradationParameters::clampSettings (snapshotSettings);
    return snapshotSettings;
}

DebugLoopAppMainComponent::KnobWithLabel::KnobWithLabel (juce::String text)
{
    label.setText (std::move (text), juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (slider);
    addAndMakeVisible (label);
}

void DebugLoopAppMainComponent::KnobWithLabel::resized()
{
    auto bounds = getLocalBounds();
    label.setBounds (bounds.removeFromBottom (20));
    slider.setBounds (bounds);
}

DebugLoopAppMainComponent::ComboWithLabel::ComboWithLabel (juce::String text)
{
    label.setText (std::move (text), juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (combo);
    addAndMakeVisible (label);
}

void DebugLoopAppMainComponent::ComboWithLabel::resized()
{
    auto bounds = getLocalBounds();
    label.setBounds (bounds.removeFromTop (18));
    combo.setBounds (bounds);
}

DebugLoopAppMainComponent::DebugLoopAppMainComponent()
{
    formatManager.registerBasicFormats();
    readAheadThread.startThread();
    transportSource.addChangeListener (this);

    fileLabel.setJustificationType (juce::Justification::centredLeft);
    fileLabel.setColour (juce::Label::textColourId, juce::Colour::fromRGB (220, 222, 226));
    statusLabel.setJustificationType (juce::Justification::centredLeft);
    statusLabel.setColour (juce::Label::textColourId, juce::Colour::fromRGB (102, 180, 255));

    addAndMakeVisible (fileLabel);
    addAndMakeVisible (statusLabel);

    configureTransportButton (openFileButton);
    configureTransportButton (playButton);
    configureTransportButton (stopButton);
    configureTransportButton (loopButton);

    openFileButton.onClick = [this]
    {
        fileChooser = std::make_unique<juce::FileChooser> ("Open loop file...",
                                                           currentFile.existsAsFile() ? currentFile : getDefaultLoopFile(),
                                                           formatManager.getWildcardForAllFormats());

        fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [this] (const juce::FileChooser& chooser)
                                  {
                                      const auto chosenFile = chooser.getResult();

                                      if (chosenFile.existsAsFile())
                                          loadFile (chosenFile);

                                      fileChooser.reset();
                                  });
    };

    playButton.onClick = [this]
    {
        if (currentAudioFileSource == nullptr)
        {
            updateStatus ("No file loaded.");
            return;
        }

        transportSource.start();
        updateStatus ("Playing.");
    };

    stopButton.onClick = [this]
    {
        stopPlayback();
        updateStatus ("Stopped.");
    };

    loopButton.setToggleState (true, juce::dontSendNotification);
    loopButton.onClick = [this]
    {
        applyLoopState();
        updateStatus (loopButton.getToggleState() ? "Loop enabled." : "Loop disabled.");
    };

    for (auto* button : { &openFileButton, &playButton, &stopButton })
        addAndMakeVisible (*button);
    addAndMakeVisible (loopButton);

    for (auto* combo : { &presetBox, &filterSlopeBox, &filterModeBox, &lossModeBox, &weightingBox, &stereoBox })
    {
        addAndMakeVisible (*combo);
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

    configureSlider (inputGainKnob, DegradationParameters::inputGain());
    inputGainKnob.slider.onValueChange = [this] { settings.inputGain.store (static_cast<float> (inputGainKnob.slider.getValue())); };
    configureSlider (filterLowKnob, DegradationParameters::filterLowHz());
    filterLowKnob.slider.onValueChange = [this] { settings.filterLowHz.store (static_cast<float> (filterLowKnob.slider.getValue())); };
    configureSlider (filterHighKnob, DegradationParameters::filterHighHz());
    filterHighKnob.slider.onValueChange = [this] { settings.filterHighHz.store (static_cast<float> (filterHighKnob.slider.getValue())); };
    configureSlider (lossKnob, DegradationParameters::lossAmount());
    lossKnob.slider.onValueChange = [this] { settings.lossAmount.store (static_cast<float> (lossKnob.slider.getValue())); };
    configureSlider (speedKnob, DegradationParameters::lossSpeed());
    speedKnob.slider.onValueChange = [this] { settings.lossSpeed.store (static_cast<float> (speedKnob.slider.getValue())); };
    configureSlider (jitterKnob, DegradationParameters::jitterDepth());
    jitterKnob.slider.onValueChange = [this] { settings.jitterDepth.store (static_cast<float> (jitterKnob.slider.getValue())); };
    configureSlider (bloomKnob, DegradationParameters::preEchoBloom());
    bloomKnob.slider.onValueChange = [this] { settings.preEchoBloom.store (static_cast<float> (bloomKnob.slider.getValue())); };
    configureSlider (lossGainKnob, DegradationParameters::lossGain());
    lossGainKnob.slider.onValueChange = [this] { settings.lossGain.store (static_cast<float> (lossGainKnob.slider.getValue())); };
    configureSlider (autoGainKnob, DegradationParameters::autoGain());
    autoGainKnob.slider.onValueChange = [this] { settings.autoGain.store (static_cast<float> (autoGainKnob.slider.getValue())); };
    configureSlider (gateKnob, DegradationParameters::gateThreshold());
    gateKnob.slider.onValueChange = [this] { settings.gateThreshold.store (static_cast<float> (gateKnob.slider.getValue())); };
    configureSlider (mixKnob, DegradationParameters::mix());
    mixKnob.slider.onValueChange = [this] { settings.mix.store (static_cast<float> (mixKnob.slider.getValue())); };

    configureCombo (filterSlopeBox, DegradationParameters::filterSlope());
    filterSlopeBox.combo.onChange = [this] { settings.filterSlope.store (filterSlopeBox.combo.getSelectedItemIndex()); };
    configureCombo (filterModeBox, DegradationParameters::filterMode());
    filterModeBox.combo.onChange = [this] { settings.filterMode.store (filterModeBox.combo.getSelectedItemIndex()); };
    configureCombo (lossModeBox, DegradationParameters::lossMode());
    lossModeBox.combo.onChange = [this] { settings.lossMode.store (lossModeBox.combo.getSelectedItemIndex()); };
    configureCombo (weightingBox, DegradationParameters::weightingMode());
    weightingBox.combo.onChange = [this] { settings.weightingMode.store (weightingBox.combo.getSelectedItemIndex()); };
    configureCombo (stereoBox, DegradationParameters::stereoMode());
    stereoBox.combo.onChange = [this] { settings.stereoMode.store (stereoBox.combo.getSelectedItemIndex()); };

    configureBypassButton (bypassInputButton, DegradationParameters::bypassInputGain());
    bypassInputButton.onClick = [this] { settings.bypassInputGain.store (bypassInputButton.getToggleState()); };
    configureBypassButton (bypassFilterButton, DegradationParameters::bypassFilter());
    bypassFilterButton.onClick = [this] { settings.bypassFilter.store (bypassFilterButton.getToggleState()); };
    configureBypassButton (bypassLossButton, DegradationParameters::bypassLossEngine());
    bypassLossButton.onClick = [this] { settings.bypassLossEngine.store (bypassLossButton.getToggleState()); };
    configureBypassButton (bypassOutputButton, DegradationParameters::bypassOutputStage());
    bypassOutputButton.onClick = [this] { settings.bypassOutputStage.store (bypassOutputButton.getToggleState()); };

    for (auto* knob : { &inputGainKnob, &filterLowKnob, &filterHighKnob, &lossKnob, &speedKnob, &jitterKnob, &bloomKnob, &lossGainKnob, &autoGainKnob, &gateKnob, &mixKnob })
        addAndMakeVisible (*knob);

    for (auto* button : { &bypassInputButton, &bypassFilterButton, &bypassLossButton, &bypassOutputButton })
        addAndMakeVisible (*button);

    setSize (1160, 760);
    setAudioChannels (0, 2);

    loadDefaultFile();
}

DebugLoopAppMainComponent::~DebugLoopAppMainComponent()
{
    transportSource.removeChangeListener (this);
    stopPlayback();
    transportSource.setSource (nullptr);
    currentAudioFileSource.reset();
    shutdownAudio();
    readAheadThread.stopThread (1000);
}

void DebugLoopAppMainComponent::prepareToPlay (int samplesPerBlockExpected, double sampleRate)
{
    const auto outputChannels = deviceManager.getCurrentAudioDevice() != nullptr
                              ? deviceManager.getCurrentAudioDevice()->getActiveOutputChannels().countNumberOfSetBits()
                              : 2;

    transportSource.prepareToPlay (samplesPerBlockExpected, sampleRate);
    engine.prepare (sampleRate, samplesPerBlockExpected, juce::jmax (1, outputChannels));
    requestEngineReset();
}

void DebugLoopAppMainComponent::getNextAudioBlock (const juce::AudioSourceChannelInfo& bufferToFill)
{
    bufferToFill.clearActiveBufferRegion();

    if (bufferToFill.numSamples <= 0)
        return;

    ensureWorkingBufferSize (bufferToFill.buffer->getNumChannels(), bufferToFill.numSamples);
    workingBuffer.clear();

    if (engineResetRequested.exchange (false))
        engine.reset();

    juce::AudioSourceChannelInfo workingInfo (&workingBuffer, 0, bufferToFill.numSamples);
    transportSource.getNextAudioBlock (workingInfo);

    engine.setParameters (settings.snapshot());
    engine.process (workingBuffer);

    for (int channel = 0; channel < bufferToFill.buffer->getNumChannels(); ++channel)
        bufferToFill.buffer->copyFrom (channel, bufferToFill.startSample, workingBuffer, channel, 0, bufferToFill.numSamples);
}

void DebugLoopAppMainComponent::releaseResources()
{
    transportSource.releaseResources();
    engine.reset();
    workingBuffer.setSize (0, 0);
}

void DebugLoopAppMainComponent::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour::fromRGB (18, 20, 24));

    auto bounds = getLocalBounds().reduced (20);
    g.setColour (juce::Colour::fromRGB (230, 232, 235));
    g.setFont (juce::FontOptions (28.0f, juce::Font::bold));
    g.drawText ("Debug Loop App", bounds.removeFromTop (34), juce::Justification::left);

    g.setColour (juce::Colour::fromRGB (102, 180, 255));
    g.setFont (juce::FontOptions (14.0f));
    g.drawText ("Loop, tweak, and audition the shared lossy pedal engine.", bounds.removeFromTop (24), juce::Justification::left);

    auto card = getLocalBounds().reduced (16).withTrimmedTop (72).toFloat();
    g.setColour (juce::Colour::fromRGB (32, 36, 43));
    g.fillRoundedRectangle (card, 18.0f);
}

void DebugLoopAppMainComponent::resized()
{
    auto bounds = getLocalBounds().reduced (28);
    bounds.removeFromTop (74);

    auto transportArea = bounds.removeFromTop (38);
    openFileButton.setBounds (transportArea.removeFromLeft (110));
    transportArea.removeFromLeft (8);
    playButton.setBounds (transportArea.removeFromLeft (80));
    transportArea.removeFromLeft (8);
    stopButton.setBounds (transportArea.removeFromLeft (80));
    transportArea.removeFromLeft (8);
    loopButton.setBounds (transportArea.removeFromLeft (90));

    bounds.removeFromTop (8);
    fileLabel.setBounds (bounds.removeFromTop (24));
    statusLabel.setBounds (bounds.removeFromTop (24));
    bounds.removeFromTop (12);

    auto presetArea = bounds.removeFromTop (52);
    presetBox.setBounds (presetArea.removeFromLeft (320));

    auto bypassArea = presetArea.removeFromRight (440);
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

    bounds.removeFromTop (14);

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

    bounds.removeFromTop (18);

    auto lossArea = bounds.removeFromTop (180);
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

    bounds.removeFromTop (18);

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

void DebugLoopAppMainComponent::changeListenerCallback (juce::ChangeBroadcaster* source)
{
    if (source != &transportSource)
        return;

    if (! transportSource.isPlaying() && currentAudioFileSource != nullptr && ! loopButton.getToggleState())
    {
        requestEngineReset();
        updateStatus ("Reached end of file.");
    }
}

void DebugLoopAppMainComponent::configureSlider (KnobWithLabel& knob, const DegradationParameters::FloatParameterSpec& spec)
{
    knob.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    knob.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 82, 20);
    knob.slider.setColour (juce::Slider::rotarySliderFillColourId, juce::Colour::fromRGB (102, 180, 255));
    knob.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    knob.label.setColour (juce::Label::textColourId, juce::Colour::fromRGB (220, 222, 226));
    knob.slider.setRange (spec.range.start, spec.range.end, spec.range.interval == 0.0f ? 0.001f : spec.range.interval);
    knob.slider.setSkewFactor (spec.range.skew, false);
    knob.slider.setValue (spec.defaultValue, juce::dontSendNotification);
    knob.slider.textFromValueFunction = [formatter = spec.stringFromValue] (double value)
    {
        return formatter != nullptr ? formatter (static_cast<float> (value), 0)
                                    : juce::String (value, 2);
    };
}

void DebugLoopAppMainComponent::configureCombo (ComboWithLabel& control, const DegradationParameters::ChoiceParameterSpec& spec)
{
    control.label.setColour (juce::Label::textColourId, juce::Colour::fromRGB (220, 222, 226));
    control.combo.setColour (juce::ComboBox::backgroundColourId, juce::Colour::fromRGB (24, 28, 33));
    control.combo.setColour (juce::ComboBox::outlineColourId, juce::Colour::fromRGB (65, 73, 86));
    control.combo.setColour (juce::ComboBox::textColourId, juce::Colour::fromRGB (230, 232, 235));
    control.combo.clear (juce::dontSendNotification);

    for (int index = 0; index < spec.choices.size(); ++index)
        control.combo.addItem (spec.choices[index], index + 1);

    control.combo.setSelectedItemIndex (spec.defaultIndex, juce::dontSendNotification);
}

void DebugLoopAppMainComponent::configureBypassButton (juce::ToggleButton& button, const DegradationParameters::ToggleParameterSpec& spec)
{
    button.setButtonText (spec.shortName);
    button.setToggleState (spec.defaultValue, juce::dontSendNotification);
    button.setColour (juce::ToggleButton::textColourId, juce::Colour::fromRGB (220, 222, 226));
    button.setColour (juce::ToggleButton::tickColourId, juce::Colour::fromRGB (255, 123, 94));
}

void DebugLoopAppMainComponent::configureTransportButton (juce::Button& button)
{
    button.setColour (juce::TextButton::buttonColourId, juce::Colour::fromRGB (56, 64, 77));
    button.setColour (juce::TextButton::textColourOffId, juce::Colour::fromRGB (230, 232, 235));
}

void DebugLoopAppMainComponent::applyPreset (int presetIndex)
{
    if (! juce::isPositiveAndBelow (presetIndex, static_cast<int> (FactoryPresets::all().size())))
        return;

    const auto& preset = FactoryPresets::all()[static_cast<size_t> (presetIndex)].settings;
    inputGainKnob.slider.setValue (preset.inputGain, juce::sendNotificationSync);
    filterLowKnob.slider.setValue (preset.filterLowHz, juce::sendNotificationSync);
    filterHighKnob.slider.setValue (preset.filterHighHz, juce::sendNotificationSync);
    filterSlopeBox.combo.setSelectedItemIndex (static_cast<int> (preset.filterSlope), juce::sendNotificationSync);
    filterModeBox.combo.setSelectedItemIndex (static_cast<int> (preset.filterMode), juce::sendNotificationSync);
    lossModeBox.combo.setSelectedItemIndex (static_cast<int> (preset.lossMode), juce::sendNotificationSync);
    lossKnob.slider.setValue (preset.lossAmount, juce::sendNotificationSync);
    speedKnob.slider.setValue (preset.lossSpeed, juce::sendNotificationSync);
    jitterKnob.slider.setValue (preset.jitterDepth, juce::sendNotificationSync);
    bloomKnob.slider.setValue (preset.preEchoBloom, juce::sendNotificationSync);
    lossGainKnob.slider.setValue (preset.lossGainDb, juce::sendNotificationSync);
    weightingBox.combo.setSelectedItemIndex (static_cast<int> (preset.weightingMode), juce::sendNotificationSync);
    stereoBox.combo.setSelectedItemIndex (static_cast<int> (preset.stereoMode), juce::sendNotificationSync);
    autoGainKnob.slider.setValue (preset.autoGain, juce::sendNotificationSync);
    gateKnob.slider.setValue (preset.gateThresholdDb, juce::sendNotificationSync);
    mixKnob.slider.setValue (preset.mix, juce::sendNotificationSync);
}

void DebugLoopAppMainComponent::ensureWorkingBufferSize (int numChannels, int numSamples)
{
    if (workingBuffer.getNumChannels() == numChannels && workingBuffer.getNumSamples() >= numSamples)
        return;

    workingBuffer.setSize (numChannels, numSamples, false, true, true);
}

void DebugLoopAppMainComponent::requestEngineReset() noexcept
{
    engineResetRequested.store (true);
}

void DebugLoopAppMainComponent::updateStatus (juce::String status)
{
    statusLabel.setText (std::move (status), juce::dontSendNotification);
}

void DebugLoopAppMainComponent::updateFileLabel()
{
    if (currentFile.existsAsFile())
        fileLabel.setText ("File: " + currentFile.getFullPathName(), juce::dontSendNotification);
    else
        fileLabel.setText ("File: none", juce::dontSendNotification);
}

void DebugLoopAppMainComponent::stopPlayback()
{
    transportSource.stop();
    transportSource.setPosition (0.0);
    requestEngineReset();
}

void DebugLoopAppMainComponent::applyLoopState()
{
    if (currentAudioFileSource != nullptr)
        currentAudioFileSource->setLooping (loopButton.getToggleState());
}

bool DebugLoopAppMainComponent::loadFile (const juce::File& file)
{
    stopPlayback();
    transportSource.setSource (nullptr);
    currentAudioFileSource.reset();

    if (! file.existsAsFile())
    {
        currentFile = juce::File {};
        updateFileLabel();
        updateStatus ("Missing file: " + file.getFullPathName());
        return false;
    }

    std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (file));

    if (reader == nullptr)
    {
        currentFile = juce::File {};
        updateFileLabel();
        updateStatus ("Could not open audio file.");
        return false;
    }

    currentAudioFileSource = std::make_unique<juce::AudioFormatReaderSource> (reader.release(), true);
    currentAudioFileSource->setLooping (loopButton.getToggleState());
    transportSource.setSource (currentAudioFileSource.get(),
                               32768,
                               &readAheadThread,
                               currentAudioFileSource->getAudioFormatReader()->sampleRate);

    currentFile = file;
    updateFileLabel();
    requestEngineReset();
    updateStatus ("Loaded. Press Play.");
    return true;
}

void DebugLoopAppMainComponent::loadDefaultFile()
{
    const auto defaultFile = getDefaultLoopFile();

    if (! loadFile (defaultFile))
        updateStatus ("Default loop unavailable. Use Open File.");
}
