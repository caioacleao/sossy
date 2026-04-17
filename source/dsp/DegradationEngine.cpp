#include "DegradationEngine.h"

void DegradationEngine::prepare (double sampleRate, int maxBlockSize, int numChannels)
{
    ensureWorkingBufferSize (juce::jmax (1, numChannels), maxBlockSize);
    inputGainBlock.prepare (sampleRate, maxBlockSize, numChannels);
    bandLimitBlock.prepare (sampleRate, maxBlockSize, numChannels);
    lossEngine.prepare (sampleRate, maxBlockSize, numChannels);
    wetOutputBlock.prepare (sampleRate, maxBlockSize, numChannels);
    mixBlock.prepare (sampleRate, maxBlockSize, numChannels);
    setDiagnosticConfig (diagnosticConfig);
    reset();
}

void DegradationEngine::reset()
{
    dryBuffer.clear();
    lossSelectedBuffer.clear();
    wetResidualBuffer.clear();
    inputGainBlock.reset();
    bandLimitBlock.reset();
    lossEngine.reset();
    wetOutputBlock.reset();
    mixBlock.reset();
}

void DegradationEngine::setParameters (const DegradationSettings& newSettings)
{
    settings = newSettings;

    inputGainBlock.setParameters (settings.inputGain, settings.bypassInputGain);
    bandLimitBlock.setParameters (settings.filterLowHz,
                                  settings.filterHighHz,
                                  settings.filterSlope,
                                  settings.filterMode,
                                  settings.bypassFilter);
    lossEngine.setParameters (settings.lossAmount,
                              settings.lossSpeed,
                              settings.jitterDepth,
                              settings.preEchoBloom,
                              settings.lossMode,
                              settings.weightingMode,
                              settings.stereoMode,
                              settings.bypassLossEngine);
    wetOutputBlock.setParameters (settings.lossGainDb,
                                  settings.autoGain,
                                  settings.gateThresholdDb,
                                  settings.bypassOutputStage);
    mixBlock.setParameters (settings.mix, false);
}

void DegradationEngine::setDiagnosticConfig (const DegradationDiagnosticConfig& newConfig)
{
    diagnosticConfig = newConfig;
    lossEngine.setDiagnosticOptions (diagnosticConfig.enabled ? diagnosticConfig.loss
                                                              : LossDiagnosticOptions {});
}

DegradationDiagnosticSnapshot DegradationEngine::getDiagnosticSnapshot() const
{
    return { lossEngine.getDiagnosticStats() };
}

void DegradationEngine::process (juce::AudioBuffer<float>& buffer)
{
    ensureWorkingBufferSize (buffer.getNumChannels(), buffer.getNumSamples());

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        dryBuffer.copyFrom (channel, 0, buffer, channel, 0, buffer.getNumSamples());

    inputGainBlock.process (buffer);
    bandLimitBlock.split (buffer, lossSelectedBuffer, wetResidualBuffer);

    if (settings.stereoMode == StereoMode::mono)
    {
        collapseBufferToMono (lossSelectedBuffer);
        collapseBufferToMono (wetResidualBuffer);
    }

    lossEngine.process (lossSelectedBuffer);
    lossSelectedBuffer.addFrom (0, 0, wetResidualBuffer, 0, 0, lossSelectedBuffer.getNumSamples());

    if (lossSelectedBuffer.getNumChannels() > 1 && wetResidualBuffer.getNumChannels() > 1)
    {
        for (int channel = 1; channel < lossSelectedBuffer.getNumChannels(); ++channel)
            lossSelectedBuffer.addFrom (channel, 0, wetResidualBuffer, channel, 0, lossSelectedBuffer.getNumSamples());
    }

    wetOutputBlock.process (lossSelectedBuffer);
    mixBlock.process (lossSelectedBuffer, dryBuffer);
    lossEngine.accumulateMixedPeak (lossSelectedBuffer);
    buffer.makeCopyOf (lossSelectedBuffer, true);
}

void DegradationEngine::ensureWorkingBufferSize (int numChannels, int numSamples)
{
    const auto channelCount = juce::jmax (1, numChannels);

    if (dryBuffer.getNumChannels() != channelCount || dryBuffer.getNumSamples() < numSamples)
        dryBuffer.setSize (channelCount, numSamples, false, true, true);

    if (lossSelectedBuffer.getNumChannels() != channelCount || lossSelectedBuffer.getNumSamples() < numSamples)
        lossSelectedBuffer.setSize (channelCount, numSamples, false, true, true);

    if (wetResidualBuffer.getNumChannels() != channelCount || wetResidualBuffer.getNumSamples() < numSamples)
        wetResidualBuffer.setSize (channelCount, numSamples, false, true, true);
}

void DegradationEngine::collapseBufferToMono (juce::AudioBuffer<float>& buffer) const
{
    if (buffer.getNumChannels() <= 1)
        return;

    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        float mono = 0.0f;

        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            mono += buffer.getSample (channel, sample);

        mono /= static_cast<float> (buffer.getNumChannels());

        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            buffer.setSample (channel, sample, mono);
    }
}
