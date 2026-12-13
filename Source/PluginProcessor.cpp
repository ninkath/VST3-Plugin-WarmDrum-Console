#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

static String dbText (float v, int)
{
    if (std::abs (v) < 0.05f) return "0.0 dB";
    return (v > 0.0f ? "+" : "") + String (v, 1) + " dB";
}

AudioProcessorValueTreeState::ParameterLayout WarmDrumProcessor::createParameterLayout()
{
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto gain = [] (const char* id, const char* name, float lo, float hi, float def)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, 0.1f), def,
                                                      AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (dbText));
    };
    auto percent = [] (const char* id, const char* name, float def)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 100.0f, 0.1f), def,
                                                      AudioParameterFloatAttributes().withLabel ("%")
                                                          .withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " %"; }));
    };
    auto choice = [] (const char* id, const char* name, StringArray items, int def)
    {
        return std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def);
    };
    auto onOff = [] (const char* id, const char* name, bool def)
    {
        return std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def);
    };

    layout.add (gain    (ParamIDs::input,     "Input",       -18.0f, 18.0f, 0.0f));
    layout.add (onOff   (ParamIDs::phase,     "Phase Invert", false));
    layout.add (percent (ParamIDs::warmth,    "Tube Warmth",  30.0f));
    layout.add (gain    (ParamIDs::threshold, "Threshold",   -30.0f, 0.0f, -12.0f));
    layout.add (choice  (ParamIDs::ratio,     "Ratio",   { "1.5:1", "2:1", "4:1", "10:1" }, 2));
    layout.add (choice  (ParamIDs::attack,    "Attack",  { "0.1 ms", "0.3 ms", "1 ms", "3 ms", "10 ms", "30 ms" }, 4));
    layout.add (choice  (ParamIDs::release,   "Release", { "100 ms", "300 ms", "600 ms", "1.2 s", "Auto" }, 4));
    layout.add (gain    (ParamIDs::makeup,    "Makeup Gain",   0.0f, 15.0f, 0.0f));
    layout.add (choice  (ParamIDs::scHpf,     "SC HPF",  { "Off", "60 Hz", "90 Hz", "120 Hz" }, 1));
    layout.add (percent (ParamIDs::glue,      "Tape Glue",    30.0f));
    layout.add (choice  (ParamIDs::speed,     "Tape Speed", { "15 IPS", "30 IPS" }, 0));
    layout.add (percent (ParamIDs::mix,       "Mix",         100.0f));
    layout.add (gain    (ParamIDs::output,    "Output",      -18.0f, 18.0f, 0.0f));
    layout.add (onOff   (ParamIDs::softClip,  "Soft Clip",    false));
    layout.add (choice  (ParamIDs::meterMode, "Meter Mode", { "In", "Out", "GR" }, 1));
    layout.add (choice  (ParamIDs::meterCal,  "Meter Calibration", { "-18 dBFS", "-14 dBFS", "-12 dBFS" }, 0));
    layout.add (onOff   (ParamIDs::bypass,    "Bypass",       false));

    return layout;
}

WarmDrumProcessor::WarmDrumProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  AudioChannelSet::stereo(), true)
                          .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "WARMDRUM", createParameterLayout())
{
    bypassParam = apvts.getParameter (ParamIDs::bypass);
}

bool WarmDrumProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

DrumEngine::Settings WarmDrumProcessor::readSettings() const
{
    DrumEngine::Settings s;
    s.inputDb     = value (ParamIDs::input);
    s.phaseInvert = value (ParamIDs::phase) > 0.5f;
    s.warmth      = value (ParamIDs::warmth) * 0.01f;
    s.thresholdDb = value (ParamIDs::threshold);
    s.ratio       = roundToInt (value (ParamIDs::ratio));
    s.attack      = roundToInt (value (ParamIDs::attack));
    s.release     = roundToInt (value (ParamIDs::release));
    s.makeupDb    = value (ParamIDs::makeup);
    s.scHpf       = roundToInt (value (ParamIDs::scHpf));
    s.glue        = value (ParamIDs::glue) * 0.01f;
    s.speed30     = roundToInt (value (ParamIDs::speed)) == 1;
    s.mix         = value (ParamIDs::mix) * 0.01f;
    s.outputDb    = value (ParamIDs::output);
    s.softClip    = value (ParamIDs::softClip) > 0.5f;
    s.bypass      = value (ParamIDs::bypass) > 0.5f;
    return s;
}

void WarmDrumProcessor::prepareToPlay (double sampleRate, int)
{
    engine.setSettings (readSettings());
    engine.prepare (sampleRate, getTotalNumInputChannels());
    setLatencySamples (0);   // strictly zero latency
}

void WarmDrumProcessor::reset()
{
    engine.reset();
}

void WarmDrumProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;
    engine.setSettings (readSettings());
    engine.process (buffer, 0, buffer.getNumSamples(), getTotalNumInputChannels());
}

void WarmDrumProcessor::getStateInformation (MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void WarmDrumProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* WarmDrumProcessor::createEditor()
{
    return new WarmDrumEditor (*this);
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new WarmDrumProcessor();
}
