#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "DSP/DrumEngine.h"

namespace ParamIDs
{
    inline constexpr const char* input     = "input";
    inline constexpr const char* phase     = "phase";
    inline constexpr const char* warmth    = "warmth";
    inline constexpr const char* threshold = "threshold";
    inline constexpr const char* ratio     = "ratio";
    inline constexpr const char* attack    = "attack";
    inline constexpr const char* release   = "release";
    inline constexpr const char* makeup    = "makeup";
    inline constexpr const char* scHpf     = "schpf";
    inline constexpr const char* glue      = "glue";
    inline constexpr const char* speed     = "speed";
    inline constexpr const char* mix       = "mix";
    inline constexpr const char* output    = "output";
    inline constexpr const char* softClip  = "softclip";
    inline constexpr const char* meterMode = "metermode";
    inline constexpr const char* meterCal  = "metercal";
    inline constexpr const char* bypass    = "bypass";
}

class WarmDrumProcessor final : public juce::AudioProcessor
{
public:
    WarmDrumProcessor();
    ~WarmDrumProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override;

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    // The front-panel POWER switch is the plugin's bypass, so it follows the host's bypass button
    juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParam; }

    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "WarmDrum Console"; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    const DrumEngine& getEngine() const noexcept { return engine; }

    juce::AudioProcessorValueTreeState apvts;

private:
    juce::AudioProcessorEditor* createEditor() override;
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    DrumEngine::Settings readSettings() const;
    float value (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

    DrumEngine engine;
    juce::AudioProcessorParameter* bypassParam = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WarmDrumProcessor)
};
