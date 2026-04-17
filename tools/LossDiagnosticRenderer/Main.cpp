#include <array>
#include <iostream>

#include <JuceHeader.h>

#include "dsp/DegradationEngine.h"
#include "parameters/DegradationParameters.h"

namespace
{
juce::File getDefaultInputFile()
{
   #ifdef SOSSY_REPO_ROOT
    return juce::File { juce::String { SOSSY_REPO_ROOT } }.getChildFile ("teste").getChildFile ("mkassio.wav");
   #else
    return {};
   #endif
}

juce::File getDefaultOutputDirectory()
{
   #ifdef SOSSY_BUILD_ROOT
    return juce::File { juce::String { SOSSY_BUILD_ROOT } }.getChildFile ("loss_diagnostics");
   #else
    return juce::File::getCurrentWorkingDirectory().getChildFile ("loss_diagnostics");
   #endif
}

struct RenderCase
{
    float lossAmount = 0.0f;
    float lossSpeed = 1.0f;
    float jitterDepth = 0.0f;
    float preEchoBloom = 0.0f;
    float mix = 1.0f;
    FilterMode filterMode = FilterMode::norm;
    LossMode lossMode = LossMode::standard;
    WeightingMode weightingMode = WeightingMode::perceptual;
    StereoMode stereoMode = StereoMode::linkedStereo;
    float autoGain = 0.5f;
    float gateThresholdDb = -36.0f;
};

DegradationSettings makeDiagnosticSettings (const RenderCase& renderCase)
{
    auto settings = DegradationParameters::defaultSettings();
    settings.inputGain = 1.0f;
    settings.filterLowHz = 180.0f;
    settings.filterHighHz = 9000.0f;
    settings.filterSlope = FilterSlope::db24;
    settings.filterMode = renderCase.filterMode;
    settings.lossMode = renderCase.lossMode;
    settings.lossAmount = renderCase.lossAmount;
    settings.lossSpeed = renderCase.lossSpeed;
    settings.jitterDepth = renderCase.jitterDepth;
    settings.preEchoBloom = renderCase.preEchoBloom;
    settings.lossGainDb = 0.0f;
    settings.weightingMode = renderCase.weightingMode;
    settings.stereoMode = renderCase.stereoMode;
    settings.autoGain = renderCase.autoGain;
    settings.gateThresholdDb = renderCase.gateThresholdDb;
    settings.mix = renderCase.mix;
    settings.bypassInputGain = true;
    settings.bypassFilter = false;
    settings.bypassLossEngine = false;
    settings.bypassOutputStage = false;
    return settings;
}

juce::String makeRenderName (const RenderCase& renderCase)
{
    const auto amount = juce::String (juce::roundToInt (renderCase.lossAmount * 100.0f)).paddedLeft ('0', 3);
    const auto speed = juce::String (juce::roundToInt (renderCase.lossSpeed * 100.0f)).paddedLeft ('0', 3);
    const auto jitter = juce::String (juce::roundToInt (renderCase.jitterDepth * 100.0f)).paddedLeft ('0', 3);
    const auto bloom = juce::String (juce::roundToInt (renderCase.preEchoBloom * 100.0f)).paddedLeft ('0', 3);
    const auto mix = juce::String (juce::roundToInt (renderCase.mix * 100.0f)).paddedLeft ('0', 3);
    const auto autoGain = juce::String (juce::roundToInt (renderCase.autoGain * 100.0f)).paddedLeft ('0', 3);
    const auto gate = juce::String (juce::roundToInt (renderCase.gateThresholdDb)).replaceCharacter ('-', 'm');
    return "loss_a" + amount
         + "_s" + speed
         + "_j" + jitter
         + "_b" + bloom
         + "_m" + mix
         + "_f" + juce::String (static_cast<int> (renderCase.filterMode))
         + "_lm" + juce::String (static_cast<int> (renderCase.lossMode))
         + "_w" + juce::String (static_cast<int> (renderCase.weightingMode))
         + "_st" + juce::String (static_cast<int> (renderCase.stereoMode))
         + "_ag" + autoGain
         + "_g" + gate;
}

bool writeBufferAsWav (const juce::File& outputFile, const juce::AudioBuffer<float>& buffer, double sampleRate)
{
    outputFile.getParentDirectory().createDirectory();

    std::unique_ptr<juce::OutputStream> stream (outputFile.createOutputStream());

    if (stream == nullptr)
        return false;

    juce::WavAudioFormat format;
    const auto options = juce::AudioFormatWriterOptions {}
                            .withSampleRate (sampleRate)
                            .withChannelLayout (juce::AudioChannelSet::canonicalChannelSet (buffer.getNumChannels()))
                            .withBitsPerSample (16)
                            .withSampleFormat (juce::AudioFormatWriterOptions::SampleFormat::integral);

    auto writer = format.createWriterFor (stream, options);

    if (writer == nullptr)
        return false;

    return writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
}

juce::var makeStatsVar (const LossDiagnosticStats& stats)
{
    auto statsObject = std::make_unique<juce::DynamicObject>();
    statsObject->setProperty ("corePeak", stats.corePeak);
    statsObject->setProperty ("jitterPeak", stats.jitterPeak);
    statsObject->setProperty ("stallPeak", stats.stallPeak);
    statsObject->setProperty ("bloomPeak", stats.bloomPeak);
    statsObject->setProperty ("chorusPeak", stats.chorusPeak);
    statsObject->setProperty ("wetPeak", stats.wetPeak);
    statsObject->setProperty ("mixedPeak", stats.mixedPeak);
    statsObject->setProperty ("largeDeltaSamples", static_cast<double> (stats.largeDeltaSamples));
    statsObject->setProperty ("frameEventCount", static_cast<double> (stats.frameEventCount));
    statsObject->setProperty ("stallEventCount", static_cast<double> (stats.stallEventCount));
    statsObject->setProperty ("processedSamples", static_cast<double> (stats.processedSamples));

    juce::Array<juce::var> updateSamples;
    for (const auto sampleIndex : stats.frameUpdateSamples)
        updateSamples.add (static_cast<double> (sampleIndex));
    statsObject->setProperty ("frameUpdateSamples", updateSamples);
    return statsObject.release();
}

bool renderDiagnosticCase (DegradationEngine& engine,
                           const juce::AudioBuffer<float>& inputBuffer,
                           double sampleRate,
                           const juce::File& outputFile,
                           const DegradationSettings& settings,
                           LossDiagnosticStats& outStats)
{
    constexpr int blockSize = 512;

    engine.prepare (sampleRate, blockSize, inputBuffer.getNumChannels());
    engine.setDiagnosticConfig ({ true, { true } });
    engine.setParameters (settings);
    engine.reset();

    juce::AudioBuffer<float> outputBuffer (inputBuffer.getNumChannels(), inputBuffer.getNumSamples());
    juce::AudioBuffer<float> blockBuffer (inputBuffer.getNumChannels(), blockSize);

    for (int startSample = 0; startSample < inputBuffer.getNumSamples(); startSample += blockSize)
    {
        const auto samplesThisBlock = juce::jmin (blockSize, inputBuffer.getNumSamples() - startSample);
        blockBuffer.clear();

        for (int channel = 0; channel < inputBuffer.getNumChannels(); ++channel)
            blockBuffer.copyFrom (channel, 0, inputBuffer, channel, startSample, samplesThisBlock);

        blockBuffer.setSize (inputBuffer.getNumChannels(), samplesThisBlock, true, true, true);
        engine.process (blockBuffer);

        for (int channel = 0; channel < outputBuffer.getNumChannels(); ++channel)
            outputBuffer.copyFrom (channel, startSample, blockBuffer, channel, 0, samplesThisBlock);

        blockBuffer.setSize (inputBuffer.getNumChannels(), blockSize, true, true, true);
    }

    outStats = engine.getDiagnosticSnapshot().loss;
    return writeBufferAsWav (outputFile, outputBuffer, sampleRate);
}

bool loadInputFile (const juce::File& inputFile, juce::AudioBuffer<float>& buffer, double& sampleRate)
{
    juce::AudioFormatManager formatManager;
    formatManager.registerBasicFormats();

    std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (inputFile));

    if (reader == nullptr)
        return false;

    sampleRate = reader->sampleRate;
    buffer.setSize (static_cast<int> (reader->numChannels), static_cast<int> (reader->lengthInSamples));
    return reader->read (&buffer, 0, static_cast<int> (reader->lengthInSamples), 0, true, true);
}

bool writeManifest (const juce::File& manifestFile, const juce::var& manifest)
{
    manifestFile.getParentDirectory().createDirectory();
    return manifestFile.replaceWithText (juce::JSON::toString (manifest, true));
}
}

int main (int argc, char* argv[])
{
    juce::ignoreUnused (argc, argv);

    const auto inputFile = getDefaultInputFile();
    const auto outputRoot = getDefaultOutputDirectory();
    const auto rendersDirectory = outputRoot.getChildFile ("renders");
    const auto manifestFile = outputRoot.getChildFile ("renderer_manifest.json");

    if (! inputFile.existsAsFile())
    {
        std::cerr << "Missing diagnostic input file: " << inputFile.getFullPathName() << std::endl;
        return 1;
    }

    juce::AudioBuffer<float> inputBuffer;
    double sampleRate = 44100.0;

    if (! loadInputFile (inputFile, inputBuffer, sampleRate))
    {
        std::cerr << "Could not open input file: " << inputFile.getFullPathName() << std::endl;
        return 1;
    }

    const std::array<RenderCase, 16> renderCases
    {{
        { 0.0f, 0.30f, 0.0f, 0.0f, 1.0f, FilterMode::norm, LossMode::standard, WeightingMode::perceptual, StereoMode::linkedStereo, 0.5f, -36.0f },
        { 0.55f, 0.46f, 0.0f, 0.0f, 1.0f, FilterMode::norm, LossMode::streaming, WeightingMode::perceptual, StereoMode::linkedStereo, 0.48f, -40.0f },
        { 0.55f, 0.46f, 0.0f, 0.45f, 1.0f, FilterMode::norm, LossMode::streaming, WeightingMode::perceptual, StereoMode::linkedStereo, 0.48f, -40.0f },
        { 0.55f, 0.46f, 0.0f, 0.90f, 1.0f, FilterMode::norm, LossMode::streaming, WeightingMode::perceptual, StereoMode::linkedStereo, 0.48f, -40.0f },
        { 0.70f, 0.28f, 0.72f, 0.0f, 1.0f, FilterMode::invert, LossMode::digitalBlizzard, WeightingMode::perceptual, StereoMode::mono, 0.30f, -50.0f },
        { 0.70f, 0.28f, 0.72f, 0.50f, 1.0f, FilterMode::invert, LossMode::digitalBlizzard, WeightingMode::perceptual, StereoMode::mono, 0.30f, -50.0f },
        { 0.70f, 0.28f, 0.72f, 0.95f, 1.0f, FilterMode::invert, LossMode::digitalBlizzard, WeightingMode::perceptual, StereoMode::mono, 0.30f, -50.0f },
        { 0.72f, 0.34f, 0.58f, 0.40f, 1.0f, FilterMode::norm, LossMode::digitalBlizzard, WeightingMode::flat, StereoMode::dualMono, 0.22f, -56.0f },
        { 0.72f, 0.34f, 0.58f, 0.80f, 1.0f, FilterMode::norm, LossMode::digitalBlizzard, WeightingMode::flat, StereoMode::dualMono, 0.22f, -56.0f },
        { 0.88f, 0.20f, 0.82f, 0.62f, 1.0f, FilterMode::invert, LossMode::digitalBlizzard, WeightingMode::perceptual, StereoMode::mono, 0.34f, -48.0f },
        { 0.88f, 0.62f, 0.0f, 0.58f, 1.0f, FilterMode::invert, LossMode::streaming, WeightingMode::perceptual, StereoMode::linkedStereo, 0.58f, -36.0f },
        { 0.64f, 0.30f, 0.0f, 0.36f, 1.0f, FilterMode::norm, LossMode::standard, WeightingMode::flat, StereoMode::dualMono, 0.40f, -44.0f },
        { 0.82f, 0.54f, 0.0f, 0.26f, 1.0f, FilterMode::norm, LossMode::portable, WeightingMode::perceptual, StereoMode::linkedStereo, 0.64f, -34.0f },
        { 0.84f, 0.88f, 0.0f, 0.32f, 1.0f, FilterMode::invert, LossMode::washed, WeightingMode::perceptual, StereoMode::linkedStereo, 0.66f, -42.0f },
        { 1.00f, 0.70f, 1.00f, 0.54f, 1.0f, FilterMode::norm, LossMode::digitalBlizzard, WeightingMode::perceptual, StereoMode::dualMono, 0.14f, -66.0f },
        { 1.00f, 0.74f, 0.0f, 0.88f, 1.0f, FilterMode::invert, LossMode::streaming, WeightingMode::perceptual, StereoMode::mono, 0.52f, -38.0f }
    }};

    DegradationEngine engine;
    juce::Array<juce::var> renderEntries;

    for (const auto& renderCase : renderCases)
    {
        const auto settings = makeDiagnosticSettings (renderCase);
        const auto renderName = makeRenderName (renderCase);
        const auto outputFile = rendersDirectory.getChildFile (renderName + ".wav");

        LossDiagnosticStats stats;

        if (! renderDiagnosticCase (engine, inputBuffer, sampleRate, outputFile, settings, stats))
        {
            std::cerr << "Failed to render " << renderName << std::endl;
            return 1;
        }

        auto entry = std::make_unique<juce::DynamicObject>();
        entry->setProperty ("name", renderName);
        entry->setProperty ("lossAmount", renderCase.lossAmount);
        entry->setProperty ("lossSpeed", renderCase.lossSpeed);
        entry->setProperty ("jitterDepth", renderCase.jitterDepth);
        entry->setProperty ("preEchoBloom", renderCase.preEchoBloom);
        entry->setProperty ("mix", renderCase.mix);
        entry->setProperty ("filterMode", static_cast<int> (renderCase.filterMode));
        entry->setProperty ("lossMode", static_cast<int> (renderCase.lossMode));
        entry->setProperty ("weightingMode", static_cast<int> (renderCase.weightingMode));
        entry->setProperty ("stereoMode", static_cast<int> (renderCase.stereoMode));
        entry->setProperty ("autoGain", renderCase.autoGain);
        entry->setProperty ("gateThreshold", renderCase.gateThresholdDb);
        entry->setProperty ("outputFile", outputFile.getFullPathName());
        entry->setProperty ("sampleRate", sampleRate);
        entry->setProperty ("numChannels", inputBuffer.getNumChannels());
        entry->setProperty ("numSamples", inputBuffer.getNumSamples());
        entry->setProperty ("diagnosticStats", makeStatsVar (stats));
        renderEntries.add (entry.release());

        std::cout << "Rendered " << renderName << std::endl;
    }

    auto manifest = std::make_unique<juce::DynamicObject>();
    manifest->setProperty ("inputFile", inputFile.getFullPathName());
    manifest->setProperty ("outputRoot", outputRoot.getFullPathName());
    manifest->setProperty ("renders", renderEntries);

    if (! writeManifest (manifestFile, manifest.release()))
    {
        std::cerr << "Failed to write manifest: " << manifestFile.getFullPathName() << std::endl;
        return 1;
    }

    std::cout << "Manifest: " << manifestFile.getFullPathName() << std::endl;
    return 0;
}
