#pragma once

#include <atomic>

#include <JuceHeader.h>

#include "dsp/DegradationEngine.h"
#include "parameters/DegradationParameters.h"

class DebugLoopAppMainComponent final : public juce::AudioAppComponent,
                                        private juce::ChangeListener
{
public:
    DebugLoopAppMainComponent();
    ~DebugLoopAppMainComponent() override;

    void prepareToPlay (int samplesPerBlockExpected, double sampleRate) override;
    void getNextAudioBlock (const juce::AudioSourceChannelInfo& bufferToFill) override;
    void releaseResources() override;

    void paint (juce::Graphics& g) override;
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

    struct AtomicDegradationSettings
    {
        std::atomic<float> inputGain { DegradationParameters::inputGain().defaultValue };
        std::atomic<float> filterLowHz { DegradationParameters::filterLowHz().defaultValue };
        std::atomic<float> filterHighHz { DegradationParameters::filterHighHz().defaultValue };
        std::atomic<int> filterSlope { DegradationParameters::filterSlope().defaultIndex };
        std::atomic<int> filterMode { DegradationParameters::filterMode().defaultIndex };
        std::atomic<int> lossMode { DegradationParameters::lossMode().defaultIndex };
        std::atomic<float> lossAmount { DegradationParameters::lossAmount().defaultValue };
        std::atomic<float> lossSpeed { DegradationParameters::lossSpeed().defaultValue };
        std::atomic<float> jitterDepth { DegradationParameters::jitterDepth().defaultValue };
        std::atomic<float> preEchoBloom { DegradationParameters::preEchoBloom().defaultValue };
        std::atomic<float> lossGain { DegradationParameters::lossGain().defaultValue };
        std::atomic<int> weightingMode { DegradationParameters::weightingMode().defaultIndex };
        std::atomic<int> stereoMode { DegradationParameters::stereoMode().defaultIndex };
        std::atomic<float> autoGain { DegradationParameters::autoGain().defaultValue };
        std::atomic<float> gateThreshold { DegradationParameters::gateThreshold().defaultValue };
        std::atomic<float> mix { DegradationParameters::mix().defaultValue };

        std::atomic<bool> bypassInputGain { DegradationParameters::bypassInputGain().defaultValue };
        std::atomic<bool> bypassFilter { DegradationParameters::bypassFilter().defaultValue };
        std::atomic<bool> bypassLossEngine { DegradationParameters::bypassLossEngine().defaultValue };
        std::atomic<bool> bypassOutputStage { DegradationParameters::bypassOutputStage().defaultValue };

        DegradationSettings snapshot() const noexcept;
    };

    void changeListenerCallback (juce::ChangeBroadcaster* source) override;

    void configureSlider (KnobWithLabel& knob, const DegradationParameters::FloatParameterSpec& spec);
    void configureCombo (ComboWithLabel& combo, const DegradationParameters::ChoiceParameterSpec& spec);
    void configureBypassButton (juce::ToggleButton& button, const DegradationParameters::ToggleParameterSpec& spec);
    void configureTransportButton (juce::Button& button);
    void applyPreset (int presetIndex);

    void ensureWorkingBufferSize (int numChannels, int numSamples);
    void requestEngineReset() noexcept;
    void updateStatus (juce::String status);
    void updateFileLabel();
    void stopPlayback();
    void applyLoopState();
    bool loadFile (const juce::File& file);
    void loadDefaultFile();

    AtomicDegradationSettings settings;
    std::atomic<bool> engineResetRequested { false };

    juce::AudioFormatManager formatManager;
    juce::TimeSliceThread readAheadThread { "DebugLoopReadAhead" };
    juce::AudioTransportSource transportSource;
    std::unique_ptr<juce::AudioFormatReaderSource> currentAudioFileSource;
    std::unique_ptr<juce::FileChooser> fileChooser;
    juce::AudioBuffer<float> workingBuffer;
    DegradationEngine engine;

    juce::TextButton openFileButton { "Open File" };
    juce::TextButton playButton { "Play" };
    juce::TextButton stopButton { "Stop" };
    juce::ToggleButton loopButton { "Loop" };
    juce::Label fileLabel;
    juce::Label statusLabel;

    ComboWithLabel presetBox { "Preset" };
    KnobWithLabel inputGainKnob { DegradationParameters::inputGain().shortName };
    KnobWithLabel filterLowKnob { DegradationParameters::filterLowHz().shortName };
    KnobWithLabel filterHighKnob { DegradationParameters::filterHighHz().shortName };
    ComboWithLabel filterSlopeBox { DegradationParameters::filterSlope().shortName };
    ComboWithLabel filterModeBox { DegradationParameters::filterMode().shortName };
    ComboWithLabel lossModeBox { DegradationParameters::lossMode().shortName };
    KnobWithLabel lossKnob { DegradationParameters::lossAmount().shortName };
    KnobWithLabel speedKnob { DegradationParameters::lossSpeed().shortName };
    KnobWithLabel jitterKnob { DegradationParameters::jitterDepth().shortName };
    KnobWithLabel bloomKnob { DegradationParameters::preEchoBloom().shortName };
    KnobWithLabel lossGainKnob { DegradationParameters::lossGain().shortName };
    ComboWithLabel weightingBox { DegradationParameters::weightingMode().shortName };
    ComboWithLabel stereoBox { DegradationParameters::stereoMode().shortName };
    KnobWithLabel autoGainKnob { DegradationParameters::autoGain().shortName };
    KnobWithLabel gateKnob { DegradationParameters::gateThreshold().shortName };
    KnobWithLabel mixKnob { DegradationParameters::mix().shortName };

    juce::ToggleButton bypassInputButton { DegradationParameters::bypassInputGain().shortName };
    juce::ToggleButton bypassFilterButton { DegradationParameters::bypassFilter().shortName };
    juce::ToggleButton bypassLossButton { DegradationParameters::bypassLossEngine().shortName };
    juce::ToggleButton bypassOutputButton { DegradationParameters::bypassOutputStage().shortName };

    juce::File currentFile;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DebugLoopAppMainComponent)
};
