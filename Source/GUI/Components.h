#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "VintageLookAndFeel.h"

/*  Square amber VU meter with an Art Deco ribbed bezel.

    Ballistics follow IEC 60268-17: the needle is a damped spring that reaches 99 % of a
    step in 300 ms with about 1.3 % overshoot, driven by the rectified average level.
*/
class SquareVU final : public juce::Component
{
public:
    enum Mode { input = 0, output = 1, gainReduction = 2 };

    explicit SquareVU (const juce::String& channelName);

    /** level: rectified average (linear), grDb: gain reduction (positive dB). */
    void update (Mode mode, float level, float grDb, float referenceDbfs, float dt);

    void paint (juce::Graphics&) override;
    void resized() override { face = {}; }

private:
    juce::Rectangle<float> faceArea() const;
    juce::Point<float> pivot() const;
    float radius() const;
    float angleFor (float position) const;
    static float positionForVU (float vu);
    void renderStatic();

    juce::String channel;
    juce::Image face;
    Mode shownMode = output;
    float pos = 0.0f, vel = 0.0f;
};

/*  Chrome bat-handle toggle switch, 2 or 3 positions.

    Two positions: up / down. Three positions: left / centre / right.
    legends and paramValues are listed in that order (up first, or left first).
*/
class ToggleSwitch final : public juce::Component, public juce::SettableTooltipClient
{
public:
    ToggleSwitch (juce::RangedAudioParameter& param, juce::StringArray legends, juce::Array<int> paramValues);

    int getPosition() const noexcept { return position; }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

    std::function<void()> onChange;

private:
    juce::Rectangle<float> switchArea() const;

    juce::ParameterAttachment attachment;
    juce::StringArray legends;
    juce::Array<int> values;
    int position = 0;
};
