#pragma once

#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include "Adaa.h"
#include "BusCompressor.h"

/*  WarmDrum Console signal path. Zero latency: no oversampling, no lookahead, no FIR filters.

    input gain + phase -> tube warmth (ADAA) + transformer roll-off -> VCA bus compressor
    -> tape glue (ADAA saturation, head bump, dynamic HF de-emphasis) -> parallel mix
    -> output trim -> optional soft clip at -0.3 dBFS
*/
class DrumEngine
{
public:
    struct Settings
    {
        float inputDb = 0.0f;
        bool  phaseInvert = false;
        float warmth = 0.3f;            // 0..1
        float thresholdDb = -12.0f;
        int   ratio = 2, attack = 4, release = 4, scHpf = 1;   // indices into BusCompressor tables
        float makeupDb = 0.0f;
        float glue = 0.3f;              // 0..1
        bool  speed30 = false;          // false = 15 IPS, true = 30 IPS
        float mix = 1.0f;               // 0 = dry, 1 = wet
        float outputDb = 0.0f;
        bool  softClip = false;
        bool  bypass = false;
    };

    void prepare (double sampleRate, int numChannels);
    void reset();
    void setSettings (const Settings&);

    /** Processes up to two channels in place. */
    void process (juce::AudioBuffer<float>& buffer, int startSample, int numSamples, int numChannels);

    // Meter feeds: rectified average per channel (linear), and gain reduction in dB
    float getInputLevel  (int ch) const noexcept { return inLevel[(size_t) juce::jlimit (0, 1, ch)].load (std::memory_order_relaxed); }
    float getOutputLevel (int ch) const noexcept { return outLevel[(size_t) juce::jlimit (0, 1, ch)].load (std::memory_order_relaxed); }
    float getGainReductionDb() const noexcept    { return grLevel.load (std::memory_order_relaxed); }

    static constexpr float softClipCeilingDb = -0.3f;

private:
    struct Channel
    {
        adaa::ResidualADAA<adaa::Triode> tube;
        adaa::ResidualADAA<adaa::Tape>   tape;
        float tubeDc = 0.0f, tubeDcIn = 0.0f;   // DC blocker on the tube residual
        float xfmr = 0.0f;                      // transformer roll-off state
        float tapeEnv = 0.0f, tapeLp = 0.0f;    // dynamic HF de-emphasis
        juce::dsp::IIR::Filter<float> headBump;
        float inMeter = 0.0f, outMeter = 0.0f;
    };

    void updateHeadBump();

    double fs = 44100.0;
    int channels = 2;
    std::array<Channel, 2> chans;

    Settings settings;
    BusCompressor comp;
    adaa::Triode triode;
    adaa::Tape tapeShaper;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> inGain { 1.0f }, makeup { 1.0f }, outGain { 1.0f };
    juce::SmoothedValue<float> phase { 1.0f }, warmth { 0.0f }, glue { 0.0f }, mix { 1.0f }, active { 1.0f };

    float xfmrCoeff = 0.0f, dcCoeff = 0.0f, envAttack = 0.0f, envRelease = 0.0f, meterCoeff = 0.0f;
    float bumpGlue = -1.0f;
    bool bumpSpeed30 = false;

    std::array<std::atomic<float>, 2> inLevel {}, outLevel {};
    std::atomic<float> grLevel { 0.0f };
};
