#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <vector>
#include "Parameters/ParameterLayout.h"
#include "DSP/PreEffectsEngine.h"
#include "DSP/DualIRLoader.h"
#include "DSP/AmpEngine.h"
#include "DSP/GraphicEqEngine.h"
#include "DSP/PostEffectsEngine.h"

class RioaudioProcessor : public juce::AudioProcessor
{
public:
    RioaudioProcessor();
    ~RioaudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Default"; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    void setIRFolder(const juce::File& folder);
    juce::File getIRFolder() const { return irFolder; }
    juce::Array<juce::File> getAvailableIRFiles() const { return availableIRFiles; }
    void rescanIRFolder();

    void loadIRSlotA(const juce::File& file);
    void loadIRSlotB(const juce::File& file);
    juce::String getCurrentIRNameA() const;
    juce::String getCurrentIRNameB() const;
    DualIRLoader::IRSlotInfo getIRSlotInfoA() const { return irLoader.getSlotInfoA(); }
    DualIRLoader::IRSlotInfo getIRSlotInfoB() const { return irLoader.getSlotInfoB(); }

    // Presets
    juce::File getPresetsFolder() const { return presetsFolder; }
    juce::Array<juce::File> getAvailablePresets() const;
    void ensureFactoryPresetsInstalled();
    void savePresetToFile(const juce::File& file);
    void loadPresetFromFile(const juce::File& file);
    void deletePresetFile(const juce::File& file);
    juce::String getCurrentPresetName() const { return currentPresetName; }
    void setCurrentPresetName(const juce::String& name) { currentPresetName = name; }

    // Medidores y Afinador
    float getInputLevel() const noexcept { return inputLevel.load(std::memory_order_relaxed); }
    float getOutputLevel() const noexcept { return outputLevel.load(std::memory_order_relaxed); }
    float getPreAmpLevel() const noexcept { return preAmpLevel.load(std::memory_order_relaxed); }
    float getDetectedPitchHz() const noexcept { return detectedPitchHz.load(std::memory_order_relaxed); }
    float getCompressorGainReductionDb() const noexcept { return preFxEngine.getGainReductionDb(); }
    void applyAutoMatchEq();

    juce::AudioProcessorValueTreeState apvts;

private:
    void analyzePitch(const float* samples, int numSamples);
    juce::File findBundledPresetsFolder() const;
    juce::File findBundledFactoryIRsFolder() const;
    void ensureDefaultIRLoaded();

    PreEffectsEngine preFxEngine;
    AmpEngine ampEngine;
    DualIRLoader irLoader;
    GraphicEqEngine eqEngine;
    PostEffectsEngine postFxEngine;

    juce::File irFolder;
    juce::File factoryIrFolder;
    juce::File presetsFolder;
    juce::String currentPresetName { "01 - BE-100 Rock Anthem" };
    juce::Array<juce::File> availableIRFiles;
    std::unique_ptr<juce::PropertiesFile> appProperties;

    std::atomic<float> inputLevel { 0.0f };
    std::atomic<float> preAmpLevel { 0.0f };
    std::atomic<float> outputLevel { 0.0f };
    std::atomic<float> detectedPitchHz { 0.0f };

    double currentSampleRate = 44100.0;
    std::vector<float> pitchRingBuffer;
    int pitchWritePos = 0;
    juce::AudioBuffer<float> autoMatchScratchBuffer;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RioaudioProcessor)
};
