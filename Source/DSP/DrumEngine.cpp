#include "DrumEngine.h"

#include <cmath>

using namespace juce;

void DrumEngine::prepare (double sampleRate, int numChannels)
{
    fs = sampleRate;
    channels = jlimit (1, 2, numChannels);

    comp.prepare (fs);

    const auto pole = [this] (double hz) { return (float) std::exp (-MathConstants<double>::twoPi * hz / fs); };
    xfmrCoeff  = pole (jmin (16000.0, fs * 0.45));   // transformer roll-off above 16 kHz
    dcCoeff    = pole (8.0);                         // DC blocker for the asymmetric tube residual
    envAttack  = (float) std::exp (-1.0 / (0.001 * fs));
    envRelease = (float) std::exp (-1.0 / (0.060 * fs));
    meterCoeff = (float) std::exp (-1.0 / (0.010 * fs));

    for (auto* s : { &inGain, &makeup, &outGain })
        s->reset (fs, 0.03);
    for (auto* s : { &phase, &warmth, &glue, &mix })
        s->reset (fs, 0.03);
    active.reset (fs, 0.02);

    bumpGlue = -1.0f;
    setSettings (settings);
    reset();
}

void DrumEngine::reset()
{
    comp.reset();
    for (auto& ch : chans)
    {
        ch.tube.reset(); ch.tape.reset();
        ch.tubeDc = ch.tubeDcIn = ch.xfmr = ch.tapeEnv = ch.tapeLp = 0.0f;
        ch.inMeter = ch.outMeter = 0.0f;
        ch.headBump.reset();
    }

    for (auto* s : { &inGain, &makeup, &outGain })
        s->setCurrentAndTargetValue (s->getTargetValue());
    for (auto* s : { &phase, &warmth, &glue, &mix, &active })
        s->setCurrentAndTargetValue (s->getTargetValue());

    for (auto& l : inLevel)  l = 0.0f;
    for (auto& l : outLevel) l = 0.0f;
    grLevel = 0.0f;
}

void DrumEngine::setSettings (const Settings& s)
{
    settings = s;

    inGain.setTargetValue  (Decibels::decibelsToGain (s.inputDb));
    phase.setTargetValue   (s.phaseInvert ? -1.0f : 1.0f);
    warmth.setTargetValue  (jlimit (0.0f, 1.0f, s.warmth));
    makeup.setTargetValue  (Decibels::decibelsToGain (s.makeupDb));
    glue.setTargetValue    (jlimit (0.0f, 1.0f, s.glue));
    mix.setTargetValue     (jlimit (0.0f, 1.0f, s.mix));
    outGain.setTargetValue (Decibels::decibelsToGain (s.outputDb));
    active.setTargetValue  (s.bypass ? 0.0f : 1.0f);

    comp.setParameters (s.thresholdDb, s.ratio, s.attack, s.release, s.scHpf);
}

void DrumEngine::updateHeadBump()
{
    const float g = glue.getCurrentValue();
    if (std::abs (g - bumpGlue) < 0.002f && settings.speed30 == bumpSpeed30)
        return;

    bumpGlue = g;
    bumpSpeed30 = settings.speed30;

    // Head bump: +1.5 dB around 65 Hz at 15 IPS; at 30 IPS it moves up to ~110 Hz
    const float freq = bumpSpeed30 ? 110.0f : 65.0f;
    auto c = dsp::IIR::Coefficients<float>::makePeakFilter (fs, freq, 1.1f, Decibels::decibelsToGain (1.5f * g));

    for (auto& ch : chans)
    {
        if (ch.headBump.coefficients == nullptr) ch.headBump.coefficients = new dsp::IIR::Coefficients<float> (*c);
        else                                     *ch.headBump.coefficients = *c;
    }
}

void DrumEngine::process (AudioBuffer<float>& buffer, int startSample, int numSamples, int numChannelsIn)
{
    const int numCh = jmin (numChannelsIn, channels, buffer.getNumChannels(), 2);
    if (numSamples <= 0 || numCh <= 0)
        return;

    updateHeadBump();

    float* data[2] = { buffer.getWritePointer (0, startSample),
                       buffer.getWritePointer (numCh > 1 ? 1 : 0, startSample) };

    const float ceiling = Decibels::decibelsToGain (softClipCeilingDb);
    const float knee = ceiling * 0.8f;
    const float hfBase = (float) jmin (20000.0, fs * 0.45);
    const float twoPiOverFs = (float) (MathConstants<double>::twoPi / fs);

    for (int i = 0; i < numSamples; ++i)
    {
        const float gIn = inGain.getNextValue() * phase.getNextValue();
        const float w   = warmth.getNextValue();
        const float t   = glue.getNextValue();
        const float m   = mix.getNextValue();
        const float mk  = makeup.getNextValue();
        const float gOut = outGain.getNextValue();
        const float on  = active.getNextValue();

        // Shaper settings follow the smoothed knobs
        triode.set (std::pow (10.0, w * 15.0 / 20.0), 0.12 + 0.18 * w);
        tapeShaper.set (std::pow (10.0, t * 12.0 / 20.0) * (settings.speed30 ? 0.75 : 1.0));

        float raw[2], dry[2], wet[2];

        // ---- Input stage and tube warmth
        for (int c = 0; c < numCh; ++c)
        {
            auto& ch = chans[(size_t) c];
            raw[c] = data[c][i];
            const float x = raw[c] * gIn;
            dry[c] = x;
            ch.inMeter = meterCoeff * ch.inMeter + (1.0f - meterCoeff) * std::abs (x);

            // Distortion residual only; DC from the asymmetry is removed from it
            float r = (float) ch.tube.process (triode, x);
            const float rDc = r - ch.tubeDcIn + dcCoeff * ch.tubeDc;
            ch.tubeDcIn = r; ch.tubeDc = rDc;

            float y = x + w * rDc;
            ch.xfmr = xfmrCoeff * ch.xfmr + (1.0f - xfmrCoeff) * y;
            wet[c] = y + w * (ch.xfmr - y);   // gentle transformer roll-off, scaled with WARMTH
        }

        // ---- Stereo-linked compressor
        const float gComp = comp.processSample (wet[0], numCh > 1 ? wet[1] : wet[0]) * mk;

        for (int c = 0; c < numCh; ++c)
        {
            auto& ch = chans[(size_t) c];
            float y = wet[c] * gComp;

            // ---- Tape glue: soft saturation, head bump, level-dependent HF softening
            y += t * (float) ch.tape.process (tapeShaper, y);
            y = ch.headBump.processSample (y);

            const float level = std::abs (y);
            const float ec = level > ch.tapeEnv ? envAttack : envRelease;
            ch.tapeEnv = ec * ch.tapeEnv + (1.0f - ec) * level;
            const float fc = (settings.speed30 ? hfBase : hfBase * 0.9f) / (1.0f + 1.5f * t * ch.tapeEnv);
            const float a = std::exp (-twoPiOverFs * fc);
            ch.tapeLp = a * ch.tapeLp + (1.0f - a) * y;
            y += t * (ch.tapeLp - y);

            // ---- Parallel mix, output trim, safety clip
            float out = (dry[c] + m * (y - dry[c])) * gOut;

            if (settings.softClip)
            {
                const float ax = std::abs (out);
                if (ax > knee)
                    out = std::copysign (knee + (ceiling - knee) * std::tanh ((ax - knee) / (ceiling - knee)), out);
            }

            // POWER off = bypass (crossfaded, and exact once settled)
            out = on >= 1.0f ? out : raw[c] + on * (out - raw[c]);

            data[c][i] = out;
            ch.outMeter = meterCoeff * ch.outMeter + (1.0f - meterCoeff) * std::abs (out);
        }
    }

    for (int c = 0; c < 2; ++c)
    {
        const auto& ch = chans[(size_t) jmin (c, numCh - 1)];
        inLevel[(size_t) c].store  (ch.inMeter  < 1.0e-9f ? 0.0f : ch.inMeter,  std::memory_order_relaxed);
        outLevel[(size_t) c].store (ch.outMeter < 1.0e-9f ? 0.0f : ch.outMeter, std::memory_order_relaxed);
    }
    grLevel.store (settings.bypass ? 0.0f : comp.getGainReductionDb(), std::memory_order_relaxed);

    // Keep the meter followers out of the denormal range during silence
    for (auto& ch : chans)
    {
        if (ch.inMeter  < 1.0e-9f) ch.inMeter  = 0.0f;
        if (ch.outMeter < 1.0e-9f) ch.outMeter = 0.0f;
        if (std::abs (ch.tapeLp) < 1.0e-15f) ch.tapeLp = 0.0f;
    }
}
