#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "GUI/VintageLookAndFeel.h"
#include "GUI/Components.h"

/** The 3U rack faceplate, drawn at a fixed design size and scaled by the editor. */
class RackPanel final : public juce::Component
{
public:
    static constexpr int designWidth  = 1540;
    static constexpr int designHeight = 430;

    explicit RackPanel (WarmDrumProcessor&);
    ~RackPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void tick (float dt);

private:
    struct Knob
    {
        juce::Slider slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
        juce::String title;
        juce::StringArray scale;     // labels spread evenly over the travel
        float start = 0.0f, end = 0.0f;
    };

    void addKnob (Knob&, const char* paramID, const juce::String& title, juce::StringArray scale,
                  float startAngle, float endAngle, const juce::String& tooltip);
    void place (Knob&, float cx, float cy, float diameter);
    void drawKnobLegend (juce::Graphics&, const Knob&) const;
    void renderStatic();

    WarmDrumProcessor& processor;
    VintageLookAndFeel lookAndFeel;

    Knob input, output, warmth, threshold, ratio, attack, release, makeup, scHpf, glue, mix;
    std::unique_ptr<ToggleSwitch> phase, speed, softClip, meterMode, meterCal, power;
    SquareVU meterL { "L" }, meterR { "R" };
    juce::TooltipWindow tooltips { this, 700 };

    juce::Image background;
};

class WarmDrumEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit WarmDrumEditor (WarmDrumProcessor&);
    ~WarmDrumEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    RackPanel panel;
    double lastTick = 0.0;
};
