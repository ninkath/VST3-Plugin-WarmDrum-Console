#include "VintageLookAndFeel.h"

#include <cmath>

using namespace juce;

Font Vintage::font (float height, bool bold)
{
    return Font (FontOptions (height, bold ? Font::bold : Font::plain));
}

VintageLookAndFeel::VintageLookAndFeel()
{
    setColour (BubbleComponent::backgroundColourId, Colour (0xee141c22));
    setColour (BubbleComponent::outlineColourId, Colour (0xff6c7f8c));
    setColour (TooltipWindow::textColourId, Vintage::ink);
}

const Image& VintageLookAndFeel::getCapImage (int d)
{
    if (auto it = capCache.find (d); it != capCache.end())
        return it->second;

    Image img (Image::ARGB, d, d, true);
    {
        Image::BitmapData px (img, Image::BitmapData::writeOnly);
        const float r = d * 0.5f, light = -0.75f;
        Random rng (2024);
        std::vector<float> rings ((size_t) d * 2 + 2);
        for (auto& n : rings) n = (rng.nextFloat() - 0.5f) * 0.07f;

        for (int y = 0; y < d; ++y)
            for (int x = 0; x < d; ++x)
            {
                const float dx = (float) x + 0.5f - r, dy = (float) y + 0.5f - r;
                const float dist = std::sqrt (dx * dx + dy * dy);
                if (dist > r) continue;

                const float a = std::atan2 (dy, dx);
                float v = 0.64f + 0.22f * std::cos (2.0f * (a - light)) + 0.05f * std::cos (6.0f * (a - light) + 0.4f);
                v += rings[(size_t) (dist * 2.0f) % rings.size()];
                const float edge = (r - dist) / r;
                if (edge < 0.07f) v *= 0.55f + 0.45f * (edge / 0.07f);
                v = jlimit (0.0f, 1.0f, v);
                px.setPixelColour (x, y, Colour::fromFloatRGBA (v * 0.96f, v * 0.98f, v, jlimit (0.0f, 1.0f, r - dist)));
            }
    }
    return capCache.emplace (d, std::move (img)).first->second;
}

static Point<float> polar (Point<float> c, float angle, float radius)
{
    return { c.x + radius * std::sin (angle), c.y - radius * std::cos (angle) };
}

void VintageLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int width, int height,
                                           float pos, float startAngle, float endAngle, Slider&)
{
    const auto b = Rectangle<int> (x, y, width, height).toFloat().reduced (2.0f);
    const auto c = b.getCentre();
    const float R = jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const float angle = startAngle + pos * (endAngle - startAngle);
    auto circle = [c] (float r) { return Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c); };

    // Shadow on the faceplate
    {
        Path p; p.addEllipse (circle (R).translated (0.0f, R * 0.07f));
        DropShadow (Colours::black.withAlpha (0.75f), (int) (R * 0.25f), { 0, (int) (R * 0.1f) }).drawForPath (g, p);
    }

    // Skirt: wide glossy Bakelite flange
    g.setGradientFill (ColourGradient (Colour (0xff3c3c3c), c.x, c.y - R, Colour (0xff050505), c.x, c.y + R, false));
    g.fillEllipse (circle (R));
    g.setColour (Colours::white.withAlpha (0.10f));
    g.drawEllipse (circle (R - 1.0f), 1.0f);

    // White indicator line on the skirt
    g.setColour (Vintage::ink);
    g.drawLine (Line<float> (polar (c, angle, R * 0.74f), polar (c, angle, R * 0.97f)), jmax (2.0f, R * 0.06f));

    // Raised body with fluted grip edge
    const float bodyR = R * 0.74f;
    g.setGradientFill (ColourGradient (Colour (0xff2e2e2e), c.x, c.y - bodyR, Colour (0xff070707), c.x, c.y + bodyR, false));
    g.fillEllipse (circle (bodyR));
    const int flutes = jmax (24, roundToInt (bodyR * 0.9f));
    for (int i = 0; i < flutes; ++i)
    {
        const float a = MathConstants<float>::twoPi * (float) i / (float) flutes;
        const float lit = 0.5f + 0.5f * std::cos (a + 0.6f);
        g.setColour (Colours::white.withAlpha (0.04f + 0.10f * lit));
        g.drawLine (Line<float> (polar (c, a, bodyR * 0.86f), polar (c, a, bodyR * 0.99f)), 1.2f);
    }
    g.setColour (Colours::black);
    g.drawEllipse (circle (bodyR), 1.0f);

    // Spun aluminium cap
    const float capR = bodyR * 0.82f;
    {
        const float scale = jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
        const auto& cap = getCapImage (jmax (8, roundToInt (capR * 2.0f * scale)));
        g.setImageResamplingQuality (Graphics::highResamplingQuality);
        g.drawImage (cap, circle (capR));
        g.setColour (Colours::black.withAlpha (0.5f));
        g.drawEllipse (circle (capR), 1.0f);
    }

    // Indicator continues across the cap: white with a dark edge so it reads on silver
    const Line<float> capLine (polar (c, angle, capR * 0.3f), polar (c, angle, capR * 0.97f));
    g.setColour (Colours::black.withAlpha (0.55f));
    g.drawLine (capLine, jmax (3.2f, R * 0.075f));
    g.setColour (Colours::white);
    g.drawLine (capLine, jmax (1.6f, R * 0.04f));
}
