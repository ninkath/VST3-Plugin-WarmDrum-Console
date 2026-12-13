#pragma once

#include <juce_dsp/juce_dsp.h>
#include <array>

/*  Feed-forward, stereo-linked VCA bus compressor with zero lookahead.

    Detector: peak of both channels after the sidechain high-pass, so the two sides always
    get the same gain. Gain computer with a 6 dB soft knee. Attack/release smoothing in the
    dB domain. AUTO release is program dependent: short bursts recover quickly (~100 ms),
    sustained compression recovers slowly (up to ~1.2 s), like the classic console comps.
*/
class BusCompressor
{
public:
    static constexpr std::array<float, 4> ratios   { 1.5f, 2.0f, 4.0f, 10.0f };
    static constexpr std::array<float, 6> attacks  { 0.1f, 0.3f, 1.0f, 3.0f, 10.0f, 30.0f };   // ms
    static constexpr std::array<float, 5> releases { 100.0f, 300.0f, 600.0f, 1200.0f, -1.0f }; // ms, -1 = auto
    static constexpr std::array<float, 4> scHpfs   { 0.0f, 60.0f, 90.0f, 120.0f };             // Hz, 0 = off

    void prepare (double sampleRate);
    void reset();

    void setParameters (float thresholdDb, int ratioIndex, int attackIndex, int releaseIndex,
                        int scHpfIndex) noexcept;

    /** Returns the gain (linear) to apply to this stereo sample. */
    float processSample (float left, float right) noexcept;

    /** Current gain reduction in dB (positive number). */
    float getGainReductionDb() const noexcept { return -grDb; }

private:
    double fs = 44100.0;
    float threshold = 0.0f, slope = 0.0f;
    float attackCoeff = 0.0f, releaseCoeff = 0.0f;
    bool autoRelease = false;
    float autoFast = 0.0f, autoSlow = 0.0f, sustainCoeff = 0.0f;
    float grDb = 0.0f, sustainDb = 0.0f;
    float peakEnv = 0.0f, peakRelease = 0.0f;   // rectifier with a short hold-off, so the gain
                                                 // computer sees the level, not every waveform cycle

    int hpfIndex = -1;
    juce::dsp::StateVariableTPTFilter<float> scHpf;   // 2-pole Butterworth (Q = 0.707), zero-delay feedback
    bool hpfOn = false;
};
