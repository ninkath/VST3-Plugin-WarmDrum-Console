// Renders the WarmDrum editor to a PNG with some drums-like signal on the meters.
// usage: WarmDrum_Snapshot out.png [meterMode 0/1/2] [power 1/0]
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File outFile (argc > 1 ? argv[1] : "warmdrum.png");

    WarmDrumProcessor proc;
    proc.setPlayConfigDetails (2, 2, 48000.0, 512);
    auto set = [&proc] (const char* id, float v) { if (auto* p = proc.apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v)); };
    set ("metermode", argc > 2 ? juce::String (argv[2]).getFloatValue() : 1.0f);
    set ("bypass", argc > 3 && juce::String (argv[3]) == "0" ? 1.0f : 0.0f);
    set ("threshold", -18.0f);
    set ("makeup", 4.0f);
    proc.prepareToPlay (48000.0, 512);

    // Kick-and-snare-like bursts
    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    juce::Random r (3);
    for (int b = 0; b < 300; ++b)
    {
        for (int i = 0; i < 512; ++i)
        {
            const int n = b * 512 + i;
            const double t = (n % 24000) / 48000.0;
            const float kick = 0.6f * (float) (std::exp (-t * 18.0) * std::sin (6.2831853 * 55.0 * t));
            const double t2 = ((n + 12000) % 24000) / 48000.0;
            const float snare = 0.3f * (float) std::exp (-t2 * 25.0) * (r.nextFloat() * 2 - 1);
            buf.setSample (0, i, kick + snare); buf.setSample (1, i, kick + 0.8f * snare);
        }
        proc.processBlock (buf, midi);
    }

    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditorAndMakeActive());
    ed->setSize (RackPanel::designWidth, RackPanel::designHeight);
    for (int i = 0; i < 90; ++i)
        if (auto* panel = dynamic_cast<RackPanel*> (ed->getChildComponent (0)))
            panel->tick (1.0f / 60.0f);

    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
    outFile.deleteFile();
    juce::FileOutputStream os (outFile);
    juce::PNGImageFormat().writeImageToStream (img, os);
    std::printf ("wrote %s (%dx%d), latency %d, GR %.1f dB\n", outFile.getFullPathName().toRawUTF8(), img.getWidth(), img.getHeight(),
                 proc.getLatencySamples(), proc.getEngine().getGainReductionDb());
    return 0;
}
