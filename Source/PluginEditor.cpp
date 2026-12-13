#include "PluginEditor.h"

#include <cmath>

using namespace juce;

namespace
{
    constexpr float pi = MathConstants<float>::pi;
    constexpr float fullStart = pi * 1.25f, fullEnd = pi * 2.75f;   // 7 o'clock to 5 o'clock

    // Symmetric travel around 12 o'clock for stepped knobs
    constexpr float stepStart (float halfDegrees) { return 2.0f * pi - halfDegrees * pi / 180.0f; }
    constexpr float stepEnd   (float halfDegrees) { return 2.0f * pi + halfDegrees * pi / 180.0f; }

    Point<float> polar (Point<float> c, float angle, float r) { return { c.x + r * std::sin (angle), c.y - r * std::cos (angle) }; }

    const Rectangle<float> accessPanel { 74.0f, 338.0f, 1392.0f, 84.0f };
    const Point<float> jewelCentre { 834.0f, 250.0f };

    void drawSlottedScrew (Graphics& g, Point<float> c, float r, float slotAngle)
    {
        g.setColour (Colours::black.withAlpha (0.45f));
        g.fillEllipse (Rectangle<float> (r * 2.0f + 2.0f, r * 2.0f + 2.0f).withCentre (c.translated (0.5f, 1.5f)));
        g.setGradientFill (ColourGradient (Colour (0xffd2d2d2), c.x - r * 0.6f, c.y - r * 0.8f, Colour (0xff4c4c4c), c.x + r, c.y + r, true));
        g.fillEllipse (Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c));
        const auto d = Point<float> (std::cos (slotAngle), std::sin (slotAngle)) * (r * 0.8f);
        g.setColour (Colour (0xff1a1a1a));
        g.drawLine (Line<float> (c - d, c + d), r * 0.28f);
    }
}

//==============================================================================
RackPanel::RackPanel (WarmDrumProcessor& p) : processor (p)
{
    setLookAndFeel (&lookAndFeel);

    const StringArray gainScale { "-18", "-12", "-6", "0", "+6", "+12", "+18" };
    const StringArray tenScale  { "0", "2", "4", "6", "8", "10" };

    addKnob (input,     ParamIDs::input,     "INPUT",       gainScale, fullStart, fullEnd, "Input gain into the tube and compressor");
    addKnob (output,    ParamIDs::output,    "OUTPUT",      gainScale, fullStart, fullEnd, "Output trim");
    addKnob (warmth,    ParamIDs::warmth,    "TUBE WARMTH", tenScale,  fullStart, fullEnd, "Triode saturation: mostly 2nd harmonic");
    addKnob (threshold, ParamIDs::threshold, "THRESHOLD",   { "-30", "", "", "-12", "", "0" }, fullStart, fullEnd, "Compressor threshold");
    addKnob (ratio,     ParamIDs::ratio,     "RATIO",       { "1.5", "2", "4", "10" }, stepStart (75), stepEnd (75), "Compressor ratio");
    addKnob (attack,    ParamIDs::attack,    "ATTACK",      { ".1", ".3", "1", "3", "10", "30" }, stepStart (125), stepEnd (125), "Attack time in ms");
    addKnob (release,   ParamIDs::release,   "RELEASE",     { ".1", ".3", ".6", "1.2", "A" }, stepStart (110), stepEnd (110), "Release time in seconds, A = auto (program dependent)");
    addKnob (makeup,    ParamIDs::makeup,    "MAKEUP",      { "0", "", "", "9", "", "15" }, fullStart, fullEnd, "Makeup gain after the compressor");
    addKnob (scHpf,     ParamIDs::scHpf,     "SC HPF",      { "OFF", "60", "90", "120" }, stepStart (75), stepEnd (75), "Sidechain high-pass: stops the kick from pumping the compressor");
    addKnob (glue,      ParamIDs::glue,      "TAPE GLUE",   tenScale,  fullStart, fullEnd, "Drive into the tape stage");
    addKnob (mix,       ParamIDs::mix,       "MIX",         { "DRY", "", "", "", "", "WET" }, fullStart, fullEnd, "Parallel mix: dry to fully processed");

    auto& ap = processor.apvts;
    phase     = std::make_unique<ToggleSwitch> (*ap.getParameter (ParamIDs::phase),     StringArray { "INV", "NORM" },  Array<int> { 1, 0 });
    speed     = std::make_unique<ToggleSwitch> (*ap.getParameter (ParamIDs::speed),     StringArray { "30", "15" },     Array<int> { 1, 0 });
    softClip  = std::make_unique<ToggleSwitch> (*ap.getParameter (ParamIDs::softClip),  StringArray { "ON", "OFF" },    Array<int> { 1, 0 });
    power     = std::make_unique<ToggleSwitch> (*ap.getParameter (ParamIDs::bypass),    StringArray { "ON", "OFF" },    Array<int> { 0, 1 });
    meterMode = std::make_unique<ToggleSwitch> (*ap.getParameter (ParamIDs::meterMode), StringArray { "IN", "OUT", "GR" }, Array<int> { 0, 1, 2 });
    meterCal  = std::make_unique<ToggleSwitch> (*ap.getParameter (ParamIDs::meterCal),  StringArray { "-18", "-14", "-12" }, Array<int> { 0, 1, 2 });

    phase->setTooltip ("Phase invert");
    speed->setTooltip ("Tape speed: 15 IPS has more low-end bump around 65 Hz, 30 IPS is cleaner and bumps higher");
    softClip->setTooltip ("Soft clip safety ceiling at -0.3 dBFS");
    power->setTooltip ("Power: OFF bypasses the whole unit (same as the host's bypass)");
    meterMode->setTooltip ("Meter shows input, output or gain reduction");
    meterCal->setTooltip ("Meter calibration: 0 VU = -18, -14 or -12 dBFS");
    power->onChange = [this] { repaint(); };

    for (auto* t : { phase.get(), speed.get(), softClip.get(), power.get(), meterMode.get(), meterCal.get() })
        addAndMakeVisible (t);

    addAndMakeVisible (meterL);
    addAndMakeVisible (meterR);
}

RackPanel::~RackPanel()
{
    setLookAndFeel (nullptr);
}

void RackPanel::addKnob (Knob& k, const char* paramID, const String& title, StringArray scale,
                         float startAngle, float endAngle, const String& tooltip)
{
    k.title = title; k.scale = std::move (scale); k.start = startAngle; k.end = endAngle;

    auto& s = k.slider;
    s.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    s.setRotaryParameters (startAngle, endAngle, true);
    s.setMouseDragSensitivity (k.scale.size() <= 6 && dynamic_cast<AudioParameterChoice*> (processor.apvts.getParameter (paramID)) ? 120 : 240);
    s.setPopupDisplayEnabled (true, true, this);
    s.setTooltip (tooltip);
    s.setTitle (title);
    addAndMakeVisible (s);

    k.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (processor.apvts, paramID, s);
    if (auto* param = processor.apvts.getParameter (paramID))
        s.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
}

void RackPanel::place (Knob& k, float cx, float cy, float d)
{
    k.slider.setBounds (Rectangle<float> (d, d).withCentre ({ cx, cy }).toNearestInt());
}

void RackPanel::resized()
{
    place (input,  175.0f, 168.0f, 170.0f);
    place (output, 1365.0f, 168.0f, 170.0f);

    // Left: the compressor
    place (threshold, 320.0f, 104.0f, 74.0f);
    place (ratio,     435.0f, 104.0f, 74.0f);
    place (makeup,    550.0f, 104.0f, 74.0f);
    place (scHpf,     320.0f, 250.0f, 74.0f);
    place (attack,    435.0f, 250.0f, 74.0f);
    place (release,   550.0f, 250.0f, 74.0f);

    // Right: colour stages and mix
    place (warmth, 1005.0f, 104.0f, 84.0f);
    place (glue,  1140.0f, 104.0f, 84.0f);
    place (mix,   1005.0f, 250.0f, 84.0f);
    speed->setBounds (1115, 228, 70, 44);

    phase->setBounds    (155, 286, 76, 44);
    softClip->setBounds (1345, 286, 76, 44);

    meterL.setBounds (624, 30, 140, 128);
    meterR.setBounds (776, 30, 140, 128);
    meterMode->setBounds (614, 208, 86, 60);
    meterCal->setBounds  (712, 208, 86, 60);
    power->setBounds     (858, 228, 66, 44);

    background = {};
}

void RackPanel::drawKnobLegend (Graphics& g, const Knob& k) const
{
    const auto b = k.slider.getBounds().toFloat();
    const auto c = b.getCentre();
    const float R = b.getWidth() * 0.5f;
    const bool big = R > 60.0f;

    g.setColour (Vintage::ink);
    g.setFont (Vintage::font (big ? 20.0f : 12.5f));
    g.drawText (k.title, Rectangle<float> (160.0f, 18.0f).withCentre ({ c.x, b.getY() - (big ? 30.0f : 30.0f) }), Justification::centred, false);

    const int n = k.scale.size();
    g.setFont (Vintage::font (big ? 12.0f : 9.5f));
    for (int i = 0; i < n; ++i)
    {
        const float a = k.start + (k.end - k.start) * (float) i / (float) jmax (1, n - 1);
        g.setColour (Vintage::ink.withAlpha (0.9f));
        g.drawLine (Line<float> (polar (c, a, R * 1.03f), polar (c, a, R * (big ? 1.11f : 1.14f))), big ? 1.8f : 1.3f);
        if (k.scale[i].isNotEmpty())
            g.drawText (k.scale[i], Rectangle<float> (34.0f, 12.0f).withCentre (polar (c, a, R * (big ? 1.22f : 1.32f) + 3.0f)),
                        Justification::centred, false);
    }

    // Fine ticks between the labels on continuous knobs
    if (! (k.start > pi * 1.5f && k.start < pi * 2.0f && k.end < pi * 2.5f) && n > 1)
    {
        const int fine = (n - 1) * 4;
        g.setColour (Vintage::ink.withAlpha (0.4f));
        for (int i = 0; i <= fine; ++i)
        {
            if (i % 4 == 0) continue;
            const float a = k.start + (k.end - k.start) * (float) i / (float) fine;
            g.drawLine (Line<float> (polar (c, a, R * 1.03f), polar (c, a, R * 1.07f)), 1.0f);
        }
    }
}

void RackPanel::renderStatic()
{
    const float s = 2.0f;
    const int W = designWidth * 2, H = designHeight * 2;
    background = Image (Image::ARGB, W, H, true);

    // Powder-coated blue plate with fine brushed grain
    {
        Image::BitmapData px (background, Image::BitmapData::writeOnly);
        Random rng (77);
        std::vector<float> rows ((size_t) H);
        for (auto& r : rows) r = rng.nextFloat() - 0.5f;
        const auto top = Vintage::plateTop, bot = Vintage::plateBottom;
        for (int y = 0; y < H; ++y)
        {
            const float t = (float) y / (float) H;
            const auto base = top.interpolatedWith (bot, t);
            for (int x = 0; x < W; ++x)
            {
                const float n = 0.025f * rows[(size_t) y] + 0.02f * (rng.nextFloat() - 0.5f);
                px.setPixelColour (x, y, n >= 0 ? base.brighter (n * 3.0f) : base.darker (-n * 3.0f));
            }
        }
    }

    Graphics g (background);
    g.addTransform (AffineTransform::scale (s));
    const auto b = getLocalBounds().toFloat();

    // Beveled edges of the plate
    g.setColour (Colours::white.withAlpha (0.14f));
    g.fillRect (b.withHeight (2.0f));
    g.fillRect (b.withWidth (2.0f));
    g.setColour (Colours::black.withAlpha (0.45f));
    g.fillRect (b.withTop (b.getBottom() - 2.5f));
    g.fillRect (b.withLeft (b.getRight() - 2.5f));

    // Rack ears: fold lines and slotted mounting holes with screws
    for (float x : { 58.0f, 1482.0f })
    {
        g.setColour (Colours::black.withAlpha (0.35f));
        g.fillRect (Rectangle<float> (x - 1.0f, 0.0f, 1.5f, b.getHeight()));
        g.setColour (Colours::white.withAlpha (0.07f));
        g.fillRect (Rectangle<float> (x + 0.5f, 0.0f, 1.0f, b.getHeight()));
    }
    for (float x : { 29.0f, 1511.0f })
        for (float y : { 62.0f, 368.0f })
        {
            const auto slot = Rectangle<float> (34.0f, 18.0f).withCentre ({ x, y });
            g.setColour (Colour (0xff0b1014));
            g.fillRoundedRectangle (slot, 9.0f);
            g.setColour (Colours::white.withAlpha (0.08f));
            g.drawRoundedRectangle (slot.translated (0.0f, 1.0f), 9.0f, 1.0f);
            drawSlottedScrew (g, { x + (y < 200 ? -4.0f : 5.0f), y }, 8.0f, y < 200 ? 0.4f : 1.2f);
        }

    // Hinged access panel along the bottom
    {
        g.setColour (Colours::black.withAlpha (0.12f));
        g.fillRect (accessPanel);
        g.setColour (Colours::black.withAlpha (0.55f));
        g.fillRect (accessPanel.withHeight (1.5f));
        g.setColour (Colours::white.withAlpha (0.1f));
        g.fillRect (accessPanel.withHeight (1.0f).translated (0.0f, 1.5f));

        // Piano hinge
        const float hy = accessPanel.getBottom() - 7.0f;
        for (float x = accessPanel.getX() + 6.0f; x < accessPanel.getRight() - 30.0f; x += 30.0f)
        {
            const auto knuckle = Rectangle<float> (x, hy, 28.0f, 6.0f);
            g.setGradientFill (ColourGradient (Colour (0xffbfc4c8), 0.0f, knuckle.getY(), Colour (0xff4b5157), 0.0f, knuckle.getBottom(), false));
            g.fillRoundedRectangle (knuckle, 3.0f);
        }

        // Knurled thumbscrews
        for (float x : { 112.0f, 1428.0f })
        {
            const Point<float> c { x, accessPanel.getCentreY() - 3.0f };
            g.setColour (Colours::black.withAlpha (0.4f));
            g.fillEllipse (Rectangle<float> (26.0f, 26.0f).withCentre (c.translated (0.5f, 2.0f)));
            g.setGradientFill (ColourGradient (Colour (0xffe2e2e2), c.x - 8.0f, c.y - 10.0f, Colour (0xff5c5c5c), c.x + 8.0f, c.y + 10.0f, false));
            g.fillEllipse (Rectangle<float> (24.0f, 24.0f).withCentre (c));
            for (int i = 0; i < 28; ++i)
            {
                const float a = MathConstants<float>::twoPi * (float) i / 28.0f;
                g.setColour (Colours::black.withAlpha (0.25f));
                g.drawLine (Line<float> (polar (c, a, 9.0f), polar (c, a, 12.0f)), 0.8f);
            }
        }

        // Embossed nameplate
        const auto plate = Rectangle<float> (340.0f, 46.0f).withCentre ({ 770.0f, accessPanel.getCentreY() - 3.0f });
        g.setColour (Colours::black.withAlpha (0.5f));
        g.fillRoundedRectangle (plate.translated (1.0f, 2.0f), 4.0f);
        g.setGradientFill (ColourGradient (Colour (0xffd9d4c8), plate.getX(), plate.getY(), Colour (0xff8f8a7f), plate.getX(), plate.getBottom(), false));
        g.fillRoundedRectangle (plate, 4.0f);
        const auto inner = plate.reduced (4.0f);
        g.setColour (Colour (0xff1e2a33));
        g.fillRoundedRectangle (inner, 3.0f);
        for (float rx : { inner.getX() + 8.0f, inner.getRight() - 8.0f })
        {
            g.setColour (Colour (0xffbdb8ac));
            g.fillEllipse (Rectangle<float> (5.0f, 5.0f).withCentre ({ rx, inner.getCentreY() }));
        }
        g.setColour (Colours::black.withAlpha (0.6f));
        g.setFont (Vintage::font (20.0f));
        g.drawText ("WARMDRUM CONSOLE", inner.withTrimmedBottom (12.0f).translated (0.0f, 1.0f), Justification::centred, false);
        g.setColour (Vintage::ink);
        g.drawText ("WARMDRUM CONSOLE", inner.withTrimmedBottom (12.0f), Justification::centred, false);
        g.setFont (Vintage::font (8.5f, false));
        g.setColour (Vintage::inkDim);
        g.drawText (String::fromUTF8 ("DRUM CHANNEL  \xc2\xb7  BUS LEVELING AMPLIFIER"), inner.withTrimmedTop (22.0f), Justification::centred, false);
    }

    // Knob legends
    for (auto* k : { &input, &output, &warmth, &threshold, &ratio, &attack, &release, &makeup, &scHpf, &glue, &mix })
        drawKnobLegend (g, *k);

    // Toggle switch titles
    g.setColour (Vintage::ink);
    g.setFont (Vintage::font (12.5f));
    auto caption = [&g] (const String& t, float cx, float y) { g.drawText (t, Rectangle<float> (140.0f, 16.0f).withCentre ({ cx, y }), Justification::centred, false); };
    caption ("TAPE IPS", 1140.0f, 216.0f);
    caption (String::fromUTF8 ("PHASE \xc3\x98"), 193.0f, 276.0f);
    caption ("SOFT CLIP", 1383.0f, 276.0f);
    caption ("METER", 657.0f, 196.0f);
    caption ("0 VU CAL", 755.0f, 196.0f);
    caption ("POWER", 864.0f, 212.0f);

    // Section headers
    auto header = [&g] (const String& t, float x0, float x1)
    {
        const float y = 16.0f, cx = (x0 + x1) * 0.5f, tw = (float) t.length() * 7.5f + 16.0f;
        g.setColour (Vintage::ink.withAlpha (0.35f));
        g.drawLine (x0, y, cx - tw * 0.5f, y, 1.0f);
        g.drawLine (cx + tw * 0.5f, y, x1, y, 1.0f);
        g.setColour (Vintage::inkDim);
        g.setFont (Vintage::font (10.5f));
        g.drawText (t, Rectangle<float> (tw, 12.0f).withCentre ({ cx, y }), Justification::centred, false);
    };
    header ("VCA COMPRESSOR", 275.0f, 595.0f);
    header ("TUBE", 965.0f, 1045.0f);
    header ("TAPE", 1100.0f, 1180.0f);

    // Jewel bezel (the lens itself is drawn live)
    g.setGradientFill (ColourGradient (Colour (0xffeeeeee), jewelCentre.x - 12.0f, jewelCentre.y - 12.0f,
                                       Colour (0xff4a4a4a), jewelCentre.x + 12.0f, jewelCentre.y + 12.0f, false));
    g.fillEllipse (Rectangle<float> (34.0f, 34.0f).withCentre (jewelCentre));
}

void RackPanel::paint (Graphics& g)
{
    if (background.isNull())
        renderStatic();
    g.drawImage (background, getLocalBounds().toFloat());

    // Faceted jewel pilot light, lit when the unit is powered
    const bool on = power != nullptr && power->getPosition() == 0;
    const auto c = jewelCentre;
    const float r = 12.5f;
    if (on)
    {
        g.setGradientFill (ColourGradient (Colour (0x88ff6a2a), c.x, c.y, Colour (0x00ff6a2a), c.x + r * 2.6f, c.y, true));
        g.fillEllipse (Rectangle<float> (r * 5.2f, r * 5.2f).withCentre (c));
    }
    g.setGradientFill (ColourGradient (on ? Colour (0xffffd08a) : Colour (0xff6a2a1e), c.x - r * 0.3f, c.y - r * 0.3f,
                                       on ? Colour (0xffd8361a) : Colour (0xff2a0d0a), c.x + r, c.y + r, true));
    g.fillEllipse (Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c));

    // Facets
    for (int i = 0; i < 8; ++i)
    {
        const float a0 = MathConstants<float>::twoPi * (float) i / 8.0f, a1 = a0 + MathConstants<float>::twoPi / 8.0f;
        Path facet;
        facet.startNewSubPath (polar (c, a0, r * 0.45f));
        facet.lineTo (polar (c, a0, r * 0.98f));
        facet.lineTo (polar (c, a1, r * 0.98f));
        facet.lineTo (polar (c, a1, r * 0.45f));
        facet.closeSubPath();
        const float shade = 0.5f + 0.5f * std::cos (a0 + 0.8f);
        g.setColour ((i % 2 == 0 ? Colours::white : Colours::black).withAlpha (on ? 0.10f + 0.12f * shade : 0.08f));
        g.fillPath (facet);
    }
    Path table;
    table.addPolygon (c, 8, r * 0.45f, MathConstants<float>::pi / 8.0f);
    g.setColour (Colours::white.withAlpha (on ? 0.35f : 0.08f));
    g.fillPath (table);
}

void RackPanel::tick (float dt)
{
    const auto& e = processor.getEngine();
    const auto mode = (SquareVU::Mode) jlimit (0, 2, meterMode->getPosition());
    const float refs[] = { -18.0f, -14.0f, -12.0f };
    const float ref = refs[jlimit (0, 2, meterCal->getPosition())];
    const float gr = e.getGainReductionDb();

    meterL.update (mode, mode == SquareVU::input ? e.getInputLevel (0) : e.getOutputLevel (0), gr, ref, dt);
    meterR.update (mode, mode == SquareVU::input ? e.getInputLevel (1) : e.getOutputLevel (1), gr, ref, dt);
}

//==============================================================================
WarmDrumEditor::WarmDrumEditor (WarmDrumProcessor& p)
    : AudioProcessorEditor (p), panel (p)
{
    addAndMakeVisible (panel);
    panel.setBounds (0, 0, RackPanel::designWidth, RackPanel::designHeight);

    setResizable (true, false);
    setResizeLimits (RackPanel::designWidth / 2, RackPanel::designHeight / 2,
                     RackPanel::designWidth * 2, RackPanel::designHeight * 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) RackPanel::designWidth / (double) RackPanel::designHeight);

    // Open a little smaller than the design size so it fits laptop screens
    setSize (RackPanel::designWidth * 85 / 100, RackPanel::designHeight * 85 / 100);

    lastTick = Time::getMillisecondCounterHiRes();
    startTimerHz (60);
}

void WarmDrumEditor::paint (Graphics& g)
{
    g.fillAll (Vintage::plateBottom);
}

void WarmDrumEditor::resized()
{
    panel.setTransform (AffineTransform::scale ((float) getWidth() / (float) RackPanel::designWidth));
}

void WarmDrumEditor::timerCallback()
{
    const double now = Time::getMillisecondCounterHiRes();
    const float dt = (float) ((now - lastTick) * 0.001);
    lastTick = now;
    panel.tick (dt);
}
