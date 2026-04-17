#pragma once

#include <cstdint>
#include <vector>

struct LossDiagnosticOptions
{
    bool enabled = false;
};

struct LossDiagnosticStats
{
    float corePeak = 0.0f;
    float jitterPeak = 0.0f;
    float stallPeak = 0.0f;
    float bloomPeak = 0.0f;
    float chorusPeak = 0.0f;
    float wetPeak = 0.0f;
    float mixedPeak = 0.0f;
    std::int64_t largeDeltaSamples = 0;
    std::int64_t frameEventCount = 0;
    std::int64_t stallEventCount = 0;
    std::int64_t processedSamples = 0;
    std::vector<std::int64_t> frameUpdateSamples;

    void reset()
    {
        corePeak = 0.0f;
        jitterPeak = 0.0f;
        stallPeak = 0.0f;
        bloomPeak = 0.0f;
        chorusPeak = 0.0f;
        wetPeak = 0.0f;
        mixedPeak = 0.0f;
        largeDeltaSamples = 0;
        frameEventCount = 0;
        stallEventCount = 0;
        processedSamples = 0;
        frameUpdateSamples.clear();
    }
};

struct DegradationDiagnosticConfig
{
    bool enabled = false;
    LossDiagnosticOptions loss;
};

struct DegradationDiagnosticSnapshot
{
    LossDiagnosticStats loss;
};
