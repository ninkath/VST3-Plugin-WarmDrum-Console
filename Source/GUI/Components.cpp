#include "Components.h"

#include <cmath>

using namespace juce;

namespace
{
    constexpr float scaleTop = 1.4125f;          // +3 VU in voltage terms
    constexpr float sweep = 0.5f * 1.68f;        // half of the needle travel, radians (~96 degrees total)
    const Colour vuRed  { 0xffb3241b };
    const Colour vuInk  { 0xff1d140a };
}

//==============================================================================
SquareVU::SquareVU (const String& name) : channel (name) {}

Rectangle<float> SquareVU::faceArea() const
{
    auto b = getLocalBounds().toFloat();
    return b.reduced (b.getWidth() * 0.13f, b.getHeight() * 0.1f);
}

float SquareVU::radius() const     { return faceArea().getWidth() * 0.52f; }
Point<float> SquareVU::pivot() const
{
    const auto f = faceArea();
    return { f.getCentreX(), f.getY() + f.getHeight() * 0.27f + radius() };
}

float SquareVU::positionForVU (float vu) { return std::pow (10.0f, vu / 20.0f) / scaleTop; }
float SquareVU::angleFor (float p) const { return -sweep + 2.0f * sweep * p; }

void SquareVU::update (Mode mode, float level, float grDb, float refDbfs, float dt)
{
    float target;
    if (mode == gainReduction)
        target = positionForVU (-jmax (0.0f, grDb));   // rests at 0 VU, swings left with gain reduction
    else
    {
        // Rectified average of a sine is 2/pi of its peak; 0 VU = sine with peaks at the reference
        const float peakEquivalent = level * MathConstants<float>::halfPi;
        target = peakEquivalent / Decibels::decibelsToGain (refDbfs) / scaleTop;
    }
    target = jlimit (0.0f, 1.12f, target);

    if (mode != shownMode)
    {
        shownMode = mode;
        repaint();
    }

    constexpr float omega = 13.42f, zeta = 0.81f;   // IEC 60268-17: 99 % in 300 ms, ~1.3 % overshoot
    const int steps = 10;
    const float h = jlimit (0.0f, 0.1f, dt) / (float) steps;
    for (int i = 0; i < steps; ++i)
    {
        vel += (omega * omega * (target - pos) - 2.0f * zeta * omega * vel) * h;
        pos += vel * h;
    }
    if (pos < -0.02f) { pos = -0.02f; vel = 0.0f; }
    if (pos >  1.13f) { pos =  1.13f; vel = 0.0f; }

    repaint();
}

void SquareVU::renderStatic()
{
    const float s = 2.0f;
    face = Image (Image::ARGB, getWidth() * 2, getHeight() * 2, true);
    Graphics g (face);
    g.addTransform (AffineTransform::scale (s));

    const auto b = getLocalBounds().toFloat();
    const auto f = faceArea();

    // Black square bezel with ribbed Art Deco sides
    g.setGradientFill (ColourGradient (Colour (0xff2a2a2a), b.getX(), b.getY(), Colour (0xff080808), b.getX(), b.getBottom(), false));
    g.fillRoundedRectangle (b, 5.0f);
    g.setColour (Colours::white.withAlpha (0.12f));
    g.drawRoundedRectangle (b.reduced (1.0f), 5.0f, 1.0f);

    const float ribZone = (f.getX() - b.getX());
    for (int side = 0; side < 2; ++side)
    {
        const float x0 = side == 0 ? b.getX() + ribZone * 0.18f : f.getRight() + ribZone * 0.18f;
        const float ribW = ribZone * 0.64f / 4.0f;
        for (int i = 0; i < 4; ++i)
        {
            const auto rib = Rectangle<float> (x0 + ribW * (float) i, f.getY() + 4.0f, ribW * 0.55f, f.getHeight() - 8.0f);
            g.setGradientFill (ColourGradient (Colour (0xff4a4a4a), rib.getX(), 0.0f, Colour (0xff101010), rib.getRight(), 0.0f, false));
            g.fillRoundedRectangle (rib, ribW * 0.25f);
        }
    }

    // Warm incandescent face
    {
        ColourGradient glow (Vintage::amberHot, f.getCentreX(), f.getY() + f.getHeight() * 0.62f,
                             Vintage::amberEdge, f.getX(), f.getY(), true);
        g.setGradientFill (glow);
        g.fillRect (f);
    }

    const auto pv = pivot();
    const float R = radius();
    auto onArc = [pv] (float a, float r) { return Point<float> (pv.x + r * std::sin (a), pv.y - r * std::cos (a)); };

    // Arc: black to 0 VU, red above
    {
        const float a20 = angleFor (positionForVU (-20.0f)), a0 = angleFor (positionForVU (0.0f)), a3 = angleFor (1.0f);
        Path black, red, band;
        black.addCentredArc (pv.x, pv.y, R, R, 0.0f, a20, a0, true);
        red.addCentredArc (pv.x, pv.y, R, R, 0.0f, a0, a3, true);
        band.addCentredArc (pv.x, pv.y, R + 3.0f, R + 3.0f, 0.0f, a0, a3, true);
        g.setColour (vuInk);
        g.strokePath (black, PathStrokeType (1.4f));
        g.setColour (vuRed);
        g.strokePath (band, PathStrokeType (5.0f));
        g.strokePath (red, PathStrokeType (1.4f));
    }

    struct Mark { float vu; const char* text; };
    const Mark marks[] = { { -20, "20" }, { -10, "10" }, { -7, "7" }, { -5, "5" }, { -3, "3" }, { -2, "" },
                           { -1, "" }, { 0, "0" }, { 1, "1" }, { 2, "2" }, { 3, "3" } };
    const float fontH = jmax (8.0f, f.getHeight() * 0.1f);
    g.setFont (Vintage::font (fontH));
    for (const auto& m : marks)
    {
        const float a = angleFor (positionForVU (m.vu));
        g.setColour (m.vu > 0 ? vuRed : vuInk);
        g.drawLine (Line<float> (onArc (a, R), onArc (a, R + 8.0f)), 1.3f);
        if (*m.text != 0)
            g.drawText (m.text, Rectangle<float> (fontH * 2.0f, fontH).withCentre (onArc (a, R + 8.0f + fontH * 0.7f)),
                    Justification::centred, false);
    }
    for (float vu : { -15.0f, -6.0f, -4.0f, -0.5f, 0.5f })
    {
        const float a = angleFor (positionForVU (vu));
        g.setColour (vu > 0 ? vuRed : vuInk);
        g.drawLine (Line<float> (onArc (a, R), onArc (a, R + 4.5f)), 1.0f);
    }

    // Minus / plus at the arc ends
    g.setFont (Vintage::font (fontH * 1.3f));
    g.setColour (vuInk);
    g.drawText (String::fromUTF8 ("\xe2\x80\x93"), Rectangle<float> (fontH * 2.0f, fontH * 1.3f).withCentre (onArc (angleFor (positionForVU (-20.0f)) + 0.05f, R - fontH * 1.2f)),
                Justification::centred, false);
    g.setColour (vuRed);
    g.drawText ("+", Rectangle<float> (fontH * 2.0f, fontH * 1.3f).withCentre (onArc (angleFor (1.0f) - 0.05f, R - fontH * 1.2f)),
                Justification::centred, false);

    // Legends
    g.setColour (vuInk);
    g.setFont (Vintage::font (f.getHeight() * 0.17f));
    g.drawText ("VU", Rectangle<float> (f.getWidth(), f.getHeight() * 0.2f).withCentre ({ f.getCentreX(), f.getY() + f.getHeight() * 0.56f }),
                Justification::centred, false);
    g.setFont (Vintage::font (f.getHeight() * 0.09f));
    g.drawText (channel, Rectangle<float> (f.getHeight() * 0.2f, f.getHeight() * 0.12f).withPosition (f.getX() + 4.0f, f.getBottom() - f.getHeight() * 0.28f),
                Justification::centredLeft, false);
}

void SquareVU::paint (Graphics& g)
{
    if (face.isNull())
        renderStatic();
    g.drawImage (face, getLocalBounds().toFloat());

    const auto f = faceArea();

    // What the meter is showing
    const char* modeText[] = { "INPUT", "OUTPUT", "GAIN REDUCTION" };
    g.setColour (vuInk.withAlpha (0.85f));
    g.setFont (Vintage::font (f.getHeight() * 0.075f));
    g.drawText (modeText[(int) shownMode], Rectangle<float> (f.getWidth(), f.getHeight() * 0.1f)
                    .withCentre ({ f.getCentreX(), f.getY() + f.getHeight() * 0.7f }), Justification::centred, false);

    // Needle
    {
        Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (f.toNearestInt());
        const auto pv = pivot();
        const float a = angleFor (pos);
        const auto tip  = Point<float> (pv.x + (radius() + 10.0f) * std::sin (a), pv.y - (radius() + 10.0f) * std::cos (a));
        const auto base = Point<float> (pv.x + radius() * 0.35f * std::sin (a), pv.y - radius() * 0.35f * std::cos (a));
        g.setColour (Colours::black.withAlpha (0.2f));
        g.drawLine (Line<float> (base.translated (2.0f, 2.5f), tip.translated (2.0f, 2.5f)), 1.8f);
        g.setColour (Colour (0xff111111));
        g.drawLine (Line<float> (base, tip), 1.5f);
    }

    // Pivot cover, glass sheen, inner shadow
    {
        auto cover = f.withTop (f.getBottom() - f.getHeight() * 0.15f);
        g.setGradientFill (ColourGradient (Colour (0xff3a3a3a), 0.0f, cover.getY(), Colour (0xff141414), 0.0f, cover.getBottom(), false));
        g.fillRect (cover);

        g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.16f), f.getX(), f.getY(),
                                           Colours::transparentWhite, f.getX() + f.getWidth() * 0.6f, f.getY() + f.getHeight() * 0.6f, false));
        g.fillRect (f);
        g.setColour (Colours::black.withAlpha (0.55f));
        g.drawRect (f, 2.0f);
    }
}

//==============================================================================
ToggleSwitch::ToggleSwitch (RangedAudioParameter& p, StringArray l, Array<int> v)
    : attachment (p, [this] (float value)
                  {
                      const int idx = values.indexOf (roundToInt (value));
                      position = jmax (0, idx);
                      repaint();
                      if (onChange) onChange();
                  }),
      legends (std::move (l)), values (std::move (v))
{
    attachment.sendInitialUpdate();
    setMouseCursor (MouseCursor::PointingHandCursor);
}

Rectangle<float> ToggleSwitch::switchArea() const
{
    auto b = getLocalBounds().toFloat();
    if (values.size() == 2)
        return b.withSizeKeepingCentre (b.getHeight() * 0.62f, b.getHeight() * 0.62f).withX (b.getX() + 2.0f);
    const float d = b.getHeight() * 0.44f;
    return Rectangle<float> (d, d).withCentre ({ b.getCentreX(), b.getY() + b.getHeight() * 0.66f });
}

void ToggleSwitch::mouseDown (const MouseEvent& e)
{
    int next = position;
    if (values.size() == 2)
        next = 1 - position;
    else
        next = jlimit (0, values.size() - 1, (int) ((float) e.x / (float) getWidth() * (float) values.size()));

    attachment.setValueAsCompleteGesture ((float) values[next]);
}

void ToggleSwitch::paint (Graphics& g)
{
    const auto area = switchArea();
    const auto c = area.getCentre();
    const float r = area.getWidth() * 0.5f;

    // Mounting plate and hex nut
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillEllipse (area.expanded (3.0f).translated (0.0f, 2.0f));
    Path hex;
    hex.addPolygon (c, 6, r * 0.95f, 0.0f);
    g.setGradientFill (ColourGradient (Colour (0xffe6e6e6), c.x - r, c.y - r, Colour (0xff5a5a5a), c.x + r, c.y + r, false));
    g.fillPath (hex);
    g.setColour (Colours::black.withAlpha (0.6f));
    g.strokePath (hex, PathStrokeType (1.0f));
    g.setGradientFill (ColourGradient (Colour (0xff3a3a3a), c.x, c.y - r, Colour (0xff9a9a9a), c.x, c.y + r, false));
    g.fillEllipse (Rectangle<float> (r * 1.1f, r * 1.1f).withCentre (c));

    // Bat handle direction
    float angle;   // 0 = up
    if (values.size() == 2) angle = position == 0 ? 0.0f : MathConstants<float>::pi;
    else                    angle = (float) (position - 1) * 0.75f;

    const float len = r * 1.55f;
    const auto tip = Point<float> (c.x + len * std::sin (angle), c.y - len * std::cos (angle));
    {
        Path bat;
        const float w0 = r * 0.32f, w1 = r * 0.5f;
        const auto perp = Point<float> (std::cos (angle), std::sin (angle));
        bat.startNewSubPath (c + perp * w0);
        bat.lineTo (tip + perp * w1 * 0.6f);
        bat.lineTo (tip - perp * w1 * 0.6f);
        bat.lineTo (c - perp * w0);
        bat.closeSubPath();
        g.setGradientFill (ColourGradient (Colour (0xfff7f7f7), tip.x - r * 0.3f, tip.y, Colour (0xff6e6e6e), tip.x + r * 0.5f, tip.y, false));
        g.fillPath (bat);
        g.fillEllipse (Rectangle<float> (w1 * 1.25f, w1 * 1.25f).withCentre (tip));
        g.setColour (Colours::white.withAlpha (0.9f));
        g.fillEllipse (Rectangle<float> (w1 * 0.45f, w1 * 0.45f).withCentre (tip.translated (-w1 * 0.15f, -w1 * 0.15f)));
    }

    // Legends
    const auto b = getLocalBounds().toFloat();
    g.setFont (Vintage::font (11.0f));
    if (values.size() == 2)
    {
        const float x = area.getRight() + 6.0f;
        for (int i = 0; i < 2; ++i)
        {
            g.setColour (i == position ? Vintage::ink : Vintage::inkDim.withAlpha (0.7f));
            g.drawText (legends[i], Rectangle<float> (x, i == 0 ? b.getY() : b.getBottom() - 14.0f, b.getRight() - x, 14.0f),
                        Justification::centredLeft, false);
        }
    }
    else
    {
        const Justification just[] = { Justification::centredLeft, Justification::centred, Justification::centredRight };
        for (int i = 0; i < values.size(); ++i)
        {
            g.setColour (i == position ? Vintage::ink : Vintage::inkDim.withAlpha (0.7f));
            g.drawText (legends[i], b.withHeight (14.0f), just[jmin (i, 2)], false);
        }
    }
}
