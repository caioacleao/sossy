#pragma once

#include <cstdint>

enum class FilterSlope : std::int32_t
{
    db12 = 0,
    db24,
    db36,
    db48
};

enum class FilterMode : std::int32_t
{
    norm = 0,
    invert
};

enum class LossMode : std::int32_t
{
    standard = 0,
    portable,
    streaming,
    washed,
    digitalBlizzard
};

enum class WeightingMode : std::int32_t
{
    perceptual = 0,
    flat
};

enum class StereoMode : std::int32_t
{
    mono = 0,
    linkedStereo,
    dualMono
};

struct DegradationSettings
{
    float inputGain = 1.0f;
    float filterLowHz = 20.0f;
    float filterHighHz = 20000.0f;
    float lossAmount = 0.35f;
    float lossSpeed = 1.0f;
    float jitterDepth = 0.0f;
    float preEchoBloom = 0.0f;
    float lossGainDb = 0.0f;
    float autoGain = 0.5f;
    float gateThresholdDb = -36.0f;
    float mix = 1.0f;

    FilterSlope filterSlope = FilterSlope::db24;
    FilterMode filterMode = FilterMode::norm;
    LossMode lossMode = LossMode::standard;
    WeightingMode weightingMode = WeightingMode::perceptual;
    StereoMode stereoMode = StereoMode::linkedStereo;

    bool bypassInputGain = false;
    bool bypassFilter = false;
    bool bypassLossEngine = false;
    bool bypassOutputStage = false;
};
