#pragma once

#include <array>

#include <JuceHeader.h>

#include "../dsp/DegradationSettings.h"

struct FactoryPreset
{
    const char* name = "";
    DegradationSettings settings {};
};

namespace FactoryPresets
{
inline DegradationSettings makeSettings (float inputGain,
                                         float filterLowHz,
                                         float filterHighHz,
                                         float lossAmount,
                                         float lossSpeed,
                                         float jitterDepth,
                                         float preEchoBloom,
                                         float lossGainDb,
                                         float autoGain,
                                         float gateThresholdDb,
                                         float mix,
                                         FilterSlope filterSlope,
                                         FilterMode filterMode,
                                         LossMode lossMode,
                                         WeightingMode weightingMode,
                                         StereoMode stereoMode)
{
    DegradationSettings settings;
    settings.inputGain = inputGain;
    settings.filterLowHz = filterLowHz;
    settings.filterHighHz = filterHighHz;
    settings.lossAmount = lossAmount;
    settings.lossSpeed = lossSpeed;
    settings.jitterDepth = jitterDepth;
    settings.preEchoBloom = preEchoBloom;
    settings.lossGainDb = lossGainDb;
    settings.autoGain = autoGain;
    settings.gateThresholdDb = gateThresholdDb;
    settings.mix = mix;
    settings.filterSlope = filterSlope;
    settings.filterMode = filterMode;
    settings.lossMode = lossMode;
    settings.weightingMode = weightingMode;
    settings.stereoMode = stereoMode;
    settings.bypassInputGain = false;
    settings.bypassFilter = false;
    settings.bypassLossEngine = false;
    settings.bypassOutputStage = false;
    return settings;
}

inline const std::array<FactoryPreset, 20>& all()
{
    static const std::array<FactoryPreset, 20> presets
    {
        FactoryPreset {
            "56k Stream",
            makeSettings (1.0f, 210.0f, 6200.0f, 0.78f, 0.54f, 0.0f, 0.36f, 1.5f, 0.72f, -38.0f, 1.0f,
                          FilterSlope::db36, FilterMode::norm, LossMode::streaming, WeightingMode::perceptual, StereoMode::linkedStereo)
        },
        FactoryPreset {
            "CD-R Rip",
            makeSettings (1.0f, 70.0f, 13200.0f, 0.58f, 0.34f, 0.0f, 0.22f, 0.8f, 0.40f, -44.0f, 1.0f,
                          FilterSlope::db24, FilterMode::norm, LossMode::standard, WeightingMode::flat, StereoMode::dualMono)
        },
        FactoryPreset {
            "Cheap Earbuds",
            makeSettings (1.0f, 260.0f, 7600.0f, 0.82f, 0.68f, 0.0f, 0.18f, 1.8f, 0.65f, -34.0f, 1.0f,
                          FilterSlope::db48, FilterMode::norm, LossMode::portable, WeightingMode::perceptual, StereoMode::linkedStereo)
        },
        FactoryPreset {
            "2007 Video",
            makeSettings (1.0f, 180.0f, 9200.0f, 0.72f, 0.76f, 0.0f, 0.52f, 1.0f, 0.58f, -36.0f, 1.0f,
                          FilterSlope::db24, FilterMode::invert, LossMode::streaming, WeightingMode::perceptual, StereoMode::mono)
        },
        FactoryPreset {
            "Pocket Radio",
            makeSettings (1.0f, 320.0f, 5400.0f, 0.88f, 0.46f, 0.0f, 0.14f, 2.2f, 0.70f, -32.0f, 1.0f,
                          FilterSlope::db48, FilterMode::norm, LossMode::portable, WeightingMode::perceptual, StereoMode::mono)
        },
        FactoryPreset {
            "Late-Night Laptop",
            makeSettings (1.0f, 150.0f, 8800.0f, 0.60f, 0.62f, 0.0f, 0.20f, 0.6f, 0.54f, -40.0f, 1.0f,
                          FilterSlope::db24, FilterMode::norm, LossMode::standard, WeightingMode::perceptual, StereoMode::linkedStereo)
        },
        FactoryPreset {
            "Mono Drum Room",
            makeSettings (1.0f, 120.0f, 6800.0f, 0.74f, 0.82f, 0.0f, 0.18f, 1.2f, 0.62f, -28.0f, 1.0f,
                          FilterSlope::db36, FilterMode::norm, LossMode::standard, WeightingMode::perceptual, StereoMode::mono)
        },
        FactoryPreset {
            "Washed Portable",
            makeSettings (1.0f, 240.0f, 7800.0f, 0.84f, 0.92f, 0.0f, 0.28f, 1.6f, 0.66f, -42.0f, 1.0f,
                          FilterSlope::db36, FilterMode::invert, LossMode::washed, WeightingMode::perceptual, StereoMode::linkedStereo)
        },
        FactoryPreset {
            "Digital Blizzard",
            makeSettings (1.0f, 320.0f, 2500.0f, 1.0f, 0.16f, 0.92f, 0.44f, 0.0f, 0.0f, -72.0f, 1.0f,
                          FilterSlope::db36, FilterMode::norm, LossMode::digitalBlizzard, WeightingMode::perceptual, StereoMode::linkedStereo)
        },
        FactoryPreset {
            "Phase Jitter",
            makeSettings (1.0f, 280.0f, 4200.0f, 0.74f, 0.38f, 0.58f, 0.30f, -1.0f, 0.22f, -56.0f, 1.0f,
                          FilterSlope::db24, FilterMode::norm, LossMode::digitalBlizzard, WeightingMode::flat, StereoMode::dualMono)
        },
        FactoryPreset {
            "Frozen Stream",
            makeSettings (1.0f, 220.0f, 5600.0f, 0.92f, 0.18f, 0.80f, 0.60f, 0.2f, 0.34f, -48.0f, 1.0f,
                          FilterSlope::db36, FilterMode::invert, LossMode::digitalBlizzard, WeightingMode::perceptual, StereoMode::mono)
        },
        FactoryPreset {
            "Whiteout Codec",
            makeSettings (1.0f, 380.0f, 3400.0f, 1.0f, 0.74f, 1.0f, 0.48f, 1.0f, 0.10f, -66.0f, 1.0f,
                          FilterSlope::db48, FilterMode::norm, LossMode::digitalBlizzard, WeightingMode::perceptual, StereoMode::dualMono)
        },
        FactoryPreset {
            "Buffer Choke",
            makeSettings (1.0f, 260.0f, 4300.0f, 0.94f, 0.22f, 0.86f, 0.54f, 0.2f, 0.28f, -52.0f, 1.0f,
                          FilterSlope::db36, FilterMode::norm, LossMode::digitalBlizzard, WeightingMode::perceptual, StereoMode::linkedStereo)
        },
        FactoryPreset {
            "Packet Stall",
            makeSettings (1.0f, 340.0f, 3600.0f, 1.0f, 0.88f, 0.94f, 0.22f, 0.8f, 0.12f, -60.0f, 1.0f,
                          FilterSlope::db48, FilterMode::norm, LossMode::digitalBlizzard, WeightingMode::flat, StereoMode::dualMono)
        },
        FactoryPreset {
            "Icy Dropout",
            makeSettings (1.0f, 240.0f, 6000.0f, 0.86f, 0.14f, 0.70f, 0.42f, -0.2f, 0.38f, -50.0f, 1.0f,
                          FilterSlope::db36, FilterMode::invert, LossMode::digitalBlizzard, WeightingMode::perceptual, StereoMode::mono)
        },
        FactoryPreset {
            "Codec Bloom",
            makeSettings (1.0f, 180.0f, 7600.0f, 0.82f, 0.58f, 0.0f, 0.72f, 0.8f, 0.52f, -40.0f, 1.0f,
                          FilterSlope::db36, FilterMode::norm, LossMode::streaming, WeightingMode::perceptual, StereoMode::linkedStereo)
        },
        FactoryPreset {
            "Pre-Ring Stream",
            makeSettings (1.0f, 220.0f, 6800.0f, 0.90f, 0.44f, 0.0f, 0.86f, 0.4f, 0.46f, -42.0f, 1.0f,
                          FilterSlope::db36, FilterMode::invert, LossMode::streaming, WeightingMode::perceptual, StereoMode::mono)
        },
        FactoryPreset {
            "Old Internet Video",
            makeSettings (1.0f, 190.0f, 8200.0f, 0.76f, 0.70f, 0.0f, 0.66f, 0.8f, 0.56f, -38.0f, 1.0f,
                          FilterSlope::db24, FilterMode::invert, LossMode::streaming, WeightingMode::perceptual, StereoMode::linkedStereo)
        },
        FactoryPreset {
            "Earbud Halo",
            makeSettings (1.0f, 260.0f, 7200.0f, 0.84f, 0.56f, 0.0f, 0.50f, 1.8f, 0.62f, -34.0f, 1.0f,
                          FilterSlope::db48, FilterMode::norm, LossMode::portable, WeightingMode::perceptual, StereoMode::linkedStereo)
        },
        FactoryPreset {
            "Smudged Rip",
            makeSettings (1.0f, 110.0f, 11400.0f, 0.64f, 0.30f, 0.0f, 0.38f, 0.6f, 0.34f, -44.0f, 1.0f,
                          FilterSlope::db24, FilterMode::norm, LossMode::standard, WeightingMode::flat, StereoMode::dualMono)
        }
    };

    return presets;
}

inline void setParameterValue (juce::AudioProcessorValueTreeState& state, const juce::String& id, float plainValue)
{
    if (auto* parameter = state.getParameter (id))
    {
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (plainValue));
        parameter->endChangeGesture();
    }
}
}
