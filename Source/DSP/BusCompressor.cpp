#include "BusCompressor.h"

#include <cmath>

using namespace juce;

static float timeToCoeff (double seconds, double fs)
{
    return (float) std::exp (-1.0 / (seconds * fs));
}

void BusCompressor::prepare (double sampleRate)
{
    fs = sampleRate;

    dsp::ProcessSpec spec { sampleRate, 1, 2 };
    scHpf.prepare (spec);
    scHpf.setType (dsp::StateVariableTPTFilterType::highpass);
    scHpf.setResonance (1.0f / MathConstants<float>::sqrt2);   // Butterworth
    hpfIndex = -1;

    autoFast     = timeToCoeff (0.10, fs);
    autoSlow     = timeToCoeff (1.20, fs);
    sustainCoeff = timeToCoeff (0.50, fs);
    peakRelease  = timeToCoeff (0.015, fs);

    reset();
}

void BusCompressor::reset()
{
    scHpf.reset();
    grDb = sustainDb = peakEnv = 0.0f;
}

void BusCompressor::setParameters (float thresholdDb, int ratioIndex, int attackIndex, int releaseIndex, int scHpfIndex) noexcept
{
    threshold = thresholdDb;
    const float ratio = ratios[(size_t) jlimit (0, (int) ratios.size() - 1, ratioIndex)];
    slope = 1.0f / ratio - 1.0f;

    attackCoeff = timeToCoeff (attacks[(size_t) jlimit (0, (int) attacks.size() - 1, attackIndex)] * 0.001, fs);

    const float rel = releases[(size_t) jlimit (0, (int) releases.size() - 1, releaseIndex)];
    autoRelease = rel < 0.0f;
    if (! autoRelease)
        releaseCoeff = timeToCoeff (rel * 0.001, fs);

    scHpfIndex = jlimit (0, (int) scHpfs.size() - 1, scHpfIndex);
    if (scHpfIndex != hpfIndex)
    {
        hpfIndex = scHpfIndex;
        hpfOn = scHpfs[(size_t) hpfIndex] > 0.0f;
        if (hpfOn)
            scHpf.setCutoffFrequency (scHpfs[(size_t) hpfIndex]);
    }
}

float BusCompressor::processSample (float left, float right) noexcept
{
    // Sidechain filter on the detector only; the audio itself is untouched
    if (hpfOn)
    {
        left  = scHpf.processSample (0, left);
        right = scHpf.processSample (1, right);
    }

    const float peak = jmax (std::abs (left), std::abs (right));
    peakEnv = jmax (peak, peakRelease * peakEnv);
    if (peakEnv < 1.0e-9f) peakEnv = 0.0f;
    const float levelDb = peakEnv > 1.0e-6f ? 20.0f * std::log10 (peakEnv) : -120.0f;

    // Gain computer with a 6 dB soft knee
    constexpr float knee = 6.0f;
    const float over = levelDb - threshold;
    float target = 0.0f;
    if (2.0f * over > knee)
        target = slope * over;
    else if (2.0f * over > -knee)
        target = slope * (over + knee * 0.5f) * (over + knee * 0.5f) / (2.0f * knee);

    // Ballistics in dB: target and grDb are <= 0
    if (target < grDb)
    {
        grDb = attackCoeff * grDb + (1.0f - attackCoeff) * target;
    }
    else
    {
        float rc = releaseCoeff;
        if (autoRelease)
        {
            // The longer and harder it has been compressing, the slower it lets go
            const float sustained = jlimit (0.0f, 1.0f, -sustainDb / 6.0f);
            rc = autoFast + (autoSlow - autoFast) * sustained;
        }
        grDb = rc * grDb + (1.0f - rc) * target;
    }

    sustainDb = sustainCoeff * sustainDb + (1.0f - sustainCoeff) * grDb;

    if (grDb > -1.0e-6f)
        grDb = 0.0f;

    return std::pow (10.0f, grDb * 0.05f);
}
