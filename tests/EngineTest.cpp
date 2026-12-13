// Offline measurements of the WarmDrum engine.
#include <juce_dsp/juce_dsp.h>
#include "../Source/DSP/DrumEngine.h"
#include <cstdio>
#include <cmath>

using namespace juce;

static constexpr double fs = 48000.0;
static constexpr int block = 256;

using Signal = std::vector<float>;

static Signal sine (double f, float dbfs, double seconds)
{
    Signal s ((size_t) (fs * seconds));
    const float a = Decibels::decibelsToGain (dbfs);
    for (size_t i = 0; i < s.size(); ++i) s[i] = a * (float) std::sin (MathConstants<double>::twoPi * f * (double) i / fs);
    return s;
}

// Stereo run with identical channels; returns left. Optionally reports gain reduction over time.
static Signal run (const Signal& in, DrumEngine::Settings s, std::vector<float>* gr = nullptr)
{
    DrumEngine e; e.setSettings (s); e.prepare (fs, 2);
    AudioBuffer<float> buf (2, block);
    Signal out;
    for (size_t pos = 0; pos < in.size(); pos += block)
    {
        const int n = (int) jmin ((size_t) block, in.size() - pos);
        for (int i = 0; i < n; ++i) { buf.setSample (0, i, in[pos + (size_t) i]); buf.setSample (1, i, in[pos + (size_t) i]); }
        e.setSettings (s);
        e.process (buf, 0, n, 2);
        for (int i = 0; i < n; ++i) out.push_back (buf.getSample (0, i));
        if (gr) gr->push_back (e.getGainReductionDb());
    }
    return out;
}

static double amp (const Signal& x, size_t from, double f)
{
    double re = 0, im = 0;
    for (size_t i = from; i < x.size(); ++i)
    {
        const double ph = MathConstants<double>::twoPi * f * (double) i / fs;
        re += x[i] * std::cos (ph); im += x[i] * std::sin (ph);
    }
    return 2.0 * std::sqrt (re * re + im * im) / (double) (x.size() - from);
}

static double db (double v) { return Decibels::gainToDecibels (v, -200.0); }

static DrumEngine::Settings clean()
{
    DrumEngine::Settings s;
    s.warmth = 0; s.glue = 0; s.thresholdDb = 0; s.makeupDb = 0; s.mix = 1; s.scHpf = 0;
    return s;
}

int main()
{
    // 1. Transparency
    {
        Random r (1);
        Signal noise ((size_t) fs);
        for (auto& v : noise) v = (r.nextFloat() * 2 - 1) * 0.05f;   // quiet: no compression
        auto s = clean(); s.mix = 0.5f;
        auto y = run (noise, s);
        double maxErr = 0; for (size_t i = 0; i < y.size(); ++i) maxErr = jmax (maxErr, (double) std::abs (y[i] - noise[i]));
        std::printf ("Null test, all character off, MIX 50%%: max difference %.1f dB below signal peak\n", db (maxErr / 0.05));

        auto b = DrumEngine::Settings(); b.bypass = true; b.warmth = 1; b.glue = 1; b.thresholdDb = -30;
        auto yb = run (noise, b);
        maxErr = 0; for (size_t i = 0; i < yb.size(); ++i) maxErr = jmax (maxErr, (double) std::abs (yb[i] - noise[i]));
        std::printf ("POWER off (bypass): max difference %g\n\n", maxErr);
    }

    // 2. Harmonics
    std::printf ("Tube WARMTH, 100 Hz sine: H2 / H3 in dB re fundamental\n");
    for (float level : { -18.0f, -6.0f })
    {
        std::printf ("  %5.0f dBFS", level);
        for (float w : { 0.25f, 0.5f, 1.0f })
        {
            auto s = clean(); s.warmth = w;
            auto y = run (sine (100, level, 1.0), s);
            const double f1 = amp (y, 24000, 100);
            std::printf ("   w%3.0f%%: H2 %6.1f  H3 %6.1f", w * 100, db (amp (y, 24000, 200) / f1), db (amp (y, 24000, 300) / f1));
        }
        std::printf ("\n");
    }
    std::printf ("Tape GLUE, 100 Hz sine: H2 / H3 in dB re fundamental\n");
    for (float level : { -18.0f, -6.0f })
    {
        std::printf ("  %5.0f dBFS", level);
        for (float g : { 0.25f, 0.5f, 1.0f })
        {
            auto s = clean(); s.glue = g;
            auto y = run (sine (100, level, 1.0), s);
            const double f1 = amp (y, 24000, 100);
            std::printf ("   g%3.0f%%: H2 %6.1f  H3 %6.1f", g * 100, db (amp (y, 24000, 200) / f1), db (amp (y, 24000, 300) / f1));
        }
        std::printf ("\n");
    }

    // 3. Aliasing: ADAA vs the same curve without ADAA (7 kHz at -3 dBFS, full warmth drive)
    {
        adaa::Triode tri; tri.set (std::pow (10.0, 15.0 / 20.0), 0.30);
        adaa::ResidualADAA<adaa::Triode> ad;
        const auto x = sine (7000, -3.0f, 1.0);
        Signal naive (x.size()), anti (x.size());
        for (size_t i = 0; i < x.size(); ++i)
        {
            naive[i] = (float) tri.f (x[i]);
            anti[i]  = x[i] + (float) ad.process (tri, x[i]);
        }
        std::printf ("\nAliasing, 7 kHz at -3 dBFS, full tube drive (dB re fundamental):\n");
        for (double f : { 1000.0, 6000.0, 13000.0, 20000.0 })
            std::printf ("  alias at %5.0f Hz: naive %6.1f   ADAA %6.1f\n", f,
                         db (amp (naive, 0, f) / amp (naive, 0, 7000)), db (amp (anti, 0, f) / amp (anti, 0, 7000)));
        std::printf ("  fundamental level change from ADAA: %+.2f dB\n", db (amp (anti, 0, 7000) / amp (naive, 0, 7000)));
    }

    // 4. Compressor static curve
    std::printf ("\nCompressor, 1 kHz sine at -6 dBFS, threshold -20 dB: measured GR (expected)\n");
    for (int ri = 0; ri < 4; ++ri)
    {
        auto s = clean(); s.thresholdDb = -20; s.ratio = ri; s.attack = 2; s.release = 1;
        std::vector<float> gr;
        run (sine (1000, -6.0f, 1.0), s, &gr);
        const float ratio = BusCompressor::ratios[(size_t) ri];
        std::printf ("  %4.1f:1  %5.2f dB (%5.2f)\n", ratio, gr.back(), 14.0f * (1.0f - 1.0f / ratio));
    }

    // 5. Attack and release timing (step -40 -> -6 dBFS and back, 4:1, threshold -20)
    std::printf ("\nTiming, time to reach 63%% of the final gain change:\n");
    auto timing = [] (int attackIdx, int releaseIdx, double burst)
    {
        auto s = clean(); s.thresholdDb = -20; s.ratio = 2; s.attack = attackIdx; s.release = releaseIdx;
        DrumEngine e; e.setSettings (s); e.prepare (fs, 2);
        AudioBuffer<float> buf (2, 1);
        double tA = -1, tR = -1, maxGr = 0;
        const int onN = (int) (burst * fs), total = onN + (int) (3.0 * fs);
        for (int i = 0; i < total; ++i)
        {
            const float v = (i < onN ? 0.5f : 0.01f) * (float) std::sin (MathConstants<double>::twoPi * 1000 * i / fs);
            buf.setSample (0, 0, v); buf.setSample (1, 0, v);
            e.process (buf, 0, 1, 2);
            const double gr = e.getGainReductionDb();
            if (i < onN) { maxGr = jmax (maxGr, gr); if (tA < 0 && gr >= 0.632 * 10.5) tA = i / fs; }
            else if (tR < 0 && gr <= maxGr * 0.368) tR = (i - onN) / fs;
        }
        return std::pair<double, double> { tA * 1000, tR * 1000 };
    };
    for (int a = 0; a < 6; ++a)
        std::printf ("  attack %4.1f ms setting -> %6.2f ms\n", BusCompressor::attacks[(size_t) a], timing (a, 0, 0.5).first);
    for (int r = 0; r < 4; ++r)
        std::printf ("  release %4.0f ms setting -> %6.0f ms\n", BusCompressor::releases[(size_t) r], timing (2, r, 0.5).second);
    std::printf ("  release AUTO after a 50 ms burst -> %4.0f ms, after a 2 s sustain -> %4.0f ms\n",
                 timing (2, 4, 0.05).second, timing (2, 4, 2.0).second);

    // 6. Sidechain HPF: 50 Hz kick-like sine at -6 dBFS
    std::printf ("\nSC HPF, 50 Hz at -6 dBFS (threshold -20, 4:1): GR");
    for (int h = 0; h < 4; ++h)
    {
        auto s = clean(); s.thresholdDb = -20; s.ratio = 2; s.attack = 2; s.release = 1; s.scHpf = h;
        std::vector<float> gr; run (sine (50, -6.0f, 1.0), s, &gr);
        std::printf ("  %s: %.1f dB", h == 0 ? "off" : String ((int) BusCompressor::scHpfs[(size_t) h]).toRawUTF8(), gr.back());
    }
    std::printf ("\n");

    // 7. Tape head bump and HF (glue 100 %, quiet signal)
    std::printf ("\nTape GLUE 100%%, -40 dBFS probes, level change in dB:\n");
    for (bool s30 : { false, true })
    {
        std::printf ("  %s IPS:", s30 ? "30" : "15");
        for (double f : { 30.0, 65.0, 110.0, 250.0, 1000.0, 10000.0, 16000.0 })
        {
            auto s = clean(); s.glue = 1; s.speed30 = s30;
            auto y = run (sine (f, -40.0f, 1.0), s);
            std::printf ("  %.0f:%+.2f", f, db (amp (y, 24000, f) / Decibels::decibelsToGain (-40.0)));
        }
        std::printf ("\n");
    }
    {
        auto s = clean(); s.glue = 1;
        auto y = run (sine (10000, -6.0f, 1.0), s);
        std::printf ("  10 kHz at -6 dBFS (dynamic HF softening): %+.2f dB\n", db (amp (y, 24000, 10000) / Decibels::decibelsToGain (-6.0)));
    }

    // 8. Soft clip
    {
        auto s = clean(); s.softClip = true; s.outputDb = 6;
        auto y = run (sine (100, 0.0f, 0.5), s);
        float pk = 0; for (auto v : y) pk = jmax (pk, std::abs (v));
        std::printf ("\nSoft clip, +6 dBFS sine: output peak %.2f dBFS (ceiling %.1f)\n", db (pk), DrumEngine::softClipCeilingDb);
    }

    // 9. Stress and speed
    {
        DrumEngine::Settings s; s.warmth = 1; s.glue = 1; s.thresholdDb = -30; s.ratio = 3; s.attack = 0; s.makeupDb = 15;
        s.inputDb = 18; s.outputDb = 18;
        DrumEngine e; e.setSettings (s); e.prepare (fs, 2);
        AudioBuffer<float> buf (2, block); Random r (4);
        bool finite = true;
        const double t0 = Time::getMillisecondCounterHiRes();
        for (int b = 0; b < (int) (10 * fs / block); ++b)
        {
            if (b % 300 == 0) { s.speed30 = ! s.speed30; s.release = (s.release + 1) % 5; s.softClip = ! s.softClip; s.phaseInvert = ! s.phaseInvert; }
            for (int c = 0; c < 2; ++c) for (int i = 0; i < block; ++i) buf.setSample (c, i, r.nextFloat() * 2 - 1);
            e.setSettings (s); e.process (buf, 0, block, 2);
            for (int c = 0; c < 2; ++c) for (int i = 0; i < block; ++i) finite &= std::isfinite (buf.getSample (c, i));
        }
        const double ms = Time::getMillisecondCounterHiRes() - t0;
        std::printf ("\nStress (everything max, toggling switches): finite=%s\n", finite ? "yes" : "NO");
        std::printf ("Speed: 10 s of stereo in %.0f ms (%.1f%% of one core)\n", ms, ms / 100.0);
    }
    return 0;
}
