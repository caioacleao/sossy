#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include "BandLimitBlock.h"
#include "DegradationSettings.h"
#include "InputGainBlock.h"
#include "LossDiagnostics.h"
#include "LossEngine.h"
#include "MixBlock.h"
#include "WetOutputBlock.h"

class DegradationEngine
{
public:
    void prepare (double sampleRate, int maxBlockSize, int numChannels);
    void reset();
    void setParameters (const DegradationSettings& newSettings);
    void setDiagnosticConfig (const DegradationDiagnosticConfig& newConfig);
    DegradationDiagnosticSnapshot getDiagnosticSnapshot() const;
    void process (juce::AudioBuffer<float>& buffer);

private:
    void ensureWorkingBufferSize (int numChannels, int numSamples);
    void collapseBufferToMono (juce::AudioBuffer<float>& buffer) const;

    DegradationSettings settings;
    DegradationDiagnosticConfig diagnosticConfig;
    juce::AudioBuffer<float> dryBuffer;
    juce::AudioBuffer<float> lossSelectedBuffer;
    juce::AudioBuffer<float> wetResidualBuffer;
    InputGainBlock inputGainBlock;
    BandLimitBlock bandLimitBlock;
    LossEngine lossEngine;
    WetOutputBlock wetOutputBlock;
    MixBlock mixBlock;
};
