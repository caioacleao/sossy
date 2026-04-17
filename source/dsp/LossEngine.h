#pragma once

#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

#include "DegradationSettings.h"
#include "LossDiagnostics.h"

class LossEngine
{
public:
    void prepare (double newSampleRate, int, int numChannels)
    {
        sampleRate = juce::jmax (1.0, newSampleRate);

        const auto channels = static_cast<size_t> (juce::jmax (1, numChannels));
        lowPassFilters.resize (channels);
        highPassFilters.resize (channels);
        channelState.resize (channels);
        delayWritePosition.assign (channels, 0);

        const auto delaySamples = juce::jmax (1, millisecondsToSamples (maximumChorusDelayMs));
        modulationDelayBuffer.setSize (static_cast<int> (channels), delaySamples + 4, false, true, true);

        updateSplitFilters();
        reset();
    }

    void reset()
    {
        for (auto& filter : lowPassFilters)
        {
            filter.coefficients = lowPassCoefficients;
            filter.reset();
        }

        for (auto& filter : highPassFilters)
        {
            filter.coefficients = highPassCoefficients;
            filter.reset();
        }

        for (auto& state : channelState)
            state = {};

        sharedStereoState = {};
        std::fill (delayWritePosition.begin(), delayWritePosition.end(), 0);
        modulationDelayBuffer.clear();

        absoluteSampleCounter = 0;
        diagnosticStats.reset();
    }

    void setParameters (float newLossAmount,
                        float newLossSpeed,
                        float newJitterDepth,
                        float newPreEchoBloom,
                        LossMode newLossMode,
                        WeightingMode newWeightingMode,
                        StereoMode newStereoMode,
                        bool shouldBypass)
    {
        bypassed = shouldBypass;
        lossAmount = juce::jlimit (0.0f, 1.0f, newLossAmount);
        lossSpeed = juce::jlimit (0.0f, 1.0f, newLossSpeed);
        jitterDepth = juce::jlimit (0.0f, 1.0f, newJitterDepth);
        preEchoBloom = juce::jlimit (0.0f, 1.0f, newPreEchoBloom);
        lossMode = newLossMode;
        weightingMode = newWeightingMode;
        stereoMode = newStereoMode;
    }

    void setDiagnosticOptions (const LossDiagnosticOptions& newOptions)
    {
        diagnosticOptions = newOptions;
    }

    const LossDiagnosticStats& getDiagnosticStats() const noexcept
    {
        return diagnosticStats;
    }

    void accumulateMixedPeak (const juce::AudioBuffer<float>& buffer)
    {
        if (! diagnosticOptions.enabled)
            return;

        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            const auto* samples = buffer.getReadPointer (channel);

            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
                diagnosticStats.mixedPeak = juce::jmax (diagnosticStats.mixedPeak, std::abs (samples[sample]));
        }
    }

    void process (juce::AudioBuffer<float>& buffer)
    {
        if (bypassed || (lossAmount <= 0.0005f && preEchoBloom <= 0.0005f))
            return;

        const auto amountShape = std::pow (lossAmount, 1.60f);
        const auto tuning = makeTuning (amountShape, lossSpeed, lossMode, weightingMode);

        if (stereoMode == StereoMode::dualMono || buffer.getNumChannels() == 1)
        {
            processDualMono (buffer, tuning);
            return;
        }

        processSharedStereo (buffer, tuning);
    }

private:
    enum class StallPhase
    {
        normal,
        capturing,
        holding,
        releasing
    };

    struct BandState
    {
        static constexpr int jitterBufferSize = 256;
        static constexpr int stallBufferSize = 2048;
        static constexpr int bloomBufferSize = 1024;

        float accumulator = 0.0f;
        float held = 0.0f;
        float smear = 0.0f;
        float detailBlur = 0.0f;
        int frameSamples = 0;
        std::array<float, jitterBufferSize> jitterBuffer {};
        int jitterWritePosition = 0;
        float jitterCurrentOffset = 0.0f;
        float jitterTargetOffset = 0.0f;
        float jitterCurrentBlend = 0.0f;
        float jitterTargetBlend = 0.0f;
        float jitterCurrentNoise = 0.0f;
        float jitterTargetNoise = 0.0f;
        std::uint32_t jitterSeed = 0x12345678u;
        std::array<float, stallBufferSize> stallBuffer {};
        StallPhase stallPhase = StallPhase::normal;
        int stallWritePosition = 0;
        int stallCaptureLength = 0;
        int stallCaptureSamplesRemaining = 0;
        int stallCapturedSamples = 0;
        int stallPlaybackPosition = 0;
        int stallHoldSamplesRemaining = 0;
        int stallAttackSamplesRemaining = 0;
        int stallReleaseSamplesRemaining = 0;
        int stallCooldownSamplesRemaining = 0;
        float stallSmoothedSample = 0.0f;
        float stallReleaseStart = 0.0f;
        std::uint32_t stallSeed = 0x9e3779b9u;
        std::array<float, bloomBufferSize> bloomBuffer {};
        int bloomWritePosition = 0;
        float bloomFastEnvelope = 0.0f;
        float bloomSlowEnvelope = 0.0f;
        float bloomTrail = 0.0f;
        float bloomBody = 0.0f;
    };

    struct ChannelState
    {
        BandState low;
        BandState mid;
        BandState high;
        float reconstructionA = 0.0f;
        float reconstructionB = 0.0f;
        float postBlur = 0.0f;
        float speakerLow = 0.0f;
        float speakerPresence = 0.0f;
        float speakerAir = 0.0f;
        float earbudSoftened = 0.0f;
        float earbudTransient = 0.0f;
        float chorusInputLow = 0.0f;
        float chorusToneLow = 0.0f;
        float chorusPhaseA = 0.0f;
        float chorusPhaseB = 1.7f;
        float chorusDelayA = 0.0f;
        float chorusDelayB = 0.0f;
        float chorusMixSmoothed = 0.0f;
        float chorusWetSmoothed = 0.0f;
        float previousChorus = 0.0f;
        float previousRendered = 0.0f;
    };

    struct BandTuning
    {
        int frameLengthSamples = 1;
        float updateBlend = 0.5f;
        float smearAlpha = 0.1f;
        float detailRetention = 0.5f;
        float detailBlurAlpha = 0.1f;
        float detailBlurMix = 0.2f;
        float quantizationSteps = 64.0f;
    };

    struct EngineTuning
    {
        struct JitterBandTuning
        {
            float maxOffsetSamples = 0.0f;
            float blend = 0.0f;
            float smoothing = 0.08f;
            float noiseAmount = 0.0f;
        };

        struct StallBandTuning
        {
            float eventChance = 0.0f;
            int minCaptureSamples = 0;
            int maxCaptureSamples = 0;
            int minHoldRepeats = 1;
            int maxHoldRepeats = 1;
            int attackSamples = 0;
            int releaseSamples = 0;
            int minCooldownSamples = 0;
            int maxCooldownSamples = 0;
            float playbackSmoothing = 0.18f;
            float wetMix = 0.0f;
        };

        struct BloomBandTuning
        {
            float baseDelaySamples = 0.0f;
            float mix = 0.0f;
            float fastAlpha = 0.3f;
            float slowAlpha = 0.06f;
            float trailSmoothing = 0.2f;
            float trailDecay = 0.99f;
            float trailGain = 0.0f;
            float bodyAlpha = 0.08f;
        };

        BandTuning low;
        BandTuning mid;
        BandTuning high;
        JitterBandTuning lowJitter;
        JitterBandTuning midJitter;
        JitterBandTuning highJitter;
        StallBandTuning lowStall;
        StallBandTuning midStall;
        StallBandTuning highStall;
        BloomBandTuning lowBloom;
        BloomBandTuning midBloom;
        BloomBandTuning highBloom;
        float midPresenceBoost = 1.0f;
        float airPresenceBoost = 1.0f;
        float reconstructionMix = 0.0f;
        float postBlurAlpha = 0.1f;
        float postBlurMix = 0.0f;
        float speakerLowAlpha = 0.1f;
        float speakerPresenceAlpha = 0.1f;
        float speakerAirAlpha = 0.1f;
        float speakerLowGain = 1.0f;
        float speakerPresenceGain = 1.0f;
        float speakerAirGain = 1.0f;
        float speakerTopGain = 1.0f;
        float earbudAttackAlpha = 0.1f;
        float earbudReleaseAlpha = 0.2f;
        float earbudTransientAlpha = 0.2f;
        float earbudTransientMix = 0.2f;
        float wobbleRateHz = 0.0f;
        float chorusBaseDelayMs = 10.0f;
        float chorusExcursionMs = 3.0f;
        float chorusMix = 0.0f;
        float chorusAirBoost = 0.0f;
        float chorusVoiceBlend = 0.35f;
        float chorusMotionSmoothing = 0.02f;
        float chorusWetSmoothing = 0.1f;
        float chorusDeltaLimit = 0.06f;
        float chorusOutputTrim = 1.0f;
        float outputTrim = 1.0f;
        bool useDigitalBlizzard = false;
    };

    struct BandProcessResult
    {
        float sample = 0.0f;
        bool frameUpdated = false;
    };

    static constexpr float lowSplitFrequencyHz = 420.0f;
    static constexpr float highSplitFrequencyHz = 4200.0f;
    static constexpr float largeDeltaThreshold = 0.16f;
    static constexpr int maxStoredFrameEvents = 8192;
    static constexpr float maximumChorusDelayMs = 64.0f;

    static float quantize (float sample, float steps)
    {
        const auto clampedSteps = juce::jmax (6.0f, steps);
        const auto stepSize = 2.0f / clampedSteps;
        return std::round (sample / stepSize) * stepSize;
    }

    float cutoffToAlpha (float cutoffHz) const
    {
        const auto clampedCutoff = juce::jlimit (20.0f, 20000.0f, cutoffHz);
        return 1.0f - std::exp (-2.0f * static_cast<float> (juce::MathConstants<double>::pi)
                                * clampedCutoff
                                / static_cast<float> (sampleRate));
    }

    float advancePhase (float& phase, float rateHz, float offset) const
    {
        if (rateHz <= 0.0f)
            return 0.0f;

        const auto phaseIncrement = static_cast<float> (juce::MathConstants<double>::twoPi)
                                  * rateHz
                                  / static_cast<float> (sampleRate);
        phase = std::fmod (phase + phaseIncrement,
                           static_cast<float> (juce::MathConstants<double>::twoPi));

        const auto modulatedPhase = phase + offset;
        return 0.72f * std::sin (modulatedPhase) + 0.28f * std::sin (modulatedPhase * 1.91f + 0.4f);
    }

    float readInterpolatedDelaySample (const float* delayData, int bufferSize, int writePosition, float delaySamples) const
    {
        auto readPosition = static_cast<float> (writePosition) - delaySamples;

        while (readPosition < 0.0f)
            readPosition += static_cast<float> (bufferSize);

        const auto index0 = static_cast<int> (readPosition) % bufferSize;
        const auto index1 = (index0 + 1) % bufferSize;
        const auto fraction = readPosition - static_cast<float> (index0);
        return juce::jmap (fraction, delayData[index0], delayData[index1]);
    }

    static float nextRandomSigned (std::uint32_t& seed)
    {
        seed = seed * 1664525u + 1013904223u;
        const auto normalized = static_cast<float> ((seed >> 8) & 0x00ffffffu) / static_cast<float> (0x00ffffffu);
        return normalized * 2.0f - 1.0f;
    }

    float readInterpolatedJitterSample (const BandState& state, float delaySamples) const
    {
        const auto bufferSize = static_cast<int> (state.jitterBuffer.size());
        auto readPosition = static_cast<float> (state.jitterWritePosition) - delaySamples;

        while (readPosition < 0.0f)
            readPosition += static_cast<float> (bufferSize);

        const auto index0 = static_cast<int> (readPosition) % bufferSize;
        const auto index1 = (index0 + 1) % bufferSize;
        const auto fraction = readPosition - static_cast<float> (index0);
        return juce::jmap (fraction, state.jitterBuffer[static_cast<size_t> (index0)], state.jitterBuffer[static_cast<size_t> (index1)]);
    }

    float readInterpolatedBloomSample (const BandState& state, float delaySamples) const
    {
        const auto bufferSize = static_cast<int> (state.bloomBuffer.size());
        auto readPosition = static_cast<float> (state.bloomWritePosition) - delaySamples;

        while (readPosition < 0.0f)
            readPosition += static_cast<float> (bufferSize);

        const auto index0 = static_cast<int> (readPosition) % bufferSize;
        const auto index1 = (index0 + 1) % bufferSize;
        const auto fraction = readPosition - static_cast<float> (index0);
        return juce::jmap (fraction,
                           state.bloomBuffer[static_cast<size_t> (index0)],
                           state.bloomBuffer[static_cast<size_t> (index1)]);
    }

    static int randomRange (std::uint32_t& seed, int minimum, int maximum)
    {
        if (maximum <= minimum)
            return minimum;

        const auto randomNormalized = 0.5f + 0.5f * nextRandomSigned (seed);
        const auto value = minimum + static_cast<int> (std::floor (randomNormalized * static_cast<float> (maximum - minimum + 1)));
        return juce::jlimit (minimum, maximum, value);
    }

    float applyBandJitter (BandState& state,
                           float bandSample,
                           const EngineTuning::JitterBandTuning& tuning,
                           bool frameUpdated)
    {
        state.jitterBuffer[static_cast<size_t> (state.jitterWritePosition)] = bandSample;
        state.jitterWritePosition = (state.jitterWritePosition + 1) % static_cast<int> (state.jitterBuffer.size());

        if (tuning.blend <= 0.0001f || tuning.maxOffsetSamples <= 0.5f)
            return bandSample;

        if (frameUpdated)
        {
            const auto randomA = 0.5f + 0.5f * nextRandomSigned (state.jitterSeed);
            const auto randomB = 0.5f + 0.5f * nextRandomSigned (state.jitterSeed);
            const auto randomC = nextRandomSigned (state.jitterSeed);
            state.jitterTargetOffset = 1.0f + randomA * tuning.maxOffsetSamples;
            state.jitterTargetBlend = tuning.blend * (0.60f + 0.40f * randomB);
            state.jitterTargetNoise = tuning.noiseAmount * randomC;
        }

        state.jitterCurrentOffset += (state.jitterTargetOffset - state.jitterCurrentOffset) * tuning.smoothing;
        state.jitterCurrentBlend += (state.jitterTargetBlend - state.jitterCurrentBlend) * tuning.smoothing;
        state.jitterCurrentNoise += (state.jitterTargetNoise - state.jitterCurrentNoise) * tuning.smoothing;

        const auto delayed = readInterpolatedJitterSample (state, state.jitterCurrentOffset);
        const auto spectralSnow = (delayed - bandSample) * (0.45f + 0.55f * std::abs (state.jitterCurrentNoise));
        const auto jittered = delayed + spectralSnow + state.jitterCurrentNoise * 0.05f;
        return juce::jmap (juce::jlimit (0.0f, 0.92f, state.jitterCurrentBlend), bandSample, jittered);
    }

    float applyBandStall (BandState& state,
                          float bandSample,
                          const EngineTuning::StallBandTuning& tuning,
                          bool frameUpdated)
    {
        if (state.stallCooldownSamplesRemaining > 0)
            --state.stallCooldownSamplesRemaining;

        if (state.stallPhase == StallPhase::normal
            && frameUpdated
            && tuning.eventChance > 0.0f
            && state.stallCooldownSamplesRemaining <= 0
            && (0.5f + 0.5f * nextRandomSigned (state.stallSeed)) < tuning.eventChance)
        {
            state.stallPhase = StallPhase::capturing;
            state.stallCaptureLength = juce::jlimit (8,
                                                     BandState::stallBufferSize,
                                                     randomRange (state.stallSeed, tuning.minCaptureSamples, tuning.maxCaptureSamples));
            state.stallCaptureSamplesRemaining = state.stallCaptureLength;
            state.stallCapturedSamples = 0;
            state.stallWritePosition = 0;

            if (diagnosticOptions.enabled)
                diagnosticStats.stallEventCount += 1;
        }

        switch (state.stallPhase)
        {
            case StallPhase::normal:
                state.stallSmoothedSample = bandSample;
                return bandSample;

            case StallPhase::capturing:
            {
                state.stallBuffer[static_cast<size_t> (state.stallWritePosition)] = bandSample;
                state.stallWritePosition = (state.stallWritePosition + 1) % BandState::stallBufferSize;
                state.stallCapturedSamples = juce::jmin (state.stallCapturedSamples + 1, state.stallCaptureLength);
                --state.stallCaptureSamplesRemaining;

                if (state.stallCaptureSamplesRemaining <= 0 && state.stallCapturedSamples > 0)
                {
                    state.stallPhase = StallPhase::holding;
                    state.stallPlaybackPosition = 0;
                    const auto repeats = juce::jmax (1, randomRange (state.stallSeed, tuning.minHoldRepeats, tuning.maxHoldRepeats));
                    state.stallHoldSamplesRemaining = juce::jmax (1, state.stallCapturedSamples * repeats);
                    state.stallAttackSamplesRemaining = tuning.attackSamples;
                    state.stallSmoothedSample = bandSample;
                }

                return bandSample;
            }

            case StallPhase::holding:
            {
                const auto captureLength = juce::jmax (1, state.stallCapturedSamples);
                const auto targetHeld = state.stallBuffer[static_cast<size_t> (state.stallPlaybackPosition % captureLength)];
                state.stallSmoothedSample += (targetHeld - state.stallSmoothedSample) * tuning.playbackSmoothing;

                state.stallPlaybackPosition = (state.stallPlaybackPosition + 1) % captureLength;
                --state.stallHoldSamplesRemaining;

                float heldOutput = state.stallSmoothedSample;

                if (state.stallAttackSamplesRemaining > 0)
                {
                    const auto attackProgress = 1.0f - static_cast<float> (state.stallAttackSamplesRemaining)
                                                          / static_cast<float> (juce::jmax (1, tuning.attackSamples));
                    heldOutput = juce::jmap (attackProgress, bandSample, heldOutput);
                    --state.stallAttackSamplesRemaining;
                }

                const auto mixed = juce::jmap (tuning.wetMix, bandSample, heldOutput);

                if (state.stallHoldSamplesRemaining <= 0)
                {
                    state.stallPhase = StallPhase::releasing;
                    state.stallReleaseSamplesRemaining = tuning.releaseSamples;
                    state.stallReleaseStart = mixed;
                    state.stallCooldownSamplesRemaining = randomRange (state.stallSeed, tuning.minCooldownSamples, tuning.maxCooldownSamples);
                }

                return mixed;
            }

            case StallPhase::releasing:
            {
                if (state.stallReleaseSamplesRemaining <= 0)
                {
                    state.stallPhase = StallPhase::normal;
                    state.stallSmoothedSample = bandSample;
                    return bandSample;
                }

                const auto releaseProgress = 1.0f - static_cast<float> (state.stallReleaseSamplesRemaining)
                                                       / static_cast<float> (juce::jmax (1, tuning.releaseSamples));
                const auto released = juce::jmap (releaseProgress, state.stallReleaseStart, bandSample);
                --state.stallReleaseSamplesRemaining;

                if (state.stallReleaseSamplesRemaining <= 0)
                    state.stallPhase = StallPhase::normal;

                state.stallSmoothedSample = released;
                return released;
            }
        }

        return bandSample;
    }

    float applyBandBloom (BandState& state,
                          float bandSample,
                          const EngineTuning::BloomBandTuning& tuning)
    {
        state.bloomBuffer[static_cast<size_t> (state.bloomWritePosition)] = bandSample;
        state.bloomWritePosition = (state.bloomWritePosition + 1) % static_cast<int> (state.bloomBuffer.size());

        if (tuning.mix <= 0.0001f || tuning.baseDelaySamples <= 0.5f)
            return bandSample;

        const auto delayedBody = readInterpolatedBloomSample (state, tuning.baseDelaySamples);
        const auto magnitude = std::abs (bandSample);
        state.bloomFastEnvelope += (magnitude - state.bloomFastEnvelope) * tuning.fastAlpha;
        state.bloomSlowEnvelope += (magnitude - state.bloomSlowEnvelope) * tuning.slowAlpha;
        state.bloomBody += (bandSample - state.bloomBody) * tuning.bodyAlpha;

        const auto transientAmount = juce::jmax (0.0f, state.bloomFastEnvelope - state.bloomSlowEnvelope);
        const auto transientEdge = bandSample - state.bloomBody;
        const auto trailTarget = transientEdge * transientAmount * tuning.trailGain;
        state.bloomTrail += (trailTarget - state.bloomTrail) * tuning.trailSmoothing;
        state.bloomTrail *= tuning.trailDecay;

        const auto body = juce::jmap (tuning.mix, bandSample, delayedBody);
        return body + state.bloomTrail * tuning.mix;
    }

    float applySpeakerVoicing (float wetSample, ChannelState& state, const EngineTuning& tuning) const
    {
        state.speakerLow += (wetSample - state.speakerLow) * tuning.speakerLowAlpha;
        state.speakerPresence += (wetSample - state.speakerPresence) * tuning.speakerPresenceAlpha;
        state.speakerAir += (wetSample - state.speakerAir) * tuning.speakerAirAlpha;

        const auto lowBand = state.speakerLow;
        const auto presenceBand = state.speakerPresence - state.speakerLow;
        const auto airBand = state.speakerAir - state.speakerPresence;
        const auto topBand = wetSample - state.speakerAir;

        return lowBand * tuning.speakerLowGain
             + presenceBand * tuning.speakerPresenceGain
             + airBand * tuning.speakerAirGain
             + topBand * tuning.speakerTopGain;
    }

    float applyEarbudTransientSoftening (float voicedWet, ChannelState& state, const EngineTuning& tuning) const
    {
        const auto currentMagnitude = std::abs (state.earbudSoftened);
        const auto targetMagnitude = std::abs (voicedWet);
        const auto alpha = targetMagnitude > currentMagnitude ? tuning.earbudAttackAlpha
                                                              : tuning.earbudReleaseAlpha;

        state.earbudSoftened += (voicedWet - state.earbudSoftened) * alpha;
        const auto transientResidual = voicedWet - state.earbudSoftened;
        state.earbudTransient += (transientResidual - state.earbudTransient) * tuning.earbudTransientAlpha;

        return state.earbudSoftened + state.earbudTransient * tuning.earbudTransientMix;
    }

    float applyPostLossChorus (float wetSample, int channel, ChannelState& state, const EngineTuning& tuning)
    {
        if (tuning.chorusMix <= 0.0f || modulationDelayBuffer.getNumSamples() <= 4)
            return wetSample;

        auto* delayData = modulationDelayBuffer.getWritePointer (juce::jlimit (0, modulationDelayBuffer.getNumChannels() - 1, channel));
        auto& writePosition = delayWritePosition[static_cast<size_t> (juce::jlimit (0, static_cast<int> (delayWritePosition.size()) - 1, channel))];
        const auto bufferSize = modulationDelayBuffer.getNumSamples();

        state.chorusInputLow += (wetSample - state.chorusInputLow) * 0.032f;
        const auto chorusInputAir = wetSample - state.chorusInputLow;
        const auto chorusDelayInput = wetSample * 0.24f + chorusInputAir * 0.76f;
        delayData[writePosition] = chorusDelayInput;

        const auto wobbleA = advancePhase (state.chorusPhaseA, tuning.wobbleRateHz, static_cast<float> (channel) * 0.31f);
        const auto wobbleB = advancePhase (state.chorusPhaseB, tuning.wobbleRateHz * 1.17f, 1.1f + static_cast<float> (channel) * 0.43f);

        const auto targetDelayA = juce::jlimit (1.0f,
                                                static_cast<float> (bufferSize - 3),
                                                (tuning.chorusBaseDelayMs + tuning.chorusExcursionMs * (0.5f + 0.5f * wobbleA))
                                                    * 0.001f * static_cast<float> (sampleRate));
        const auto targetDelayB = juce::jlimit (1.0f,
                                                static_cast<float> (bufferSize - 3),
                                                (tuning.chorusBaseDelayMs * 1.38f + tuning.chorusExcursionMs * 0.82f * (0.5f + 0.5f * wobbleB))
                                                    * 0.001f * static_cast<float> (sampleRate));

        if (state.chorusDelayA <= 0.0f)
            state.chorusDelayA = targetDelayA;

        if (state.chorusDelayB <= 0.0f)
            state.chorusDelayB = targetDelayB;

        state.chorusDelayA += (targetDelayA - state.chorusDelayA) * tuning.chorusMotionSmoothing;
        state.chorusDelayB += (targetDelayB - state.chorusDelayB) * tuning.chorusMotionSmoothing;

        const auto delayedA = readInterpolatedDelaySample (delayData, bufferSize, writePosition, state.chorusDelayA);
        const auto delayedB = readInterpolatedDelaySample (delayData, bufferSize, writePosition, state.chorusDelayB);

        auto chorusWet = delayedA * (1.0f - tuning.chorusVoiceBlend) + delayedB * tuning.chorusVoiceBlend;
        state.chorusToneLow += (chorusWet - state.chorusToneLow) * 0.032f;
        const auto chorusAir = chorusWet - state.chorusToneLow;
        chorusWet = chorusWet * 0.24f + chorusAir * (0.76f + tuning.chorusAirBoost);
        chorusWet *= tuning.chorusOutputTrim;
        chorusWet = std::tanh (chorusWet * 0.72f);
        state.chorusWetSmoothed += (chorusWet - state.chorusWetSmoothed) * tuning.chorusWetSmoothing;
        chorusWet = state.chorusWetSmoothed;

        state.chorusMixSmoothed += (tuning.chorusMix - state.chorusMixSmoothed) * 0.01f;
        const auto mixed = wetSample * (1.0f - state.chorusMixSmoothed) + chorusWet * state.chorusMixSmoothed;
        auto protectedMixed = wetSample * 0.28f + mixed * 0.72f;
        const auto delta = protectedMixed - state.previousChorus;
        protectedMixed = state.previousChorus + juce::jlimit (-tuning.chorusDeltaLimit, tuning.chorusDeltaLimit, delta);
        state.previousChorus = protectedMixed;

        writePosition = (writePosition + 1) % bufferSize;
        return protectedMixed;
    }

    int millisecondsToSamples (float milliseconds) const
    {
        return juce::jmax (1, juce::roundToInt (milliseconds * 0.001f * static_cast<float> (sampleRate)));
    }

    BandTuning makeBandTuning (float bandAmount, float bandBias, float frameScale, float smearScale) const
    {
        const auto effectiveAmount = juce::jlimit (0.0f, 1.0f, bandAmount * bandBias);
        const auto frameMs = juce::jmap (effectiveAmount, 8.0f, 42.0f * frameScale);

        BandTuning tuning;
        tuning.frameLengthSamples = millisecondsToSamples (frameMs);
        tuning.updateBlend = juce::jmap (effectiveAmount, 0.10f, 0.54f);
        tuning.smearAlpha = juce::jmap (effectiveAmount, 0.018f, 0.15f * smearScale);
        tuning.detailRetention = juce::jmap (effectiveAmount, 0.84f, 0.10f);
        tuning.detailBlurAlpha = juce::jmap (effectiveAmount, 0.022f, 0.10f * smearScale);
        tuning.detailBlurMix = juce::jmap (effectiveAmount, 0.24f, 0.88f * smearScale);
        tuning.quantizationSteps = juce::jmap (effectiveAmount, 124.0f, 14.0f);
        return tuning;
    }

    EngineTuning makeTuning (float amountShape, float speed, LossMode mode, WeightingMode weighting) const
    {
        EngineTuning tuning;
        const auto shapedSpeed = std::pow (speed, 0.82f);

        float coreScale = 1.0f;
        float voicingScale = 1.0f;
        float blurScale = 1.0f;
        float chorusScale = 1.0f;
        float bloomScale = 0.82f;
        float lowGainBias = 1.0f;
        float presenceBias = 1.0f;
        float airBias = 1.0f;
        const auto blizzardDepth = juce::jlimit (0.0f, 1.0f, std::pow (jitterDepth, 1.18f));

        switch (mode)
        {
            case LossMode::standard:
                break;
            case LossMode::portable:
                coreScale = 1.05f;
                voicingScale = 1.22f;
                blurScale = 0.96f;
                chorusScale = 0.94f;
                bloomScale = 0.64f;
                lowGainBias = 0.80f;
                presenceBias = 1.18f;
                airBias = 1.12f;
                break;
            case LossMode::streaming:
                coreScale = 1.22f;
                voicingScale = 1.08f;
                blurScale = 1.18f;
                chorusScale = 1.02f;
                bloomScale = 1.22f;
                lowGainBias = 0.88f;
                presenceBias = 1.10f;
                airBias = 1.04f;
                break;
            case LossMode::washed:
                coreScale = 1.12f;
                voicingScale = 1.06f;
                blurScale = 1.28f;
                chorusScale = 1.26f;
                bloomScale = 0.88f;
                lowGainBias = 0.84f;
                presenceBias = 1.08f;
                airBias = 1.20f;
                break;
            case LossMode::digitalBlizzard:
                coreScale = 1.28f;
                voicingScale = 1.04f;
                blurScale = 1.12f;
                chorusScale = 0.68f;
                bloomScale = 1.34f;
                lowGainBias = 0.70f;
                presenceBias = 1.22f;
                airBias = 1.28f;
                tuning.useDigitalBlizzard = true;
                break;
        }

        const auto weightingPerceptual = weighting == WeightingMode::perceptual;
        const auto coreDrive = juce::jlimit (0.0f, 1.32f,
                                             amountShape * juce::jmap (lossAmount, 0.95f, 1.20f) * coreScale);
        const auto voicingDrive = juce::jlimit (0.0f, 1.18f,
                                                std::pow (lossAmount, 2.05f) * juce::jmap (lossAmount, 0.90f, 1.22f) * voicingScale);
        const auto bloomShape = juce::jlimit (0.0f, 1.0f, std::pow (preEchoBloom, 1.45f) * bloomScale);

        const auto lowBias = weightingPerceptual ? 0.56f : 0.92f;
        const auto midBias = weightingPerceptual ? 1.84f : 1.02f;
        const auto highBias = weightingPerceptual ? 1.36f : 0.98f;

        tuning.low = makeBandTuning (coreDrive, lowBias, blurScale, blurScale);
        tuning.mid = makeBandTuning (coreDrive, midBias, blurScale, blurScale);
        tuning.high = makeBandTuning (coreDrive, highBias, blurScale, blurScale);

        tuning.low.detailRetention *= weightingPerceptual ? 0.60f : 0.76f;
        tuning.mid.detailRetention *= weightingPerceptual ? 0.76f : 0.84f;
        tuning.high.detailRetention *= weightingPerceptual ? 0.54f : 0.72f;
        tuning.low.detailBlurMix *= weightingPerceptual ? 1.26f : 1.08f;
        tuning.high.detailBlurMix *= weightingPerceptual ? 1.34f : 1.10f;
        tuning.mid.quantizationSteps *= weightingPerceptual ? 0.68f : 0.86f;
        tuning.high.quantizationSteps *= weightingPerceptual ? 0.48f : 0.80f;

        if (tuning.useDigitalBlizzard)
        {
            tuning.low.frameLengthSamples = juce::jmax (1, tuning.low.frameLengthSamples / 2);
            tuning.mid.frameLengthSamples = juce::jmax (1, tuning.mid.frameLengthSamples / 3);
            tuning.high.frameLengthSamples = juce::jmax (1, tuning.high.frameLengthSamples / 4);
            tuning.mid.detailBlurMix *= 1.12f;
            tuning.high.detailBlurMix *= 1.20f;
            tuning.high.quantizationSteps *= 0.72f;
        }

        tuning.midPresenceBoost = juce::jmap (voicingDrive, 1.00f, 1.18f * presenceBias);
        tuning.airPresenceBoost = juce::jmap (voicingDrive, 1.00f, 1.14f * airBias);
        tuning.reconstructionMix = juce::jlimit (0.0f, 0.84f, juce::jmap (coreDrive, 0.08f, 0.82f));
        tuning.postBlurAlpha = juce::jmap (coreDrive, 0.018f, 0.12f * blurScale);
        tuning.postBlurMix = juce::jlimit (0.0f, 0.88f, juce::jmap (coreDrive, 0.06f, 0.86f * blurScale));

        tuning.speakerLowAlpha = cutoffToAlpha (weightingPerceptual ? 230.0f : 320.0f);
        tuning.speakerPresenceAlpha = cutoffToAlpha (weightingPerceptual ? 3200.0f : 2400.0f);
        tuning.speakerAirAlpha = cutoffToAlpha (weightingPerceptual ? 8200.0f : 6200.0f);
        tuning.speakerLowGain = juce::jmap (voicingDrive, 0.98f, 0.36f * lowGainBias);
        tuning.speakerPresenceGain = juce::jmap (voicingDrive, 1.02f, 1.56f * presenceBias);
        tuning.speakerAirGain = juce::jmap (voicingDrive, 1.00f, 1.30f * airBias);
        tuning.speakerTopGain = juce::jmap (voicingDrive, weightingPerceptual ? 0.74f : 0.88f, weightingPerceptual ? 0.18f : 0.34f);

        const auto bloomDelayScale = 1.0f - 0.22f * shapedSpeed;
        const auto bloomWeightScale = weightingPerceptual ? 1.0f : 0.82f;
        tuning.lowBloom.baseDelaySamples = millisecondsToSamples (juce::jmap (bloomShape, 1.0f, 2.8f) * bloomDelayScale);
        tuning.midBloom.baseDelaySamples = millisecondsToSamples (juce::jmap (bloomShape, 2.4f, 6.0f) * bloomDelayScale);
        tuning.highBloom.baseDelaySamples = millisecondsToSamples (juce::jmap (bloomShape, 3.8f, 9.2f) * bloomDelayScale);
        tuning.lowBloom.mix = juce::jlimit (0.0f, 0.22f, bloomShape * 0.14f * bloomWeightScale);
        tuning.midBloom.mix = juce::jlimit (0.0f, 0.44f, bloomShape * 0.34f * bloomWeightScale);
        tuning.highBloom.mix = juce::jlimit (0.0f, 0.64f, bloomShape * 0.52f * bloomWeightScale);
        tuning.lowBloom.fastAlpha = 0.22f;
        tuning.midBloom.fastAlpha = 0.32f;
        tuning.highBloom.fastAlpha = 0.42f;
        tuning.lowBloom.slowAlpha = 0.035f;
        tuning.midBloom.slowAlpha = 0.055f;
        tuning.highBloom.slowAlpha = 0.075f;
        tuning.lowBloom.trailSmoothing = 0.30f;
        tuning.midBloom.trailSmoothing = 0.24f;
        tuning.highBloom.trailSmoothing = 0.18f;
        tuning.lowBloom.trailDecay = 0.982f;
        tuning.midBloom.trailDecay = 0.988f;
        tuning.highBloom.trailDecay = 0.992f;
        tuning.lowBloom.trailGain = 0.18f * bloomShape;
        tuning.midBloom.trailGain = 0.56f * bloomShape * presenceBias;
        tuning.highBloom.trailGain = 0.88f * bloomShape * airBias;
        tuning.lowBloom.bodyAlpha = 0.12f;
        tuning.midBloom.bodyAlpha = 0.08f;
        tuning.highBloom.bodyAlpha = 0.05f;

        tuning.earbudAttackAlpha = juce::jmap (voicingDrive, 0.24f, 0.06f);
        tuning.earbudReleaseAlpha = juce::jmap (voicingDrive, 0.34f, 0.14f);
        tuning.earbudTransientAlpha = juce::jmap (voicingDrive, 0.26f, 0.10f);
        tuning.earbudTransientMix = juce::jmap (voicingDrive, 0.24f, 0.05f);

        tuning.wobbleRateHz = juce::jmap (shapedSpeed, 0.24f, 7.0f * chorusScale + 3.0f * shapedSpeed);
        tuning.chorusBaseDelayMs = juce::jmap (shapedSpeed, 18.0f, juce::jmax (3.6f, 7.6f - 1.8f * (chorusScale - 1.0f)));
        tuning.chorusExcursionMs = juce::jmap (shapedSpeed, 2.2f, 12.5f * chorusScale);
        tuning.chorusMix = juce::jlimit (0.0f, 0.84f, juce::jmap (shapedSpeed, 0.10f, 0.78f * chorusScale));
        tuning.chorusAirBoost = juce::jlimit (0.0f, 1.24f, juce::jmap (shapedSpeed, weightingPerceptual ? 0.36f : 0.18f,
                                                                        (weightingPerceptual ? 1.16f : 0.72f) * airBias));
        tuning.chorusVoiceBlend = juce::jmap (shapedSpeed, 0.32f, 0.58f);
        tuning.chorusMotionSmoothing = juce::jmap (shapedSpeed, 0.018f, 0.064f);
        tuning.chorusWetSmoothing = juce::jmap (shapedSpeed, 0.12f, 0.052f);
        tuning.chorusDeltaLimit = juce::jmap (shapedSpeed, 0.094f, 0.030f);
        tuning.chorusOutputTrim = juce::jmap (shapedSpeed, 0.82f, 0.68f);
        tuning.outputTrim = juce::jlimit (0.80f, 1.0f, juce::jmap (coreDrive, 1.0f, 0.88f));

        if (tuning.useDigitalBlizzard)
        {
            const auto jitterRateScale = 0.50f + 0.50f * shapedSpeed;
            const auto stallDepth = juce::jlimit (0.0f, 1.0f, std::pow (blizzardDepth, 1.32f) * std::pow (lossAmount, 1.08f));
            const auto stallDensity = stallDepth * (0.28f + 0.72f * shapedSpeed);
            const auto stallDurationScale = 1.15f - 0.52f * shapedSpeed;
            const auto stallAttackSamples = millisecondsToSamples (juce::jmap (stallDepth, 1.2f, 4.0f));
            const auto stallReleaseSamples = millisecondsToSamples (juce::jmap (stallDepth, 2.5f, 8.0f));
            const auto midCaptureMin = millisecondsToSamples (7.5f * stallDurationScale);
            const auto midCaptureMax = millisecondsToSamples (16.0f * stallDurationScale);
            const auto highCaptureMin = millisecondsToSamples (5.0f * stallDurationScale);
            const auto highCaptureMax = millisecondsToSamples (12.0f * stallDurationScale);
            const auto cooldownMin = millisecondsToSamples (juce::jmap (shapedSpeed, 130.0f, 34.0f));
            const auto cooldownMax = millisecondsToSamples (juce::jmap (shapedSpeed, 260.0f, 78.0f));

            tuning.lowJitter.maxOffsetSamples = juce::jmap (blizzardDepth, 0.0f, 6.0f * jitterRateScale);
            tuning.midJitter.maxOffsetSamples = juce::jmap (blizzardDepth, 0.0f, 18.0f * jitterRateScale);
            tuning.highJitter.maxOffsetSamples = juce::jmap (blizzardDepth, 0.0f, 34.0f * jitterRateScale);
            tuning.lowJitter.blend = juce::jmap (blizzardDepth, 0.0f, 0.16f);
            tuning.midJitter.blend = juce::jmap (blizzardDepth, 0.0f, weightingPerceptual ? 0.42f : 0.34f);
            tuning.highJitter.blend = juce::jmap (blizzardDepth, 0.0f, weightingPerceptual ? 0.68f : 0.54f);
            tuning.lowJitter.smoothing = juce::jmap (shapedSpeed, 0.026f, 0.090f);
            tuning.midJitter.smoothing = juce::jmap (shapedSpeed, 0.030f, 0.11f);
            tuning.highJitter.smoothing = juce::jmap (shapedSpeed, 0.036f, 0.13f);
            tuning.lowJitter.noiseAmount = juce::jmap (blizzardDepth, 0.0f, 0.020f);
            tuning.midJitter.noiseAmount = juce::jmap (blizzardDepth, 0.0f, 0.050f);
            tuning.highJitter.noiseAmount = juce::jmap (blizzardDepth, 0.0f, 0.090f);
            tuning.lowStall.eventChance = juce::jmap (stallDensity, 0.0f, weightingPerceptual ? 0.008f : 0.020f);
            tuning.midStall.eventChance = juce::jmap (stallDensity, 0.0f, weightingPerceptual ? 0.120f : 0.090f);
            tuning.highStall.eventChance = juce::jmap (stallDensity, 0.0f, weightingPerceptual ? 0.180f : 0.140f);
            tuning.lowStall.minCaptureSamples = millisecondsToSamples (10.0f * stallDurationScale);
            tuning.lowStall.maxCaptureSamples = millisecondsToSamples (18.0f * stallDurationScale);
            tuning.midStall.minCaptureSamples = midCaptureMin;
            tuning.midStall.maxCaptureSamples = midCaptureMax;
            tuning.highStall.minCaptureSamples = highCaptureMin;
            tuning.highStall.maxCaptureSamples = highCaptureMax;
            tuning.lowStall.minHoldRepeats = 1;
            tuning.lowStall.maxHoldRepeats = juce::jmax (1, juce::roundToInt (juce::jmap (1.0f - shapedSpeed, 1.0f, 3.0f)));
            tuning.midStall.minHoldRepeats = 1;
            tuning.midStall.maxHoldRepeats = juce::jmax (2, juce::roundToInt (juce::jmap (1.0f - shapedSpeed, 2.0f, 5.0f)));
            tuning.highStall.minHoldRepeats = 1;
            tuning.highStall.maxHoldRepeats = juce::jmax (2, juce::roundToInt (juce::jmap (1.0f - shapedSpeed, 3.0f, 6.0f)));
            tuning.lowStall.attackSamples = stallAttackSamples;
            tuning.midStall.attackSamples = stallAttackSamples;
            tuning.highStall.attackSamples = stallAttackSamples;
            tuning.lowStall.releaseSamples = stallReleaseSamples;
            tuning.midStall.releaseSamples = stallReleaseSamples;
            tuning.highStall.releaseSamples = stallReleaseSamples;
            tuning.lowStall.minCooldownSamples = cooldownMin;
            tuning.lowStall.maxCooldownSamples = cooldownMax;
            tuning.midStall.minCooldownSamples = cooldownMin;
            tuning.midStall.maxCooldownSamples = cooldownMax;
            tuning.highStall.minCooldownSamples = cooldownMin / 2;
            tuning.highStall.maxCooldownSamples = juce::jmax (cooldownMin / 2, cooldownMax / 2);
            tuning.lowStall.playbackSmoothing = juce::jmap (stallDepth, 0.14f, 0.22f);
            tuning.midStall.playbackSmoothing = juce::jmap (stallDepth, 0.18f, 0.28f);
            tuning.highStall.playbackSmoothing = juce::jmap (stallDepth, 0.22f, 0.34f);
            tuning.lowStall.wetMix = juce::jmap (stallDepth, 0.0f, weightingPerceptual ? 0.12f : 0.24f);
            tuning.midStall.wetMix = juce::jmap (stallDepth, 0.0f, weightingPerceptual ? 0.58f : 0.46f);
            tuning.highStall.wetMix = juce::jmap (stallDepth, 0.0f, weightingPerceptual ? 0.84f : 0.70f);
            tuning.midPresenceBoost *= 1.08f;
            tuning.airPresenceBoost *= 1.12f;
            tuning.reconstructionMix = juce::jlimit (0.0f, 0.92f, tuning.reconstructionMix + 0.08f * blizzardDepth);
            tuning.midBloom.mix = juce::jlimit (0.0f, 0.54f, tuning.midBloom.mix * (1.0f + 0.24f * blizzardDepth));
            tuning.highBloom.mix = juce::jlimit (0.0f, 0.74f, tuning.highBloom.mix * (1.0f + 0.32f * blizzardDepth));
            tuning.midBloom.trailGain *= 1.0f + 0.18f * blizzardDepth;
            tuning.highBloom.trailGain *= 1.0f + 0.26f * blizzardDepth;
            tuning.chorusMix *= 0.42f;
            tuning.chorusAirBoost *= 0.75f;
            tuning.outputTrim = juce::jlimit (0.72f, 1.0f, tuning.outputTrim - 0.08f * blizzardDepth);
        }

        if (mode == LossMode::washed)
        {
            tuning.chorusMix = juce::jlimit (0.0f, 0.88f, tuning.chorusMix * 1.12f);
            tuning.chorusAirBoost *= 1.08f;
        }

        return tuning;
    }

    BandProcessResult processBand (BandState& state, float inputSample, const BandTuning& tuning, bool trackFrameEvent)
    {
        state.accumulator += inputSample;
        state.frameSamples += 1;

        auto frameUpdated = false;

        if (state.frameSamples >= tuning.frameLengthSamples)
        {
            const auto averaged = state.accumulator / static_cast<float> (state.frameSamples);
            const auto quantized = quantize (averaged, tuning.quantizationSteps);
            state.held += (quantized - state.held) * tuning.updateBlend;
            state.accumulator = 0.0f;
            state.frameSamples = 0;
            frameUpdated = true;

            if (diagnosticOptions.enabled && trackFrameEvent)
            {
                diagnosticStats.frameEventCount += 1;

                if (static_cast<int> (diagnosticStats.frameUpdateSamples.size()) < maxStoredFrameEvents)
                    diagnosticStats.frameUpdateSamples.push_back (absoluteSampleCounter);
            }
        }

        state.smear += (state.held - state.smear) * tuning.smearAlpha;
        const auto detail = inputSample - state.smear;
        state.detailBlur += (detail - state.detailBlur) * tuning.detailBlurAlpha;
        const auto blurredDetail = detail * tuning.detailRetention + state.detailBlur * tuning.detailBlurMix;
        return { state.smear + blurredDetail, frameUpdated };
    }

    float renderWetSample (float input, int channel, ChannelState& state, const EngineTuning& tuning, bool trackDiagnostics)
    {
        auto& lowPass = lowPassFilters[static_cast<size_t> (juce::jlimit (0, static_cast<int> (lowPassFilters.size()) - 1, channel))];
        auto& highPass = highPassFilters[static_cast<size_t> (juce::jlimit (0, static_cast<int> (highPassFilters.size()) - 1, channel))];

        const auto lowBand = lowPass.processSample (input);
        const auto highBand = highPass.processSample (input);
        const auto midBand = input - lowBand - highBand;

        const auto lowResult = processBand (state.low, lowBand, tuning.low, false);
        const auto midResult = processBand (state.mid, midBand, tuning.mid, trackDiagnostics);
        const auto highResult = processBand (state.high, highBand, tuning.high, false);

        const auto jitteredLow = tuning.useDigitalBlizzard ? applyBandJitter (state.low, lowResult.sample, tuning.lowJitter, lowResult.frameUpdated)
                                                           : lowResult.sample;
        const auto jitteredMid = tuning.useDigitalBlizzard ? applyBandJitter (state.mid, midResult.sample, tuning.midJitter, midResult.frameUpdated)
                                                           : midResult.sample;
        const auto jitteredHigh = tuning.useDigitalBlizzard ? applyBandJitter (state.high, highResult.sample, tuning.highJitter, highResult.frameUpdated)
                                                            : highResult.sample;
        const auto stalledLow = tuning.useDigitalBlizzard ? applyBandStall (state.low, jitteredLow, tuning.lowStall, lowResult.frameUpdated)
                                                          : jitteredLow;
        const auto stalledMid = tuning.useDigitalBlizzard ? applyBandStall (state.mid, jitteredMid, tuning.midStall, midResult.frameUpdated)
                                                          : jitteredMid;
        const auto stalledHigh = tuning.useDigitalBlizzard ? applyBandStall (state.high, jitteredHigh, tuning.highStall, highResult.frameUpdated)
                                                           : jitteredHigh;
        const auto bloomedLow = applyBandBloom (state.low, stalledLow, tuning.lowBloom);
        const auto bloomedMid = applyBandBloom (state.mid, stalledMid, tuning.midBloom);
        const auto bloomedHigh = applyBandBloom (state.high, stalledHigh, tuning.highBloom);

        const auto stableCombined = lowResult.sample
                                  + midResult.sample * tuning.midPresenceBoost
                                  + highResult.sample * tuning.airPresenceBoost;
        const auto stalledCombined = stalledLow
                                   + stalledMid * tuning.midPresenceBoost
                                   + stalledHigh * tuning.airPresenceBoost;
        const auto bloomedCombined = bloomedLow
                                   + bloomedMid * tuning.midPresenceBoost
                                   + bloomedHigh * tuning.airPresenceBoost;
        const auto bandCombined = tuning.useDigitalBlizzard
                                ? juce::jmap (juce::jlimit (0.0f, 1.0f, jitterDepth), stableCombined, stalledCombined)
                                : stableCombined;
        const auto bloomedBandCombined = bloomedCombined;
        const auto reconstructed = bloomedBandCombined * 0.58f + state.reconstructionA * 0.28f + state.reconstructionB * 0.14f;
        const auto reconstructedMix = juce::jmap (tuning.reconstructionMix, bloomedBandCombined, reconstructed);
        state.reconstructionB = state.reconstructionA;
        state.reconstructionA = bloomedBandCombined;

        state.postBlur += (reconstructedMix - state.postBlur) * tuning.postBlurAlpha;
        const auto coreWet = juce::jmap (tuning.postBlurMix, reconstructedMix, state.postBlur);
        const auto voicedWet = applySpeakerVoicing (coreWet, state, tuning);
        const auto softenedWet = applyEarbudTransientSoftening (voicedWet, state, tuning);
        auto combined = applyPostLossChorus (softenedWet, channel, state, tuning);
        combined *= tuning.outputTrim;

        if (diagnosticOptions.enabled && trackDiagnostics)
        {
            diagnosticStats.processedSamples += 1;
            diagnosticStats.corePeak = juce::jmax (diagnosticStats.corePeak, std::abs (softenedWet));
            diagnosticStats.jitterPeak = juce::jmax (diagnosticStats.jitterPeak, std::abs ((jitteredLow + jitteredMid * tuning.midPresenceBoost + jitteredHigh * tuning.airPresenceBoost) - stableCombined));
            diagnosticStats.stallPeak = juce::jmax (diagnosticStats.stallPeak, std::abs (stalledCombined - (jitteredLow + jitteredMid * tuning.midPresenceBoost + jitteredHigh * tuning.airPresenceBoost)));
            diagnosticStats.bloomPeak = juce::jmax (diagnosticStats.bloomPeak, std::abs (bloomedCombined - bandCombined));
            diagnosticStats.chorusPeak = juce::jmax (diagnosticStats.chorusPeak, std::abs (combined - softenedWet));
            diagnosticStats.wetPeak = juce::jmax (diagnosticStats.wetPeak, std::abs (combined));

            if (std::abs (combined - state.previousRendered) >= largeDeltaThreshold)
                diagnosticStats.largeDeltaSamples += 1;

            state.previousRendered = combined;
            absoluteSampleCounter += 1;
        }

        return combined;
    }

    void processDualMono (juce::AudioBuffer<float>& buffer, const EngineTuning& tuning)
    {
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            auto& state = channelState[static_cast<size_t> (channel)];
            auto* samples = buffer.getWritePointer (channel);

            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
                samples[sample] = renderWetSample (samples[sample], channel, state, tuning, channel == 0);
        }
    }

    void processSharedStereo (juce::AudioBuffer<float>& buffer, const EngineTuning& tuning)
    {
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            float monoInput = 0.0f;

            for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
                monoInput += buffer.getSample (channel, sample);

            monoInput /= static_cast<float> (buffer.getNumChannels());
            const auto monoWet = renderWetSample (monoInput, 0, sharedStereoState, tuning, true);

            for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
                buffer.setSample (channel, sample, monoWet);
        }
    }

    void updateSplitFilters()
    {
        lowPassCoefficients = juce::dsp::IIR::Coefficients<float>::makeLowPass (sampleRate, lowSplitFrequencyHz);
        highPassCoefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass (sampleRate, highSplitFrequencyHz);

        for (auto& filter : lowPassFilters)
            filter.coefficients = lowPassCoefficients;

        for (auto& filter : highPassFilters)
            filter.coefficients = highPassCoefficients;
    }

    std::vector<juce::dsp::IIR::Filter<float>> lowPassFilters;
    std::vector<juce::dsp::IIR::Filter<float>> highPassFilters;
    std::vector<ChannelState> channelState;
    ChannelState sharedStereoState;
    std::vector<int> delayWritePosition;
    juce::AudioBuffer<float> modulationDelayBuffer;
    juce::dsp::IIR::Coefficients<float>::Ptr lowPassCoefficients;
    juce::dsp::IIR::Coefficients<float>::Ptr highPassCoefficients;

    double sampleRate = 44100.0;
    float lossAmount = 0.35f;
    float lossSpeed = 1.0f;
    float jitterDepth = 0.0f;
    float preEchoBloom = 0.0f;
    LossMode lossMode = LossMode::standard;
    WeightingMode weightingMode = WeightingMode::perceptual;
    StereoMode stereoMode = StereoMode::linkedStereo;
    bool bypassed = false;

    LossDiagnosticOptions diagnosticOptions;
    LossDiagnosticStats diagnosticStats;
    std::int64_t absoluteSampleCounter = 0;
};
