#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

#include "GlitchDiagnostics.h"

class PacketGlitchBlock
{
public:
    void prepare (double newSampleRate, int maxBlockSize, int numChannels)
    {
        sampleRate = juce::jmax (1.0, newSampleRate);
        const auto channels = juce::jmax (1, numChannels);

        ringSize = juce::jmax (maxBlockSize * 6, static_cast<int> (std::ceil (sampleRate * 1.5))) + maxBlockSize + 256;
        historyBuffer.setSize (channels, ringSize, false, true, true);
        feedbackBuffer.setSize (channels, ringSize, false, true, true);
        reverseScratch.setSize (channels, juce::jmax (1, maxBlockSize), false, true, true);
        reverbScratch.setSize (channels, juce::jmax (1, maxBlockSize), false, true, true);
        sampleWritePositions.assign (static_cast<size_t> (juce::jmax (1, maxBlockSize)), 0);
        delayFeedState.assign (static_cast<size_t> (channels), 0.0f);
        wetOutputState.assign (static_cast<size_t> (channels), 0.0f);

        juce::dsp::ProcessSpec spec
        {
            sampleRate,
            static_cast<juce::uint32> (juce::jmax (1, maxBlockSize)),
            static_cast<juce::uint32> (channels)
        };

        glueReverb.prepare (spec);
        reset();
        updateParameters();
    }

    void reset()
    {
        historyBuffer.clear();
        feedbackBuffer.clear();
        reverseScratch.clear();
        reverbScratch.clear();
        std::fill (sampleWritePositions.begin(), sampleWritePositions.end(), 0);
        std::fill (delayFeedState.begin(), delayFeedState.end(), 0.0f);
        std::fill (wetOutputState.begin(), wetOutputState.end(), 0.0f);
        writePosition = 0;
        currentSegment = {};
        triggerCountdownSamples = captureDelaySamples;
        absoluteSamplePosition = 0;
        diagnosticStats.reset();
        glueReverb.reset();
    }

    void setParameters (float newGlitchAmount, bool shouldBypass)
    {
        amount = juce::jlimit (0.0f, 1.0f, newGlitchAmount);

        if (shouldBypass && ! bypassed)
            reset();

        bypassed = shouldBypass;
        updateParameters();
    }

    void setDiagnosticOptions (const PacketGlitchDiagnosticOptions& newOptions)
    {
        diagnosticOptions = newOptions;
    }

    PacketGlitchDiagnosticStats getDiagnosticStats() const
    {
        return diagnosticStats;
    }

    void process (juce::AudioBuffer<float>& buffer)
    {
        if (bypassed || buffer.getNumSamples() == 0)
            return;

        ensureScratchSize (buffer.getNumChannels(), buffer.getNumSamples());
        reverseScratch.clear();
        reverbScratch.clear();

        const auto numChannels = juce::jmin (buffer.getNumChannels(), historyBuffer.getNumChannels());

        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            sampleWritePositions[static_cast<size_t> (sample)] = writePosition;

            for (int channel = 0; channel < numChannels; ++channel)
            {
                const auto inputSample = buffer.getSample (channel, sample);
                const auto delayedFeedback = feedbackBuffer.getSample (channel, writePosition);
                feedbackBuffer.setSample (channel, writePosition, 0.0f);

                const auto effectiveFeedback = diagnosticOptions.enabled && ! diagnosticOptions.enableFeedback
                                             ? 0.0f
                                             : delayedFeedback * feedbackInputAmount;
                const auto writeTarget = juce::jlimit (-1.0f, 1.0f, inputSample + effectiveFeedback);
                auto& smoothedInput = delayFeedState[static_cast<size_t> (channel)];
                smoothedInput += delayInputAlpha * (writeTarget - smoothedInput);
                historyBuffer.setSample (channel, writePosition, smoothedInput);
            }

            if (! currentSegment.active && triggerCountdownSamples <= 0)
                startSegment();

            const auto segmentEnvelope = currentSegment.active ? computeSegmentEnvelope() : 0.0f;

            for (int channel = 0; channel < numChannels; ++channel)
            {
                const auto reverseSample = currentSegment.active && diagnosticOptions.enableReverse
                                         ? renderReverseTextureSample (channel)
                                         : 0.0f;
                const auto companionSample = currentSegment.active && diagnosticOptions.enableCompanions
                                           ? renderCompanionTextureSample (channel)
                                           : 0.0f;
                reverseScratch.setSample (channel, sample,
                                          (reverseSample * directReverseLevel + companionSample * companionDirectLevel) * segmentEnvelope);
                reverbScratch.setSample (channel, sample,
                                         (reverseSample * reverseSendLevel + companionSample * companionSendLevel) * segmentEnvelope);
            }

            if (currentSegment.active)
            {
                ++currentSegment.phaseSamples;

                if (currentSegment.phaseSamples >= currentSegment.lengthSamples)
                {
                    if (diagnosticOptions.enabled)
                        diagnosticStats.segmentEndSamples.push_back (absoluteSamplePosition + 1);

                    currentSegment = {};
                    triggerCountdownSamples = repeatIntervalSamples;
                }
            }

            if (! currentSegment.active)
                --triggerCountdownSamples;

            writePosition = (writePosition + 1) % ringSize;
            ++absoluteSamplePosition;
        }

        if (diagnosticOptions.enabled && ! diagnosticOptions.enableInternalReverb)
        {
            reverbScratch.clear();
        }
        else
        {
            juce::dsp::AudioBlock<float> wetBlock (reverbScratch);
            juce::dsp::ProcessContextReplacing<float> context (wetBlock);
            glueReverb.process (context);
        }

        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            const auto feedbackWritePosition = (sampleWritePositions[static_cast<size_t> (sample)] + feedbackDelaySamples) % ringSize;

            for (int channel = 0; channel < numChannels; ++channel)
            {
                const auto reverseReturn = reverseScratch.getSample (channel, sample);
                const auto reverbTail = reverbScratch.getSample (channel, sample) * tailMix;
                const auto wetCore = softClip ((reverseReturn + reverbTail) * wetPreGain, wetDrive);
                auto& wetState = wetOutputState[static_cast<size_t> (channel)];
                const auto targetWetTexture = wetCore * wetBlend * wetTrim;
                wetState += wetSmoothingAlpha * (targetWetTexture - wetState);
                const auto wetTexture = wetState;
                const auto mixedSample = softClip (buffer.getSample (channel, sample) * dryThroughGain + wetTexture, mixDrive);
                buffer.setSample (channel, sample, mixedSample);

                if (diagnosticOptions.enabled)
                {
                    diagnosticStats.wetCorePeak = juce::jmax (diagnosticStats.wetCorePeak, std::abs (wetCore));
                    diagnosticStats.mixedPeak = juce::jmax (diagnosticStats.mixedPeak, std::abs (mixedSample));

                    if (std::abs (wetCore) >= 0.85f)
                        ++diagnosticStats.nearSoftClipSamples;
                }

                const auto accumulated = feedbackBuffer.getSample (channel, feedbackWritePosition);

                if (diagnosticOptions.enabled && ! diagnosticOptions.enableFeedback)
                {
                    feedbackBuffer.setSample (channel, feedbackWritePosition, 0.0f);
                }
                else
                {
                    feedbackBuffer.setSample (channel, feedbackWritePosition,
                                              juce::jlimit (-1.0f, 1.0f, accumulated + wetTexture * feedbackWriteGain * feedbackTrim));
                }
            }
        }

        if (diagnosticOptions.enabled)
            diagnosticStats.processedSamples = absoluteSamplePosition;
    }

private:
    struct Segment
    {
        bool active = false;
        int phaseSamples = 0;
        int lengthSamples = 0;
        int sourceLengthSamples = 0;
        int grainSizeSamples = 0;
        int analysisHopSamples = 0;
        float synthesisHopSamples = 0.0f;
        int endReadPosition = 0;
    };

    void ensureScratchSize (int numChannels, int numSamples)
    {
        if (reverseScratch.getNumChannels() != numChannels || reverseScratch.getNumSamples() < numSamples)
            reverseScratch.setSize (juce::jmax (1, numChannels), numSamples, false, true, true);

        if (reverbScratch.getNumChannels() != numChannels || reverbScratch.getNumSamples() < numSamples)
            reverbScratch.setSize (juce::jmax (1, numChannels), numSamples, false, true, true);

        if (static_cast<int> (sampleWritePositions.size()) < numSamples)
            sampleWritePositions.resize (static_cast<size_t> (numSamples), 0);
    }

    void updateParameters()
    {
        const auto presenceAmount = std::sqrt (amount);
        const auto feedbackAmount = std::pow (amount, 1.2f);
        const auto repetitionAmount = std::pow (amount, 0.75f);

        sourceSegmentLengthSamples = juce::jlimit (32, ringSize / 4, msToSamples (88.0f + presenceAmount * 44.0f));
        grainSizeSamples = juce::jlimit (32, sourceSegmentLengthSamples,
                                         msToSamples (18.0f + presenceAmount * 14.0f));
        analysisHopSamples = juce::jlimit (8, juce::jmax (8, grainSizeSamples - 1),
                                           juce::roundToInt (static_cast<float> (grainSizeSamples) * 0.28f));
        synthesisHopSamples = static_cast<float> (analysisHopSamples);
        segmentLengthSamples = sourceSegmentLengthSamples;
        segmentFadeSamples = juce::jlimit (8, juce::jmax (8, segmentLengthSamples / 3),
                                           msToSamples (4.0f + presenceAmount * 8.0f));
        captureDelaySamples = juce::jlimit (sourceSegmentLengthSamples + 16, ringSize / 2, msToSamples (105.0f + presenceAmount * 24.0f));
        repeatIntervalSamples = juce::jlimit (juce::jmax (16, segmentLengthSamples / 8), ringSize / 2,
                                              msToSamples (92.0f - repetitionAmount * 38.0f));
        feedbackDelaySamples = juce::jlimit (sourceSegmentLengthSamples + 16, ringSize / 2, msToSamples (122.0f - repetitionAmount * 22.0f));
        stereoOffsetSamples = juce::jlimit (0, juce::jmax (0, sourceSegmentLengthSamples / 10), msToSamples (1.0f + presenceAmount * 1.8f));

        directReverseLevel = juce::jmap (presenceAmount, 0.28f, 1.08f);
        reverseSendLevel = juce::jmap (presenceAmount, 0.24f, 0.96f);
        companionDirectLevel = juce::jmap (presenceAmount, 0.08f, 0.28f);
        companionSendLevel = juce::jmap (presenceAmount, 0.04f, 0.18f);
        tailMix = juce::jmap (presenceAmount, 0.24f, 0.74f);
        feedbackGain = juce::jmap (feedbackAmount, 0.0f, 0.18f);
        feedbackInputAmount = juce::jmap (feedbackAmount, 0.12f, 0.24f);
        feedbackWriteGain = juce::jmap (feedbackAmount, 0.05f, 0.11f);
        delayInputAlpha = juce::jmap (presenceAmount, 0.24f, 0.12f);

        wetBlend = juce::jmap (presenceAmount, 0.12f, 0.58f);
        wetPreGain = juce::jmap (presenceAmount, 1.02f, 1.16f);
        wetTrim = juce::jmap (presenceAmount, 1.0f, 0.82f);
        feedbackTrim = juce::jmap (presenceAmount, 1.0f, 0.76f);
        dryThroughGain = juce::jmap (presenceAmount, 1.0f, 0.95f);
        wetDrive = juce::jmap (presenceAmount, 1.02f, 1.10f);
        mixDrive = juce::jmap (presenceAmount, 1.02f, 1.08f);
        wetSmoothingAlpha = juce::jmap (presenceAmount, 0.18f, 0.30f);

        juce::dsp::Reverb::Parameters parameters;
        parameters.roomSize = juce::jmap (presenceAmount, 0.30f, 0.70f);
        parameters.damping = juce::jmap (presenceAmount, 0.14f, 0.28f);
        parameters.wetLevel = juce::jmap (presenceAmount, 0.18f, 0.42f);
        parameters.dryLevel = 0.0f;
        parameters.width = 1.0f;
        parameters.freezeMode = 0.0f;
        glueReverb.setParameters (parameters);

        if (! currentSegment.active)
            triggerCountdownSamples = juce::jlimit (0, juce::jmax (1, ringSize - 1), triggerCountdownSamples);
    }

    void startSegment()
    {
        currentSegment.active = true;
        currentSegment.phaseSamples = 0;
        currentSegment.lengthSamples = segmentLengthSamples;
        currentSegment.sourceLengthSamples = sourceSegmentLengthSamples;
        currentSegment.grainSizeSamples = grainSizeSamples;
        currentSegment.analysisHopSamples = analysisHopSamples;
        currentSegment.synthesisHopSamples = synthesisHopSamples;
        currentSegment.endReadPosition = wrapIndex (writePosition - captureDelaySamples);

        if (diagnosticOptions.enabled)
        {
            ++diagnosticStats.segmentEventCount;
            diagnosticStats.segmentStartSamples.push_back (absoluteSamplePosition);
        }
    }

    float computeSegmentEnvelope() const
    {
        if (! currentSegment.active || currentSegment.lengthSamples <= 1)
            return 0.0f;

        const auto fadeSamples = juce::jmax (1, juce::jmin (segmentFadeSamples, currentSegment.lengthSamples / 2));
        const auto phase = static_cast<float> (currentSegment.phaseSamples);
        const auto length = static_cast<float> (currentSegment.lengthSamples);

        const auto fadeIn = juce::jlimit (0.0f, 1.0f, (phase + 0.5f) / static_cast<float> (fadeSamples));
        const auto fadeOut = juce::jlimit (0.0f, 1.0f, ((length - phase) - 0.5f) / static_cast<float> (fadeSamples));
        const auto edgeEnvelope = juce::jmin (fadeIn, fadeOut);
        return edgeEnvelope * edgeEnvelope * (3.0f - 2.0f * edgeEnvelope);
    }

    float renderReverseTextureSample (int channel) const
    {
        return renderGranularTextureSample (channel, true, 0.0f);
    }

    float renderCompanionTextureSample (int channel) const
    {
        const auto primary = renderGranularTextureSample (channel, false, currentSegment.synthesisHopSamples * 0.35f);
        const auto secondary = renderGranularTextureSample (channel, false, currentSegment.synthesisHopSamples * 0.95f);
        return primary * 0.68f + secondary * 0.32f;
    }

    float renderGranularTextureSample (int channel, bool reverse, float phaseOffsetSamples) const
    {
        const auto offset = channel == 0 ? 0 : stereoOffsetSamples;
        const auto outputPosition = wrapOutputPhase (static_cast<float> (currentSegment.phaseSamples) + phaseOffsetSamples);
        const auto synthesisHop = juce::jmax (1.0f, currentSegment.synthesisHopSamples);
        const auto centerGrain = juce::jmax (0, static_cast<int> (std::floor (outputPosition / synthesisHop)));
        const auto segmentStartPosition = wrapIndex (currentSegment.endReadPosition - currentSegment.sourceLengthSamples + 1);

        float sample = 0.0f;
        float weightSum = 0.0f;

        for (int grainIndex = juce::jmax (0, centerGrain - 2); grainIndex <= centerGrain + 1; ++grainIndex)
        {
            const auto grainOutputStart = static_cast<float> (grainIndex) * synthesisHop;
            const auto localOutputPosition = outputPosition - grainOutputStart;

            if (localOutputPosition < 0.0f || localOutputPosition >= static_cast<float> (currentSegment.grainSizeSamples))
                continue;

            const auto sourceOffset = grainIndex * currentSegment.analysisHopSamples;

            if (sourceOffset >= currentSegment.sourceLengthSamples)
                continue;

            const auto sourceDistance = juce::jmin (currentSegment.sourceLengthSamples - 1,
                                                    sourceOffset + juce::roundToInt (localOutputPosition));
            const auto readPosition = reverse
                                        ? wrapIndex (currentSegment.endReadPosition - sourceDistance - offset)
                                        : wrapIndex (segmentStartPosition + sourceDistance + offset);
            const auto grainPhase = (localOutputPosition + 0.5f)
                                  / static_cast<float> (juce::jmax (1, currentSegment.grainSizeSamples));
            const auto envelope = std::sin (grainPhase * juce::MathConstants<float>::pi);

            sample += historyBuffer.getSample (channel, readPosition) * envelope;
            weightSum += envelope;
        }

        if (weightSum <= 0.0f)
            return 0.0f;

        return sample / weightSum;
    }

    float wrapOutputPhase (float phase) const
    {
        if (currentSegment.lengthSamples <= 0)
            return 0.0f;

        while (phase < 0.0f)
            phase += static_cast<float> (currentSegment.lengthSamples);

        return std::fmod (phase, static_cast<float> (currentSegment.lengthSamples));
    }

    static float softClip (float sample, float drive)
    {
        const auto driven = sample * drive;
        return std::tanh (driven) / juce::jmax (0.0001f, drive);
    }

    int wrapIndex (int index) const
    {
        while (index < 0)
            index += ringSize;

        return index % ringSize;
    }

    int msToSamples (float milliseconds) const
    {
        return juce::roundToInt ((milliseconds / 1000.0f) * static_cast<float> (sampleRate));
    }

    double sampleRate = 44100.0;
    int ringSize = 0;
    int writePosition = 0;
    int segmentLengthSamples = 4096;
    int sourceSegmentLengthSamples = 4096;
    int grainSizeSamples = 1024;
    int analysisHopSamples = 256;
    int segmentFadeSamples = 256;
    int captureDelaySamples = 8192;
    int repeatIntervalSamples = 8192;
    int feedbackDelaySamples = 8192;
    int triggerCountdownSamples = 8192;
    int stereoOffsetSamples = 0;

    juce::AudioBuffer<float> historyBuffer;
    juce::AudioBuffer<float> feedbackBuffer;
    juce::AudioBuffer<float> reverseScratch;
    juce::AudioBuffer<float> reverbScratch;
    std::vector<int> sampleWritePositions;
    std::vector<float> delayFeedState;
    std::vector<float> wetOutputState;
    juce::dsp::Reverb glueReverb;
    Segment currentSegment;
    PacketGlitchDiagnosticOptions diagnosticOptions;
    PacketGlitchDiagnosticStats diagnosticStats;
    std::int64_t absoluteSamplePosition = 0;

    float amount = 0.25f;
    float synthesisHopSamples = 384.0f;
    float directReverseLevel = 0.30f;
    float reverseSendLevel = 0.25f;
    float companionDirectLevel = 0.08f;
    float companionSendLevel = 0.05f;
    float tailMix = 0.08f;
    float feedbackGain = 0.08f;
    float feedbackInputAmount = 0.24f;
    float feedbackWriteGain = 0.12f;
    float delayInputAlpha = 0.20f;
    float wetBlend = 0.35f;
    float wetPreGain = 1.1f;
    float wetTrim = 0.92f;
    float feedbackTrim = 0.90f;
    float dryThroughGain = 0.96f;
    float wetDrive = 1.15f;
    float mixDrive = 1.04f;
    float wetSmoothingAlpha = 0.24f;
    bool bypassed = false;
};
