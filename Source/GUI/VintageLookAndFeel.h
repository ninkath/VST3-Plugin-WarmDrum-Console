#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <map>

namespace Vintage
{
    const juce::Colour plateTop    { 0xff2b3e4c };   // diesel blue powder coat
    const juce::Colour plateBottom { 0xff22323e };
    const juce::Colour ink         { 0xffeae6df };   // warm off-white silkscreen
    const juce::Colour inkDim      { 0xffa9aaa6 };
    const juce::Colour amberHot    { 0xffffbf5e };
    const juce::Colour amberEdge   { 0xffe89628 };

    juce::Font font (float height, bool bold = true);
}

/** Black Bakelite skirted knobs with spun aluminium caps, in any size. */
class VintageLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    VintageLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPosProportional, float rotaryStartAngle,
                           float rotaryEndAngle, juce::Slider&) override;

    juce::Font getSliderPopupFont (juce::Slider&) override { return Vintage::font (14.0f); }

private:
    const juce::Image& getCapImage (int diameterPx);
    std::map<int, juce::Image> capCache;
};
