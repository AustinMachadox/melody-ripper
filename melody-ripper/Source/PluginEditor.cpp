#include "PluginEditor.h"
#include <cmath>

namespace
{
    constexpr float pi = juce::MathConstants<float>::pi;

    juce::Colour secondOf (juce::Colour c)
    {
        if (c.getSaturation() < 0.12f) return c.darker (0.55f);
        return c.withRotatedHue (0.10f).brighter (0.05f);
    }

    juce::Point<float> polar (juce::Point<float> c, float r, float a)
    {
        return { c.x + r * std::sin (a), c.y - r * std::cos (a) };
    }
}

const std::array<Theme, 9>& getThemes()
{
    static const std::array<Theme, 9> t = {{
        { "Ocean",  juce::Colour (0xff090d14), juce::Colour (0xff111a26), juce::Colour (0xff35c8ff) },
        { "Purple", juce::Colour (0xff0d0a16), juce::Colour (0xff1a1429), juce::Colour (0xffb57bff) },
        { "Pink",   juce::Colour (0xff140a10), juce::Colour (0xff261421), juce::Colour (0xffff5fb0) },
        { "Red",    juce::Colour (0xff140a0a), juce::Colour (0xff261414), juce::Colour (0xffff4a4a) },
        { "Orange", juce::Colour (0xff140e08), juce::Colour (0xff261c12), juce::Colour (0xffff9a3c) },
        { "Gold",   juce::Colour (0xff13110a), juce::Colour (0xff262113), juce::Colour (0xffffd23f) },
        { "Green",  juce::Colour (0xff08140d), juce::Colour (0xff12261a), juce::Colour (0xff3df08a) },
        { "Teal",   juce::Colour (0xff081314), juce::Colour (0xff122426), juce::Colour (0xff2ef2e0) },
        { "Mono",   juce::Colour (0xff0e0e0e), juce::Colour (0xff1c1c1c), juce::Colour (0xffe8e8e8) },
    }};
    return t;
}

// =========================================================== FuturisticLookAndFeel
FuturisticLookAndFeel::FuturisticLookAndFeel() { setTheme (getThemes()[0]); }

void FuturisticLookAndFeel::setTheme (const Theme& t)
{
    accent = t.accent; accent2 = secondOf (t.accent); panel = t.panel; bg = t.bg;

    setColour (juce::ComboBox::textColourId, juce::Colours::white);
    setColour (juce::ComboBox::backgroundColourId, panel.brighter (0.07f));
    setColour (juce::ComboBox::outlineColourId, accent.withAlpha (0.4f));
    setColour (juce::ComboBox::arrowColourId, accent);
    setColour (juce::PopupMenu::backgroundColourId, panel.darker (0.2f));
    setColour (juce::PopupMenu::textColourId, juce::Colours::white);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, accent);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::black);
    setColour (juce::Slider::textBoxTextColourId, juce::Colours::white);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::ScrollBar::thumbColourId, accent.withAlpha (0.55f));
    setColour (juce::ScrollBar::trackColourId, juce::Colours::transparentBlack);
}

juce::Label* FuturisticLookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = juce::LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
    l->setJustificationType (juce::Justification::centred);
    l->setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.92f));
    return l;
}

void FuturisticLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float pos,
                                              float startAngle, float endAngle, juce::Slider&)
{
    using juce::Colour;
    namespace Colours = juce::Colours;

    const auto b = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (2.0f);
    const float R = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);

    // glowing value ring
    const float ringR = R - 1.5f;
    {
        juce::Path track;
        track.addCentredArc (c.x, c.y, ringR, ringR, 0.0f, startAngle, endAngle, true);
        g.setColour (bg.brighter (0.22f));
        g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        if (pos > 0.003f)
        {
            juce::Path fill;
            fill.addCentredArc (c.x, c.y, ringR, ringR, 0.0f, startAngle, angle, true);
            g.setColour (accent.withAlpha (0.22f));
            g.strokePath (fill, juce::PathStrokeType (8.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setGradientFill (juce::ColourGradient (accent, c.x - ringR, c.y + ringR, accent2, c.x + ringR, c.y - ringR, false));
            g.strokePath (fill, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }

    // soft cast shadow on the panel
    const float kr = R - 7.0f;
    for (int i = 0; i < 6; ++i)
    {
        const float e = (float) i * 1.4f;
        g.setColour (Colours::black.withAlpha (0.10f));
        g.fillEllipse (c.x - kr - e + 1.0f, c.y - kr - e + 4.5f, (kr + e) * 2.0f, (kr + e) * 2.0f);
    }

    // skirt (flared base of the DM-1100): domed radial shading plus a bevelled rim
    g.setGradientFill (juce::ColourGradient (Colour (0xff55575d), c.x - kr * 0.5f, c.y - kr * 0.6f,
                                             Colour (0xff050506), c.x + kr * 0.6f, c.y + kr * 0.8f, true));
    g.fillEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f);
    {
        juce::Path hi, lo;
        hi.addCentredArc (c.x, c.y, kr - 0.8f, kr - 0.8f, 0.0f, -2.5f, 0.4f, true);
        lo.addCentredArc (c.x, c.y, kr - 0.8f, kr - 0.8f, 0.0f, 0.6f, 3.6f, true);
        g.setColour (Colours::white.withAlpha (0.34f));
        g.strokePath (hi, juce::PathStrokeType (1.6f));
        g.setColour (Colours::black.withAlpha (0.85f));
        g.strokePath (lo, juce::PathStrokeType (1.8f));
    }
    // concave groove between skirt and body
    g.setColour (Colours::black.withAlpha (0.75f));
    g.drawEllipse (c.x - kr * 0.86f, c.y - kr * 0.86f, kr * 1.72f, kr * 1.72f, 2.0f);
    g.setColour (Colours::white.withAlpha (0.10f));
    g.drawEllipse (c.x - kr * 0.86f + 1.2f, c.y - kr * 0.86f + 1.2f, kr * 1.72f - 2.4f, kr * 1.72f - 2.4f, 0.8f);

    // fluted black body (ridges rotate with the knob, light comes from the top left)
    const float fr = kr * 0.80f;
    g.setGradientFill (juce::ColourGradient (Colour (0xff2a2a2e), c.x - fr * 0.5f, c.y - fr * 0.6f,
                                             Colour (0xff070708), c.x + fr * 0.7f, c.y + fr * 0.8f, true));
    g.fillEllipse (c.x - fr, c.y - fr, fr * 2.0f, fr * 2.0f);

    const int flutes = 30;
    const float lightAngle = -0.785f;
    for (int i = 0; i < flutes; ++i)
    {
        const float a = angle + (float) i * 2.0f * pi / (float) flutes;
        const float lit = 0.5f + 0.5f * std::cos (a - lightAngle);
        const auto p0 = polar (c, fr * 0.78f, a);
        const auto p1 = polar (c, fr * 0.99f, a);
        g.setColour (Colour::greyLevel (0.06f + 0.46f * lit * lit));
        g.drawLine (p0.x, p0.y, p1.x, p1.y, 2.3f);
        const float a2 = a + 0.045f;                 // dark side of each ridge
        const auto q0 = polar (c, fr * 0.78f, a2);
        const auto q1 = polar (c, fr * 0.99f, a2);
        g.setColour (Colours::black.withAlpha (0.6f));
        g.drawLine (q0.x, q0.y, q1.x, q1.y, 1.0f);
    }
    // convex gloss over the body
    g.setGradientFill (juce::ColourGradient (Colours::white.withAlpha (0.20f), c.x - fr * 0.45f, c.y - fr * 0.55f,
                                             Colours::white.withAlpha (0.0f), c.x - fr * 0.45f + fr * 1.1f, c.y - fr * 0.55f + fr * 1.1f, true));
    g.fillEllipse (c.x - fr, c.y - fr, fr * 2.0f, fr * 2.0f);
    g.setGradientFill (juce::ColourGradient (Colours::black.withAlpha (0.0f), c.x, c.y,
                                             Colours::black.withAlpha (0.45f), c.x + fr * 0.8f, c.y + fr * 0.9f, true));
    g.fillEllipse (c.x - fr, c.y - fr, fr * 2.0f, fr * 2.0f);
    g.setColour (Colours::black.withAlpha (0.65f));
    g.drawEllipse (c.x - fr, c.y - fr, fr * 2.0f, fr * 2.0f, 1.2f);

    // spun-silver inlay, raised dome
    const float sr = kr * 0.54f;
    g.setColour (Colours::black.withAlpha (0.55f));            // shadow the cap casts on the body
    g.fillEllipse (c.x - sr + 1.2f, c.y - sr + 2.6f, sr * 2.0f, sr * 2.0f);

    g.setGradientFill (juce::ColourGradient (Colour (0xfffbfcfd), c.x - sr * 0.38f, c.y - sr * 0.45f,
                                             Colour (0xff5d6369), c.x - sr * 0.38f + sr * 1.5f, c.y - sr * 0.45f + sr * 1.6f, true));
    g.fillEllipse (c.x - sr, c.y - sr, sr * 2.0f, sr * 2.0f);

    for (float r = sr * 0.14f; r < sr; r += sr * 0.07f)
    {
        g.setColour (Colours::black.withAlpha (0.08f));
        g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 0.6f);
        g.setColour (Colours::white.withAlpha (0.09f));
        g.drawEllipse (c.x - r - 0.6f, c.y - r - 0.6f, r * 2.0f + 1.2f, r * 2.0f + 1.2f, 0.5f);
    }
    for (int wedge = 0; wedge < 2; ++wedge)
    {
        const float mid = (wedge == 0 ? -0.785f : 2.356f);
        for (int k = 0; k < 4; ++k)
        {
            juce::Path w;
            const float hw = 0.12f + 0.09f * (float) k;
            w.addPieSegment (c.x - sr, c.y - sr, sr * 2.0f, sr * 2.0f, mid - hw, mid + hw, 0.0f);
            g.setColour (Colours::white.withAlpha (0.05f));
            g.fillPath (w);
        }
    }
    // bevel: light top-left, dark bottom-right
    {
        juce::Path hi, lo;
        hi.addCentredArc (c.x, c.y, sr - 0.7f, sr - 0.7f, 0.0f, -2.6f, 0.3f, true);
        lo.addCentredArc (c.x, c.y, sr - 0.7f, sr - 0.7f, 0.0f, 0.5f, 3.5f, true);
        g.setColour (Colours::white.withAlpha (0.9f));
        g.strokePath (hi, juce::PathStrokeType (1.3f));
        g.setColour (Colours::black.withAlpha (0.65f));
        g.strokePath (lo, juce::PathStrokeType (1.5f));
    }
    // specular glint
    g.setGradientFill (juce::ColourGradient (Colours::white.withAlpha (0.85f), c.x - sr * 0.42f, c.y - sr * 0.5f,
                                             Colours::white.withAlpha (0.0f), c.x - sr * 0.42f + sr * 0.5f, c.y - sr * 0.5f + sr * 0.5f, true));
    g.fillEllipse (c.x - sr * 0.8f, c.y - sr * 0.9f, sr * 0.9f, sr * 0.8f);

    // white indicator line on the black body
    const auto i0 = polar (c, sr * 1.12f, angle);
    const auto i1 = polar (c, fr * 0.97f, angle);
    juce::Path line;
    line.startNewSubPath (i0);
    line.lineTo (i1);
    g.setColour (accent.withAlpha (0.35f));
    g.strokePath (line, juce::PathStrokeType (5.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (Colours::white);
    g.strokePath (line, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void FuturisticLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                              float, float, juce::Slider::SliderStyle, juce::Slider&)
{
    const float cy = (float) y + (float) height * 0.5f;
    const float x0 = (float) x + 8.0f, x1 = (float) x + (float) width - 8.0f;
    const juce::Rectangle<float> groove (x0, cy - 3.0f, x1 - x0, 6.0f);
    g.setColour (bg.darker (0.5f));
    g.fillRoundedRectangle (groove, 3.0f);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawRoundedRectangle (groove, 3.0f, 1.0f);

    const auto filled = groove.withRight (juce::jmax (x0 + 1.0f, sliderPos));
    g.setGradientFill (juce::ColourGradient (accent, filled.getX(), 0.0f, accent2, groove.getRight(), 0.0f, false));
    g.fillRoundedRectangle (filled, 3.0f);

    const float tr = 8.0f;
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillEllipse (sliderPos - tr + 1.0f, cy - tr + 2.5f, tr * 2.0f, tr * 2.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffbfcfd), sliderPos - tr * 0.4f, cy - tr * 0.5f,
                                             juce::Colour (0xff5d6369), sliderPos + tr * 0.8f, cy + tr * 0.9f, true));
    g.fillEllipse (sliderPos - tr, cy - tr, tr * 2.0f, tr * 2.0f);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawEllipse (sliderPos - tr, cy - tr, tr * 2.0f, tr * 2.0f, 1.0f);
}

void FuturisticLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    const auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (0.5f);
    g.setGradientFill (juce::ColourGradient (panel.brighter (0.16f), 0.0f, 0.0f, panel.brighter (0.03f), 0.0f, (float) h, false));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (accent.withAlpha (box.isEnabled() ? (box.hasKeyboardFocus (true) ? 0.9f : 0.42f) : 0.14f));
    g.drawRoundedRectangle (r, 6.0f, 1.0f);

    juce::Path chev;
    const float cx = (float) w - 15.0f, cy = (float) h * 0.5f;
    chev.startNewSubPath (cx - 4.0f, cy - 2.0f);
    chev.lineTo (cx, cy + 2.0f);
    chev.lineTo (cx + 4.0f, cy - 2.0f);
    g.setColour (accent.withAlpha (box.isEnabled() ? 1.0f : 0.3f));
    g.strokePath (chev, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

juce::Font FuturisticLookAndFeel::getComboBoxFont (juce::ComboBox&)
{
    return juce::Font (juce::FontOptions (13.0f));
}

void FuturisticLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (9, 1, box.getWidth() - 30, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
}

void FuturisticLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour&,
                                                  bool highlighted, bool down)
{
    const auto r = button.getLocalBounds().toFloat().reduced (0.5f);
    const bool primary = (bool) button.getProperties().getWithDefault ("primary", false);
    const bool on = button.getToggleState() || primary;

    if (on)
    {
        const float lift = down ? -0.12f : (highlighted ? 0.12f : 0.0f);
        g.setGradientFill (juce::ColourGradient (accent.brighter (0.25f + lift), r.getX(), r.getY(),
                                                 accent2.darker (0.1f - lift), r.getRight(), r.getBottom(), false));
    }
    else
        g.setColour (panel.brighter (down ? 0.22f : (highlighted ? 0.14f : 0.07f)));
    g.fillRoundedRectangle (r, 6.0f);
    if (on)
    {
        g.setColour (accent.withAlpha (0.25f));
        g.drawRoundedRectangle (r.expanded (1.5f), 7.5f, 2.0f);
    }
    g.setColour (accent.withAlpha (on ? 1.0f : (highlighted ? 0.85f : 0.42f)));
    g.drawRoundedRectangle (r, 6.0f, 1.0f);
}

juce::Font FuturisticLookAndFeel::getTextButtonFont (juce::TextButton&, int)
{
    return juce::Font (juce::FontOptions (12.5f, juce::Font::bold));
}

void FuturisticLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& button, bool, bool)
{
    g.setFont (getTextButtonFont (button, button.getHeight()));
    g.setColour ((button.getToggleState() || (bool) button.getProperties().getWithDefault ("primary", false)) ? bg.darker (0.6f) : juce::Colours::white.withAlpha (button.isEnabled() ? 0.95f : 0.4f));
    g.drawText (button.getButtonText(), button.getLocalBounds().reduced (2, 0), juce::Justification::centred);
}

// ====================================================================== ModeSwitch
ModeSwitch::ModeSwitch() { setRepaintsOnMouseActivity (true); }

void ModeSwitch::setColours (juce::Colour accentColour, juce::Colour panelColour)
{
    accent = accentColour;
    panel = panelColour;
    repaint();
}

void ModeSwitch::setIndex (int i, bool animate)
{
    i = juce::jlimit (0, 1, i);
    const bool changed = (i != index);
    index = i;
    if (animate) startTimerHz (60);
    else { pos = (float) index; stopTimer(); repaint(); }
    if (changed && onChange) onChange (index);
}

void ModeSwitch::mouseDown (const juce::MouseEvent& e)
{
    setIndex (e.position.x > (float) getWidth() * 0.5f ? 1 : 0, true);
}

void ModeSwitch::timerCallback()
{
    pos += ((float) index - pos) * 0.28f;
    if (std::abs ((float) index - pos) < 0.01f) { pos = (float) index; stopTimer(); }
    repaint();
}

void ModeSwitch::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    const float rad = r.getHeight() * 0.5f;

    g.setColour (panel.darker (0.5f));
    g.fillRoundedRectangle (r, rad);
    g.setColour (accent.withAlpha (0.38f));
    g.drawRoundedRectangle (r, rad, 1.0f);

    const float tw = r.getWidth() * 0.5f;
    const auto thumb = juce::Rectangle<float> (r.getX() + 3.0f + pos * tw, r.getY() + 3.0f, tw - 6.0f, r.getHeight() - 6.0f);

    g.setColour (accent.withAlpha (0.22f));
    g.fillRoundedRectangle (thumb.expanded (3.0f), rad);
    juce::ColourGradient grad (accent.brighter (0.3f), thumb.getX(), thumb.getY(), secondOf (accent).darker (0.1f), thumb.getRight(), thumb.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (thumb, rad - 3.0f);

    juce::Font f (juce::FontOptions (12.5f, juce::Font::bold));
    f.setExtraKerningFactor (0.14f);
    g.setFont (f);

    const juce::Colour dark = panel.darker (0.8f);
    const juce::Colour light = juce::Colours::white.withAlpha (0.7f);
    g.setColour (light.interpolatedWith (dark, 1.0f - pos));
    g.drawText ("MELODY", juce::Rectangle<float> (r.getX(), r.getY(), tw, r.getHeight()), juce::Justification::centred);
    g.setColour (light.interpolatedWith (dark, pos));
    g.drawText ("CHORDS", juce::Rectangle<float> (r.getX() + tw, r.getY(), tw, r.getHeight()), juce::Justification::centred);
}

// ===================================================================== SpinWheel (big SPIN button)
void SpinWheel::spin()
{
    if (spinning) return;
    spinning = true;
    startMs = juce::Time::getMillisecondCounter();
    startTimerHz (60);
}

void SpinWheel::timerCallback()
{
    const float t = juce::jmin (1.0f, (float) (juce::Time::getMillisecondCounter() - startMs) / 1100.0f);
    phase = t;
    repaint();
    if (t >= 1.0f)
    {
        spinning = false;
        stopTimer();
        repaint();
        if (onFinished) onFinished();
    }
}

static void drawDice (juce::Graphics& g, juce::Rectangle<float> r, int face, juce::Colour fill, juce::Colour pip)
{
    g.setColour (fill);
    g.fillRoundedRectangle (r, r.getWidth() * 0.22f);
    g.setColour (pip);
    const float w = r.getWidth(), px = r.getX(), py = r.getY(), pr = w * 0.085f;
    auto dot = [&] (float fx, float fy) { g.fillEllipse (px + w * fx - pr, py + w * fy - pr, pr * 2.0f, pr * 2.0f); };
    const float lo = 0.27f, mid = 0.5f, hi = 0.73f;
    if (face == 1 || face == 3 || face == 5) dot (mid, mid);
    if (face >= 2) { dot (lo, lo); dot (hi, hi); }
    if (face >= 4) { dot (hi, lo); dot (lo, hi); }
    if (face == 6) { dot (lo, mid); dot (hi, mid); }
}

void SpinWheel::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (3.0f);
    const float cr = 14.0f;
    if (spinning || hover)
    {
        g.setColour (c1.withAlpha (spinning ? 0.30f : 0.16f));
        g.fillRoundedRectangle (r.expanded (3.0f), cr + 3.0f);
    }
    // body
    g.setGradientFill (juce::ColourGradient (c1.brighter (0.15f), r.getX(), r.getY(), c2.darker (0.1f), r.getRight(), r.getBottom(), false));
    g.fillRoundedRectangle (r, cr);
    // gloss
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.28f), 0.0f, r.getY(), juce::Colours::white.withAlpha (0.0f), 0.0f, r.getCentreY(), false));
    g.fillRoundedRectangle (r.reduced (2.0f).withHeight (r.getHeight() * 0.5f), cr - 2.0f);
    // shimmer sweep
    {
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path clip; clip.addRoundedRectangle (r, cr);
        g.reduceClipRegion (clip);
        const float sweep = spinning ? phase * 2.4f : std::fmod ((float) (juce::Time::getMillisecondCounter() % 3200) / 3200.0f, 1.0f) * 0.0f;
        if (spinning)
        {
            const float x = r.getX() - r.getWidth() * 0.4f + sweep * r.getWidth() * 1.2f;
            g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.0f), x - 40.0f, 0.0f, juce::Colours::white.withAlpha (0.45f), x, 0.0f, false));
            g.fillRect (x - 40.0f, r.getY(), 40.0f, r.getHeight());
            g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.45f), x, 0.0f, juce::Colours::white.withAlpha (0.0f), x + 40.0f, 0.0f, false));
            g.fillRect (x, r.getY(), 40.0f, r.getHeight());
        }
    }
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.drawRoundedRectangle (r, cr, 1.2f);

    // two tumbling dice + label
    const float ds = juce::jmin (r.getHeight() - 16.0f, 34.0f);
    const float cy = r.getCentreY();
    int f1 = 5, f2 = 2;
    float wob = 0.0f;
    if (spinning)
    {
        const int tick = (int) (phase * 22.0f);
        f1 = 1 + (tick * 5) % 6; f2 = 1 + (tick * 3 + 2) % 6;
        wob = std::sin (phase * 40.0f) * 3.0f;
    }
    const juce::Colour dieFill = juce::Colours::white.withAlpha (0.95f), pip = c2.darker (0.7f);
    drawDice (g, { r.getX() + 16.0f, cy - ds * 0.5f + wob, ds, ds }, f1, dieFill, pip);
    drawDice (g, { r.getX() + 16.0f + ds * 0.85f, cy - ds * 0.5f - wob + 4.0f, ds * 0.8f, ds * 0.8f }, f2, dieFill, pip);

    g.setColour (juce::Colours::white);
    juce::Font f (juce::FontOptions (22.0f, juce::Font::bold));
    f.setExtraKerningFactor (0.25f);
    g.setFont (f);
    g.drawText (spinning ? "ROLLING..." : "SPIN", r.withTrimmedLeft (ds * 1.9f + 22.0f).toNearestInt(), juce::Justification::centred);
}

// ===================================================================== SegmentBar / PlayButton
void SegmentBar::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (juce::Colours::white.withAlpha (0.15f));
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f);
    if (labels.isEmpty()) return;
    const float w = r.getWidth() / (float) labels.size();
    for (int i = 0; i < labels.size(); ++i)
    {
        auto seg = juce::Rectangle<float> (r.getX() + w * (float) i, r.getY(), w, r.getHeight()).reduced (2.0f);
        const bool on = i == index;
        if (on)
        {
            g.setGradientFill (juce::ColourGradient (c1, seg.getX(), seg.getY(), c2, seg.getRight(), seg.getBottom(), false));
            g.fillRoundedRectangle (seg, seg.getHeight() * 0.5f);
        }
        g.setColour (on ? juce::Colours::white : juce::Colours::white.withAlpha (0.6f));
        g.setFont (juce::Font (juce::FontOptions (11.5f, juce::Font::bold)));
        g.drawText (labels[i], seg.toNearestInt(), juce::Justification::centred);
    }
}

void PlayButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const bool on = getToggleState();
    const float cr = r.getHeight() * 0.5f;
    if (on) { g.setColour (c1.withAlpha (0.28f)); g.fillRoundedRectangle (r.expanded (2.0f), cr + 2.0f); }
    g.setGradientFill (on ? juce::ColourGradient (juce::Colour (0xffff5a6a), r.getX(), r.getY(), juce::Colour (0xffc2223a), r.getRight(), r.getBottom(), false)
                          : juce::ColourGradient (c1, r.getX(), r.getY(), c2, r.getRight(), r.getBottom(), false));
    g.fillRoundedRectangle (r, cr);
    if (highlighted || down) { g.setColour (juce::Colours::white.withAlpha (down ? 0.18f : 0.10f)); g.fillRoundedRectangle (r, cr); }
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.25f), 0.0f, r.getY(), juce::Colours::white.withAlpha (0.0f), 0.0f, r.getCentreY(), false));
    g.fillRoundedRectangle (r.reduced (1.5f).withHeight (r.getHeight() * 0.5f), cr - 1.5f);

    const float ih = r.getHeight() * 0.42f;
    const float ix = r.getX() + 16.0f, iy = r.getCentreY() - ih * 0.5f;
    g.setColour (juce::Colours::white);
    if (on) g.fillRoundedRectangle (ix, iy, ih, ih, 2.5f);
    else { juce::Path tri; tri.addTriangle (ix, iy, ix, iy + ih, ix + ih * 0.95f, iy + ih * 0.5f); g.fillPath (tri); }
    g.setFont (juce::Font (juce::FontOptions (13.0f, juce::Font::bold)));
    g.drawText (on ? "STOP" : "PLAY HERE", r.withTrimmedLeft (ih + 24.0f).toNearestInt(), juce::Justification::centredLeft);
}

// ===================================================================== BrowserOverlay (Scales + Songbook)
namespace
{
    juce::String relMaskNames (int rel, int key)
    {
        const auto names = MelodyRipperProcessor::getNoteNames();
        juce::String s;
        for (int i = 0; i < 12; ++i)
            if (rel & (1 << i)) s << (s.isEmpty() ? "" : "  ") << names[(key + i) % 12];
        return s;
    }
}

BrowserOverlay::BrowserOverlay (MelodyRipperProcessor& p) : processor (p)
{
    setWantsKeyboardFocus (true);
    addAndMakeVisible (search);
    search.setTextToShowWhenEmpty ("Search...", juce::Colours::grey);
    search.setFont (juce::FontOptions (15.0f));
    search.addListener (this);
    addAndMakeVisible (doneBtn);
    doneBtn.getProperties().set ("primary", true);
    doneBtn.onClick = [this] { setVisible (false); if (onClose) onClose(); };
    setVisible (false);
}

void BrowserOverlay::setColours (juce::Colour a, juce::Colour b, juce::Colour pnl)
{
    accent = a; bg = b; panel = pnl;
    search.setColour (juce::TextEditor::backgroundColourId, juce::Colours::black.withAlpha (0.35f));
    search.setColour (juce::TextEditor::textColourId, juce::Colours::white);
    search.setColour (juce::TextEditor::outlineColourId, a.withAlpha (0.5f));
    search.setColour (juce::TextEditor::focusedOutlineColourId, a);
    repaint();
}

void BrowserOverlay::open (Kind k)
{
    kind = k;
    cats = k == Kind::Scales ? juce::StringArray ("Everything") : juce::StringArray();
    cats.addArray (k == Kind::Scales ? MelodyRipperProcessor::getScaleCategories() : MelodyRipperProcessor::getBookCategories());
    cat = 0; scroll = 0;
    search.clear();
    rebuild();
    setVisible (true);
    toFront (true);
    resized();
    grabKeyboardFocus();
    repaint();
}

int BrowserOverlay::readParam (const char* id) const
{
    if (auto* p = processor.apvts.getRawParameterValue (id)) return (int) std::lround (p->load());
    return 0;
}

void BrowserOverlay::setParam (const char* id, float v)
{
    if (auto* prm = processor.apvts.getParameter (id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 (v));
        prm->endChangeGesture();
    }
}

void BrowserOverlay::rebuild()
{
    shown.clear();
    const auto q = search.getText().trim();
    if (kind == Kind::Scales)
    {
        const int n = MelodyRipperProcessor::getScaleCount() - 1;   // the last one is "Custom"
        for (int i = 0; i < n; ++i)
        {
            if (cat > 0 && ! (MelodyRipperProcessor::getScaleCategoryMask (i) & (1 << (cat - 1)))) continue;
            if (q.isNotEmpty() && ! MelodyRipperProcessor::getScaleName (i).containsIgnoreCase (q)) continue;
            shown.push_back (i);
        }
    }
    else
    {
        for (int i = 0; i < MelodyRipperProcessor::getBookCount(); ++i)
        {
            const auto info = MelodyRipperProcessor::getBookInfo (i);
            if (cat > 0 && ! (info.cats & (1 << (cat - 1)))) continue;
            if (q.isNotEmpty() && ! (info.name.containsIgnoreCase (q) || info.sub.containsIgnoreCase (q))) continue;
            shown.push_back (i);
        }
    }
}

juce::Rectangle<int> BrowserOverlay::panelRect() const { return getLocalBounds().reduced (60, 30); }
juce::Rectangle<int> BrowserOverlay::catRect() const   { return panelRect().withTrimmedTop (70).withWidth (190).withTrimmedBottom (14).withTrimmedLeft (14); }
juce::Rectangle<int> BrowserOverlay::keysRect() const
{
    auto p = panelRect();
    return kind == Kind::Scales ? juce::Rectangle<int> (p.getX() + 220, p.getBottom() - 112, p.getWidth() - 236, 98) : juce::Rectangle<int>();
}
juce::Rectangle<int> BrowserOverlay::listRect() const
{
    auto p = panelRect();
    auto r = juce::Rectangle<int> (p.getX() + 220, p.getY() + 70, p.getWidth() - 236, p.getHeight() - 84);
    if (kind == Kind::Scales) r.removeFromBottom (122);
    return r;
}

void BrowserOverlay::resized()
{
    auto p = panelRect();
    search.setBounds (p.getRight() - 360, p.getY() + 16, 230, 30);
    doneBtn.setBounds (p.getRight() - 112, p.getY() + 16, 96, 30);
}

void BrowserOverlay::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.62f));
    auto p = panelRect().toFloat();
    g.setGradientFill (juce::ColourGradient (panel.brighter (0.1f), p.getX(), p.getY(), bg.darker (0.5f), p.getRight(), p.getBottom(), false));
    g.fillRoundedRectangle (p, 16.0f);
    g.setColour (accent.withAlpha (0.55f));
    g.drawRoundedRectangle (p, 16.0f, 1.5f);

    g.setColour (juce::Colours::white);
    g.setFont (juce::Font (juce::FontOptions (22.0f, juce::Font::bold)));
    g.drawText (kind == Kind::Scales ? "Every scale" : "Songbook", (int) p.getX() + 20, (int) p.getY() + 12, 300, 30, juce::Justification::centredLeft);
    g.setColour (juce::Colours::white.withAlpha (0.55f));
    g.setFont (juce::Font (juce::FontOptions (12.5f)));
    const int key = readParam ("key");
    const auto noteNames = MelodyRipperProcessor::getNoteNames();
    g.drawText (kind == Kind::Scales ? "Pick one, or build your own with the keys below"
                                     : juce::String ("Pick a progression. It plays in the key of ") + noteNames[key],
                (int) p.getX() + 20, (int) p.getY() + 40, 420, 20, juce::Justification::centredLeft);

    // categories
    auto cr = catRect();
    for (int i = 0; i < cats.size(); ++i)
    {
        auto row = juce::Rectangle<int> (cr.getX(), cr.getY() + i * 30, cr.getWidth(), 28);
        if (row.getBottom() > cr.getBottom()) break;
        if (i == cat)
        {
            g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.85f), (float) row.getX(), 0.0f, accent.withAlpha (0.25f), (float) row.getRight(), 0.0f, false));
            g.fillRoundedRectangle (row.toFloat(), 8.0f);
        }
        g.setColour (i == cat ? juce::Colours::white : juce::Colours::white.withAlpha (0.7f));
        g.setFont (juce::Font (juce::FontOptions (13.5f, i == cat ? juce::Font::bold : juce::Font::plain)));
        g.drawText (cats[i], row.reduced (10, 0), juce::Justification::centredLeft);
    }

    // list
    auto lr = listRect();
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (lr);
        if (kind == Kind::Scales)
        {
            const int cols = 3, cw = lr.getWidth() / cols, rh = 34;
            const int cur = readParam ("scale");
            for (int n = 0; n < (int) shown.size(); ++n)
            {
                const int cx = lr.getX() + (n % cols) * cw, cy = lr.getY() + (n / cols) * rh - scroll;
                if (cy + rh < lr.getY() || cy > lr.getBottom()) continue;
                auto cell = juce::Rectangle<int> (cx + 3, cy + 3, cw - 6, rh - 6);
                const bool sel = shown[(size_t) n] == cur;
                g.setColour (sel ? accent.withAlpha (0.85f) : juce::Colours::white.withAlpha (0.07f));
                g.fillRoundedRectangle (cell.toFloat(), 7.0f);
                g.setColour (sel ? juce::Colours::white : juce::Colours::white.withAlpha (0.82f));
                g.setFont (juce::Font (juce::FontOptions (13.5f, sel ? juce::Font::bold : juce::Font::plain)));
                g.drawText (MelodyRipperProcessor::getScaleName (shown[(size_t) n]), cell.reduced (10, 0), juce::Justification::centredLeft);
            }
        }
        else
        {
            const int rh = 60;
            for (int n = 0; n < (int) shown.size(); ++n)
            {
                const int cy = lr.getY() + n * rh - scroll;
                if (cy + rh < lr.getY() || cy > lr.getBottom()) continue;
                auto row = juce::Rectangle<int> (lr.getX() + 2, cy + 3, lr.getWidth() - 4, rh - 6);
                g.setColour (juce::Colours::white.withAlpha (0.06f));
                g.fillRoundedRectangle (row.toFloat(), 9.0f);
                const auto info = MelodyRipperProcessor::getBookInfo (shown[(size_t) n]);
                g.setColour (juce::Colours::white);
                g.setFont (juce::Font (juce::FontOptions (14.5f, juce::Font::bold)));
                g.drawText (info.name, row.getX() + 12, row.getY() + 6, 230, 20, juce::Justification::centredLeft);
                g.setColour (juce::Colours::white.withAlpha (0.5f));
                g.setFont (juce::Font (juce::FontOptions (11.5f)));
                g.drawText (info.sub, row.getX() + 12, row.getY() + 27, 230, 18, juce::Justification::centredLeft);
                const int shownChords = juce::jmin (8, (int) info.chords.size());
                const int cw2 = juce::jmin (58, (row.getWidth() - 262) / juce::jmax (1, shownChords));
                int x = row.getX() + 250;
                for (int c = 0; c < shownChords; ++c)
                {
                    auto cell = juce::Rectangle<int> (x, row.getY() + 9, cw2 - 4, row.getHeight() - 18);
                    g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.55f), (float) cell.getX(), (float) cell.getY(), accent.withAlpha (0.20f), (float) cell.getX(), (float) cell.getBottom(), false));
                    g.fillRoundedRectangle (cell.toFloat(), 6.0f);
                    g.setColour (juce::Colours::white);
                    g.setFont (juce::Font (juce::FontOptions (12.5f, juce::Font::bold)));
                    g.drawText (MelodyRipperProcessor::chordName ((key + info.chords[(size_t) c].first) % 12, info.chords[(size_t) c].second), cell, juce::Justification::centred);
                    x += cw2;
                }
            }
        }
    }
    if (shown.empty())
    {
        g.setColour (juce::Colours::white.withAlpha (0.5f));
        g.setFont (14.0f);
        g.drawText ("Nothing matches", lr, juce::Justification::centred);
    }

    // scale keys (build your own)
    if (kind == Kind::Scales)
    {
        auto kr = keysRect();
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.setFont (juce::Font (juce::FontOptions (12.0f)));
        const int rel = processor.scaleRel();
        const int idx = readParam ("scale");
        const auto label = (idx == MelodyRipperProcessor::getCustomScaleIndex() ? juce::String ("Custom: ") : MelodyRipperProcessor::getScaleName (idx) + ":  ") + relMaskNames (rel, key);
        g.drawText (label, kr.getX(), kr.getY() - 4, kr.getWidth(), 18, juce::Justification::centredLeft);
        g.drawText ("Click a key to switch a note on or off (makes a custom scale)", kr.getX(), kr.getBottom() - 16, kr.getWidth(), 16, juce::Justification::centredLeft);
        const int kw = kr.getWidth() / 12;
        for (int i = 0; i < 12; ++i)
        {
            auto k = juce::Rectangle<int> (kr.getX() + i * kw, kr.getY() + 18, kw - 4, 54);
            const bool on = (rel >> i) & 1;
            const int pc = (key + i) % 12;
            const bool black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
            g.setGradientFill (on ? juce::ColourGradient (accent, 0.0f, (float) k.getY(), accent.darker (0.5f), 0.0f, (float) k.getBottom(), false)
                                  : juce::ColourGradient (black ? juce::Colour (0xff1b1e24) : juce::Colour (0xff3a404b), 0.0f, (float) k.getY(),
                                                          black ? juce::Colour (0xff0a0b0e) : juce::Colour (0xff23272f), 0.0f, (float) k.getBottom(), false));
            g.fillRoundedRectangle (k.toFloat(), 6.0f);
            g.setColour (juce::Colours::white.withAlpha (on ? 1.0f : 0.5f));
            g.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
            g.drawText (noteNames[pc], k.withTrimmedTop (30), juce::Justification::centred);
        }
    }
}

void BrowserOverlay::mouseDown (const juce::MouseEvent& e)
{
    const auto pt = e.getPosition();
    if (! panelRect().contains (pt)) { setVisible (false); if (onClose) onClose(); return; }

    auto cr = catRect();
    if (cr.contains (pt))
    {
        const int i = (pt.y - cr.getY()) / 30;
        if (i >= 0 && i < cats.size()) { cat = i; scroll = 0; rebuild(); repaint(); }
        return;
    }
    auto lr = listRect();
    if (lr.contains (pt))
    {
        if (kind == Kind::Scales)
        {
            const int cols = 3, cw = lr.getWidth() / cols, rh = 34;
            const int n = ((pt.y - lr.getY() + scroll) / rh) * cols + (pt.x - lr.getX()) / cw;
            if (n >= 0 && n < (int) shown.size()) { setParam ("scale", (float) shown[(size_t) n]); repaint(); }
        }
        else
        {
            const int n = (pt.y - lr.getY() + scroll) / 60;
            if (n >= 0 && n < (int) shown.size())
            {
                processor.loadBookProgression (shown[(size_t) n]);
                setVisible (false);
                if (onClose) onClose();
            }
        }
        return;
    }
    if (kind == Kind::Scales)
    {
        auto kr = keysRect();
        const int kw = kr.getWidth() / 12;
        if (pt.y >= kr.getY() + 18 && pt.y <= kr.getY() + 72 && kr.contains (pt))
        {
            const int i = (pt.x - kr.getX()) / kw;
            if (i >= 1 && i < 12)
            {
                const int rel = processor.scaleRel() ^ (1 << i);
                setParam ("scalemask", (float) (rel & 0xfff));
                setParam ("scale", (float) MelodyRipperProcessor::getCustomScaleIndex());
                repaint();
            }
        }
    }
}

void BrowserOverlay::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    auto lr = listRect();
    const int rh = kind == Kind::Scales ? 34 : 60, cols = kind == Kind::Scales ? 3 : 1;
    const int rows = ((int) shown.size() + cols - 1) / cols;
    const int maxScroll = juce::jmax (0, rows * rh - lr.getHeight());
    scroll = juce::jlimit (0, maxScroll, scroll - (int) (w.deltaY * 220.0f));
    repaint();
}

bool BrowserOverlay::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey) { setVisible (false); if (onClose) onClose(); return true; }
    return false;
}


// ====================================================================== PianoRoll
namespace
{
    constexpr int kLoPitch = 24;
    constexpr int kHiPitch = 108;
    constexpr int kRows = kHiPitch - kLoPitch + 1;

    bool isBlackKey (int p) { const int n = ((p % 12) + 12) % 12; return n == 1 || n == 3 || n == 6 || n == 8 || n == 10; }
    double snapBeat (double b) { return std::round (b * 4.0) / 4.0; }
}

PianoRoll::PianoRoll (MelodyRipperProcessor& p, Target t) : proc (p), target (t)
{
    for (auto* b : { &hMinus, &hPlus, &vMinus, &vPlus, &fitBtn })
        addAndMakeVisible (*b);

    hMinus.onClick = [this] { zoomXBy (1.0 / 1.4, (float) gridArea.getCentreX()); };
    hPlus.onClick  = [this] { zoomXBy (1.4, (float) gridArea.getCentreX()); };
    vMinus.onClick = [this] { zoomYBy (1.0f / 1.3f, (float) gridArea.getCentreY()); };
    vPlus.onClick  = [this] { zoomYBy (1.3f, (float) gridArea.getCentreY()); };
    fitBtn.onClick = [this] { fitView(); };

    hBar.addListener (this);
    vBar.addListener (this);
    hBar.setAutoHide (false);
    vBar.setAutoHide (false);
    addAndMakeVisible (hBar);
    addAndMakeVisible (vBar);
}

void PianoRoll::setColours (juce::Colour a, juce::Colour b) { accent = a; accent2 = secondOf (a); bg = b; repaint(); }

void PianoRoll::setPlayhead (bool isRunning, double beats)
{
    if (isRunning != playing || (isRunning && std::abs (beats - playBeats) > 1.0e-4))
    {
        playing = isRunning;
        playBeats = beats;
        repaint (gridArea.getX(), gridArea.getY(), gridArea.getWidth(), gridArea.getHeight());
    }
}

void PianoRoll::refresh()
{
    const int newMask = proc.getScalePitchClassMask();
    const int v = proc.getVersion();
    bool changed = (newMask != scaleMask);
    scaleMask = newMask;

    if (v != seenVersion)
    {
        proc.getSnapshot (snap);
        seenVersion = v;
        if (needsCentre && ! editNotes().empty() && gridArea.getHeight() > 0)
            centreOnNotes();
        applyZoom();
        clampScroll();
        updateScrollBars();
        changed = true;
    }
    if (changed) repaint();
}

void PianoRoll::resized()
{
    auto r = getLocalBounds();
    toolbarArea = r.removeFromTop (toolbarH);
    dragChip = juce::Rectangle<int> (getWidth() - 134, 4, 124, 18);
    auto rulerRow = r.removeFromTop (rulerH);
    rulerArea = juce::Rectangle<int> (keyW, rulerRow.getY(), juce::jmax (0, r.getWidth() - keyW - barSize), rulerH);
    gridArea = juce::Rectangle<int> (keyW, r.getY(), juce::jmax (0, r.getWidth() - keyW - barSize),
                                     juce::jmax (0, r.getHeight() - barSize));

    vBar.setBounds (gridArea.getRight(), gridArea.getY(), barSize, gridArea.getHeight());
    hBar.setBounds (gridArea.getX(), gridArea.getBottom(), gridArea.getWidth(), barSize);

    int x = keyW + 44;
    const int by = (toolbarH - 20) / 2;
    hMinus.setBounds (x, by, 24, 20); x += 26;
    hPlus.setBounds  (x, by, 24, 20); x += 26 + 52;
    vMinus.setBounds (x, by, 24, 20); x += 26;
    vPlus.setBounds  (x, by, 24, 20); x += 26 + 12;
    fitBtn.setBounds (x, by, 40, 20);

    applyZoom();
    if (needsCentre && ! editNotes().empty() && gridArea.getHeight() > 0) centreOnNotes();
    clampScroll();
    updateScrollBars();
}

void PianoRoll::applyZoom()
{
    const double total = juce::jmax (1.0, snap.bars * 4.0);
    if (gridArea.getWidth() > 0)
        pxPerBeat = (gridArea.getWidth() / total) * zoomX;
    if (gridArea.getHeight() > 0)
        rowH = juce::jlimit (juce::jmax (5.0f, (float) gridArea.getHeight() / (float) kRows), 32.0f, rowH);
}

void PianoRoll::clampScroll()
{
    const double total = juce::jmax (1.0, snap.bars * 4.0);
    scrollX = juce::jlimit (0.0, juce::jmax (0.0, total * pxPerBeat - gridArea.getWidth()), scrollX);
    scrollY = juce::jlimit (0.0, juce::jmax (0.0, (double) (kRows * rowH) - gridArea.getHeight()), scrollY);
}

void PianoRoll::updateScrollBars()
{
    const double total = juce::jmax (1.0, snap.bars * 4.0);
    hBar.setRangeLimits (0.0, total * pxPerBeat);
    hBar.setCurrentRange (scrollX, (double) gridArea.getWidth(), juce::dontSendNotification);
    vBar.setRangeLimits (0.0, (double) (kRows * rowH));
    vBar.setCurrentRange (scrollY, (double) gridArea.getHeight(), juce::dontSendNotification);
}

void PianoRoll::scrollBarMoved (juce::ScrollBar* bar, double newStart)
{
    if (bar == &hBar) scrollX = newStart; else scrollY = newStart;
    clampScroll();
    repaint();
}

void PianoRoll::zoomXBy (double factor, float anchorX)
{
    const double beat = xToBeat (anchorX);
    zoomX = juce::jlimit (1.0, 16.0, zoomX * factor);
    applyZoom();
    scrollX = beat * pxPerBeat - (anchorX - gridArea.getX());
    clampScroll();
    updateScrollBars();
    repaint();
}

void PianoRoll::zoomYBy (float factor, float anchorY)
{
    const double pitch = kHiPitch - (anchorY - gridArea.getY() + scrollY) / rowH;
    rowH = juce::jlimit (5.0f, 32.0f, rowH * factor);
    applyZoom();
    scrollY = (kHiPitch - pitch) * rowH - (anchorY - gridArea.getY());
    clampScroll();
    updateScrollBars();
    repaint();
}

void PianoRoll::centreOnNotes()
{
    int lo = 127, hi = 0;
    for (const auto& n : editNotes()) { lo = juce::jmin (lo, n.pitch); hi = juce::jmax (hi, n.pitch); }
    if (hi < lo) return;
    const double mid = 0.5 * (lo + hi);
    scrollY = (kHiPitch - mid) * rowH - gridArea.getHeight() * 0.5;
    needsCentre = false;
}

void PianoRoll::fitView()
{
    int lo = 127, hi = 0;
    for (const auto& n : editNotes()) { lo = juce::jmin (lo, n.pitch); hi = juce::jmax (hi, n.pitch); }
    if (hi < lo) { lo = 55; hi = 79; }
    const int span = (hi - lo) + 5;
    zoomX = 1.0;
    scrollX = 0.0;
    rowH = juce::jlimit (5.0f, 32.0f, (float) gridArea.getHeight() / (float) span);
    applyZoom();
    scrollY = (kHiPitch - (hi + 2)) * rowH;
    clampScroll();
    updateScrollBars();
    repaint();
}

double PianoRoll::xToBeat (float x) const { return (x - gridArea.getX() + scrollX) / pxPerBeat; }
float PianoRoll::beatToX (double beat) const { return (float) (gridArea.getX() + beat * pxPerBeat - scrollX); }
int PianoRoll::yToPitch (float y) const { return kHiPitch - (int) std::floor ((y - gridArea.getY() + scrollY) / rowH); }
float PianoRoll::pitchToY (int pitch) const { return (float) (gridArea.getY() + (kHiPitch - pitch) * rowH - scrollY); }

int PianoRoll::hitTest (juce::Point<float> p) const
{
    const auto& notes = target == Target::Melody ? snap.melody : snap.chords;
    for (int i = (int) notes.size() - 1; i >= 0; --i)
    {
        const auto& n = notes[(size_t) i];
        const juce::Rectangle<float> r (beatToX (n.start), pitchToY (n.pitch),
                                        juce::jmax (4.0f, (float) (n.length * pxPerBeat)), rowH);
        if (r.contains (p)) return i;
    }
    return -1;
}

void PianoRoll::push()
{
    if (target == Target::Melody) proc.setMelody (snap.melody);
    else                          proc.setChordNotes (snap.chords);
    seenVersion = proc.getVersion();
}

void PianoRoll::paint (juce::Graphics& g)
{
    g.fillAll (bg.brighter (0.03f));

    // toolbar
    g.setGradientFill (juce::ColourGradient (bg.brighter (0.14f), 0.0f, 0.0f, bg.brighter (0.05f), 0.0f, (float) toolbarH, false));
    g.fillRect (toolbarArea);
    g.setFont (juce::Font (juce::FontOptions (11.5f, juce::Font::bold)));
    g.setColour (juce::Colours::white.withAlpha (0.55f));
    g.drawText ("TIME", keyW + 4, 0, 38, toolbarH, juce::Justification::centredLeft);
    g.drawText ("PITCH", vMinus.getX() - 44, 0, 42, toolbarH, juce::Justification::centredLeft);
    g.setColour (accent.withAlpha (0.9f));
    g.drawText (target == Target::Melody ? "MELODY NOTES" : "CHORD NOTES", getWidth() - 310, 0, 170, toolbarH,
                juce::Justification::centredRight);
    if (makeFile)
    {
        const auto cr = dragChip.toFloat();
        g.setGradientFill (juce::ColourGradient (accent.brighter (0.2f), cr.getX(), cr.getY(), accent2, cr.getRight(), cr.getBottom(), false));
        g.fillRoundedRectangle (cr, 5.0f);
        g.setColour (bg.darker (0.8f));
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 2; ++j)
                g.fillEllipse (cr.getX() + 7.0f + (float) i * 4.5f, cr.getY() + 5.5f + (float) j * 4.5f, 2.4f, 2.4f);
        g.setFont (juce::Font (juce::FontOptions (11.5f, juce::Font::bold)));
        g.drawText ("DRAG MIDI OUT", cr.withTrimmedLeft (26.0f), juce::Justification::centredLeft);
    }

    // grid
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (gridArea);

        const int topP = juce::jmin (kHiPitch, yToPitch ((float) gridArea.getY()));
        const int botP = juce::jmax (kLoPitch, yToPitch ((float) gridArea.getBottom()));

        for (int p = topP; p >= botP; --p)
        {
            const float y = pitchToY (p);
            const int pc = ((p % 12) + 12) % 12;
            const bool inScale = (scaleMask >> pc) & 1;
            g.setColour (isBlackKey (p) ? bg.darker (0.25f) : bg.brighter (0.06f));
            g.fillRect ((float) gridArea.getX(), y, (float) gridArea.getWidth(), rowH);
            if (inScale)
            {
                g.setColour (accent.withAlpha (0.07f));
                g.fillRect ((float) gridArea.getX(), y, (float) gridArea.getWidth(), rowH);
            }
            g.setColour (juce::Colours::white.withAlpha (pc == 0 ? 0.16f : 0.04f));
            g.drawHorizontalLine ((int) y, (float) gridArea.getX(), (float) gridArea.getRight());
        }

        const double total = juce::jmax (1.0, snap.bars * 4.0);
        const bool fine = pxPerBeat > 70.0;
        for (double b = 0.0; b <= total + 1.0e-6; b += 0.25)
        {
            const bool isBar = std::fmod (b, 4.0) < 1.0e-6;
            const bool isBeat = std::fmod (b, 1.0) < 1.0e-6;
            if (! isBeat && ! fine) continue;
            const float x = beatToX (b);
            if (x < gridArea.getX() - 1 || x > gridArea.getRight() + 1) continue;
            g.setColour (juce::Colours::white.withAlpha (isBar ? 0.28f : (isBeat ? 0.10f : 0.045f)));
            g.drawVerticalLine ((int) x, (float) gridArea.getY(), (float) gridArea.getBottom());
        }

        auto drawNotes = [&] (const std::vector<Note>& notes, bool ghost)
        {
            for (size_t i = 0; i < notes.size(); ++i)
            {
                const auto& n = notes[i];
                const juce::Rectangle<float> r (beatToX (n.start) + 0.5f, pitchToY (n.pitch) + 1.0f,
                                                juce::jmax (3.0f, (float) (n.length * pxPerBeat) - 1.0f), rowH - 2.0f);
                if (! r.intersects (gridArea.toFloat())) continue;
                if (ghost)
                {
                    g.setColour (juce::Colours::white.withAlpha (0.14f));
                    g.fillRoundedRectangle (r, 2.0f);
                    continue;
                }
                const bool hot = ((int) i == hoverIdx) || ((int) i == dragIdx);
                const float vel = 0.55f + 0.45f * (float) n.velocity / 127.0f;
                g.setColour (accent.withAlpha (0.20f));
                g.fillRoundedRectangle (r.expanded (2.0f), 4.0f);
                const auto top = hot ? accent.brighter (0.5f) : accent.brighter (0.15f);
                const auto bot = hot ? accent2.brighter (0.2f) : accent2.darker (0.15f);
                g.setGradientFill (juce::ColourGradient (top.withMultipliedAlpha (vel), r.getX(), r.getY(),
                                                         bot.withMultipliedAlpha (vel), r.getRight(), r.getBottom(), false));
                g.fillRoundedRectangle (r, 2.5f);
                g.setColour (juce::Colours::white.withAlpha (0.28f));
                g.drawHorizontalLine ((int) r.getY() + 1, r.getX() + 2.0f, r.getRight() - 2.0f);
                g.setColour (juce::Colours::black.withAlpha (0.35f));
                g.drawRoundedRectangle (r, 2.5f, 1.0f);
            }
        };
        if (flashBar >= 0 && flashAlpha > 0.0f)
        {
            g.setColour (accent.withAlpha (0.22f * flashAlpha));
            g.fillRect (beatToX (flashBar * 4.0), (float) gridArea.getY(), (float) (4.0 * pxPerBeat), (float) gridArea.getHeight());
        }
        drawNotes (ghostNotes(), true);
        drawNotes (editNotes(), false);

        if (playing)
        {
            const double loopLen = juce::jmax (1.0, snap.bars * 4.0);
            const float x = beatToX (std::fmod (playBeats, loopLen));
            g.setColour (accent.withAlpha (0.18f));
            g.fillRect (x - 3.0f, (float) gridArea.getY(), 6.0f, (float) gridArea.getHeight());
            g.setColour (juce::Colours::white.withAlpha (0.9f));
            g.drawVerticalLine ((int) x, (float) gridArea.getY(), (float) gridArea.getBottom());
        }
    }

    // keys
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (keyW > 0 ? juce::Rectangle<int> (0, gridArea.getY(), keyW, gridArea.getHeight())
                                     : juce::Rectangle<int>());
        const int topP = juce::jmin (kHiPitch, yToPitch ((float) gridArea.getY()));
        const int botP = juce::jmax (kLoPitch, yToPitch ((float) gridArea.getBottom()));
        for (int p = topP; p >= botP; --p)
        {
            const float y = pitchToY (p);
            const bool black = isBlackKey (p);
            g.setColour (black ? juce::Colour (0xff161616) : juce::Colour (0xffdadde2));
            g.fillRect (0.0f, y, (float) keyW - 1.0f, rowH);
            g.setColour (juce::Colours::black.withAlpha (0.35f));
            g.drawHorizontalLine ((int) y, 0.0f, (float) keyW);
            if (p % 12 == 0)
            {
                g.setColour (juce::Colours::black.withAlpha (0.75f));
                g.setFont (juce::Font (juce::FontOptions (juce::jmin (11.0f, rowH + 1.0f), juce::Font::bold)));
                g.drawText ("C" + juce::String (p / 12), 2, (int) y, keyW - 6, (int) rowH, juce::Justification::centredRight);
            }
        }
    }

    // ruler with bar numbers and chord names
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (juce::Rectangle<int> (keyW, rulerArea.getY(), rulerArea.getWidth(), rulerH));
        g.setGradientFill (juce::ColourGradient (bg.brighter (0.16f), 0.0f, (float) rulerArea.getY(),
                                                 bg.brighter (0.07f), 0.0f, (float) rulerArea.getBottom(), false));
        g.fillRect (rulerArea);

        const double total = juce::jmax (1.0, snap.bars * 4.0);
        g.setFont (juce::Font (juce::FontOptions (11.0f)));
        for (int b = 0; b * 4.0 < total; ++b)
        {
            const float x = beatToX (b * 4.0);
            g.setColour (juce::Colours::white.withAlpha (0.25f));
            g.drawVerticalLine ((int) x, (float) rulerArea.getY(), (float) rulerArea.getBottom());
            g.setColour (juce::Colours::white.withAlpha (0.5f));
            g.drawText (juce::String (b + 1), (int) x + 3, rulerArea.getY(), 30, 11, juce::Justification::centredLeft);
        }

        if (! snap.activeSlots.empty())
        {
            const double span = juce::jmax (1, snap.activeBarsPerChord) * 4.0;
            g.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
            g.setColour (accent);
            int i = 0;
            for (double b = 0.0; b < total - 1.0e-6; b += span, ++i)
            {
                const auto& s = snap.activeSlots[(size_t) i % snap.activeSlots.size()];
                g.drawText (MelodyRipperProcessor::chordName (s.root, s.type),
                            (int) beatToX (b) + 3, rulerArea.getY() + 11, (int) (span * pxPerBeat) - 6, 12,
                            juce::Justification::centredLeft);
            }
        }
    }

    // per-bar "re-roll this bar" buttons (melody roll)
    if (target == Target::Melody && onBarRegen)
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (juce::Rectangle<int> (keyW, rulerArea.getY(), rulerArea.getWidth(), rulerH));
        for (int b = 0; b < snap.bars; ++b)
        {
            const auto r = barButtonRect (b);
            if (r.isEmpty() || r.getRight() < keyW || r.getX() > getWidth()) continue;
            const bool hot = (b == hoverBar);
            g.setGradientFill (juce::ColourGradient ((hot ? accent.brighter (0.4f) : accent).withAlpha (hot ? 1.0f : 0.85f), r.getX(), r.getY(),
                                                     (hot ? accent2.brighter (0.3f) : accent2).withAlpha (hot ? 1.0f : 0.85f), r.getRight(), r.getBottom(), false));
            g.fillRoundedRectangle (r, 4.0f);

            const auto c = r.getCentre();
            juce::Path arrow;
            arrow.addCentredArc (c.x, c.y, 4.2f, 4.2f, 0.0f, 0.7f, 5.6f, true);
            g.setColour (bg.darker (0.8f));
            g.strokePath (arrow, juce::PathStrokeType (1.6f));
            juce::Path head;
            head.addTriangle (c.x + 4.6f, c.y - 4.6f, c.x + 4.8f, c.y + 0.2f, c.x + 0.4f, c.y - 1.4f);
            g.fillPath (head);
        }
    }

    g.setColour (accent.withAlpha (0.25f));
    g.drawRect (getLocalBounds().toFloat(), 1.0f);
}

juce::Rectangle<float> PianoRoll::barButtonRect (int bar) const
{
    const float x0 = beatToX (bar * 4.0), x1 = beatToX (bar * 4.0 + 4.0);
    if (x1 - x0 < 56.0f) return {};
    return { x1 - 26.0f, (float) rulerArea.getY() + 2.0f, 22.0f, 14.0f };
}

int PianoRoll::barButtonAt (juce::Point<float> p) const
{
    if (target != Target::Melody || ! onBarRegen || ! rulerArea.toFloat().contains (p)) return -1;
    for (int b = 0; b < snap.bars; ++b)
        if (barButtonRect (b).contains (p)) return b;
    return -1;
}

void PianoRoll::timerCallback()
{
    flashAlpha -= 0.07f;
    if (flashAlpha <= 0.0f) { flashAlpha = 0.0f; flashBar = -1; stopTimer(); }
    repaint (gridArea);
}

void PianoRoll::mouseDown (const juce::MouseEvent& e)
{
    mode = Mode::None;
    dragIdx = -1;

    if (makeFile && dragChip.contains (e.getPosition())) { chipDown = true; chipStarted = false; return; }

    const int rb = barButtonAt (e.position);
    if (rb >= 0)
    {
        flashBar = rb;
        flashAlpha = 1.0f;
        startTimerHz (30);
        onBarRegen (rb);
        seenVersion = -1;
        repaint();
        return;
    }
    if (! gridArea.contains (e.getPosition())) return;

    const auto pos = e.position;
    const int hit = hitTest (pos);
    auto& notes = editNotes();

    if (e.mods.isPopupMenu())
    {
        if (hit >= 0) { notes.erase (notes.begin() + hit); hoverIdx = -1; push(); repaint(); }
        return;
    }

    if (hit >= 0)
    {
        const auto& n = notes[(size_t) hit];
        dragIdx = hit;
        grabOffset = xToBeat (pos.x) - n.start;
        lastLength = n.length;
        const float rightX = beatToX (n.start + n.length);
        mode = (pos.x > rightX - 7.0f && n.length * pxPerBeat > 14.0) ? Mode::Resize : Mode::Move;
    }
    else
    {
        const double total = juce::jmax (1.0, snap.bars * 4.0);
        Note n;
        n.pitch = juce::jlimit (kLoPitch, kHiPitch, yToPitch (pos.y));
        n.length = lastLength;
        n.start = juce::jlimit (0.0, juce::jmax (0.0, total - n.length), snapBeat (xToBeat (pos.x)));
        n.velocity = 100;
        notes.push_back (n);
        dragIdx = (int) notes.size() - 1;
        grabOffset = 0.0;
        mode = Mode::Move;
        push();
    }
    repaint();
}

void PianoRoll::mouseDrag (const juce::MouseEvent& e)
{
    if (chipDown)
    {
        if (! chipStarted && e.getDistanceFromDragStart() > 4 && makeFile)
        {
            const auto f = makeFile();
            if (f.existsAsFile())
            {
                chipStarted = true;
                juce::DragAndDropContainer::performExternalDragDropOfFiles (juce::StringArray (f.getFullPathName()), false, this);
            }
        }
        return;
    }
    auto& notes = editNotes();
    if (mode == Mode::None || dragIdx < 0 || dragIdx >= (int) notes.size()) return;

    auto& n = notes[(size_t) dragIdx];
    const double total = juce::jmax (1.0, snap.bars * 4.0);

    if (mode == Mode::Move)
    {
        n.start = juce::jlimit (0.0, juce::jmax (0.0, total - n.length), snapBeat (xToBeat (e.position.x) - grabOffset));
        n.pitch = juce::jlimit (kLoPitch, kHiPitch, yToPitch (e.position.y));
    }
    else
    {
        const double end = juce::jlimit (n.start + 0.25, total, snapBeat (xToBeat (e.position.x)));
        n.length = end - n.start;
        lastLength = n.length;
    }
    push();
    repaint();
}

void PianoRoll::mouseUp (const juce::MouseEvent&)
{
    if (chipDown) { chipDown = false; chipStarted = false; return; }
    mode = Mode::None;
    dragIdx = -1;
    seenVersion = -1;   // reload the (sorted) notes from the processor on the next tick
    repaint();
}

void PianoRoll::mouseMove (const juce::MouseEvent& e)
{
    if (makeFile && dragChip.contains (e.getPosition())) { setMouseCursor (juce::MouseCursor::DraggingHandCursor); return; }
    const int hb = barButtonAt (e.position);
    if (hb != hoverBar) { hoverBar = hb; repaint (rulerArea); }
    if (hb >= 0) { setMouseCursor (juce::MouseCursor::PointingHandCursor); return; }

    int idx = -1;
    if (gridArea.contains (e.getPosition()))
    {
        idx = hitTest (e.position);
        if (idx >= 0)
        {
            const auto& n = editNotes()[(size_t) idx];
            const bool edge = e.position.x > beatToX (n.start + n.length) - 7.0f && n.length * pxPerBeat > 14.0;
            setMouseCursor (edge ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::DraggingHandCursor);
        }
        else setMouseCursor (juce::MouseCursor::NormalCursor);
    }
    if (idx != hoverIdx) { hoverIdx = idx; repaint(); }
}

void PianoRoll::mouseExit (const juce::MouseEvent&)
{
    if (hoverBar != -1) { hoverBar = -1; repaint (rulerArea); }
    if (hoverIdx != -1) { hoverIdx = -1; repaint(); }
}

void PianoRoll::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! gridArea.contains (e.getPosition())) return;
    const int hit = hitTest (e.position);
    if (hit >= 0)
    {
        editNotes().erase (editNotes().begin() + hit);
        hoverIdx = -1;
        dragIdx = -1;
        mode = Mode::None;
        push();
        seenVersion = -1;
        repaint();
    }
}

void PianoRoll::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const bool zoomMod = e.mods.isCtrlDown() || e.mods.isCommandDown();
    if (zoomMod)
    {
        const float f = std::exp (w.deltaY * 0.8f);
        if (e.mods.isShiftDown()) zoomYBy (f, e.position.y);
        else                      zoomXBy ((double) f, e.position.x);
        return;
    }
    if (e.mods.isShiftDown())
    {
        const float d = std::abs (w.deltaX) > std::abs (w.deltaY) ? w.deltaX : w.deltaY;
        scrollX -= d * 400.0;
    }
    else
    {
        scrollY -= w.deltaY * 400.0;
        scrollX -= w.deltaX * 400.0;
    }
    clampScroll();
    updateScrollBars();
    repaint();
}

// ================================================================== MidiDragHandle
void MidiDragHandle::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (panel.brighter (0.06f));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (accent.withAlpha (0.55f));
    const float dashes[] = { 4.0f, 3.0f };
    juce::Path p;
    p.addRoundedRectangle (r, 6.0f);
    juce::Path dashed;
    juce::PathStrokeType (1.0f).createDashedStroke (dashed, p, dashes, 2);
    g.fillPath (dashed);
    g.setColour (juce::Colours::white.withAlpha (0.9f));
    g.setFont (juce::Font (juce::FontOptions (12.5f, juce::Font::bold)));
    g.drawText (text, getLocalBounds(), juce::Justification::centred);
}

void MidiDragHandle::mouseDrag (const juce::MouseEvent& e)
{
    if (started || e.getDistanceFromDragStart() < 6 || ! makeFile) return;
    const auto f = makeFile();
    if (f.existsAsFile())
    {
        started = true;
        juce::DragAndDropContainer::performExternalDragDropOfFiles (juce::StringArray (f.getFullPathName()), false, this);
    }
}

// ============================================================== MelodyRipperEditor
namespace
{
    constexpr int kW = 960, kH = 690;

    float paramValue (MelodyRipperProcessor& p, const char* id)
    {
        if (auto* v = p.apvts.getRawParameterValue (id)) return v->load();
        return 0.0f;
    }
}

MelodyRipperEditor::MelodyRipperEditor (MelodyRipperProcessor& p)
    : juce::AudioProcessorEditor (&p), processor (p),
      rollMelody (p, PianoRoll::Target::Melody), rollChords (p, PianoRoll::Target::Chords)
{
    setLookAndFeel (&laf);
    setSize (kW, kH);

    // ---- header
    addAndMakeVisible (modeSwitch);
    modeSwitch.onChange = [this] (int i) { setTab (i == 1); };

    addAndMakeVisible (playBtn);
    playBtn.setToggleState (processor.previewOn.load(), juce::dontSendNotification);
    playBtn.onClick = [this] { processor.previewOn = playBtn.getToggleState(); };

    setupCombo (themeBox, "theme", "");
    setupCombo (genreBox, "genre", "GENRE");
    setupCombo (keyBox, "key", "KEY");
    setupCombo (scaleBox, "scale", "");
    scaleBox.setVisible (false);
    addAndMakeVisible (scaleBtn);
    scaleBtn.getProperties().set ("primary", true);
    captions.push_back ({ &scaleBtn, "SCALE (tap for all)", false });
    scaleBtn.onClick = [this] { overlay.open (BrowserOverlay::Kind::Scales); };
    setupCombo (lengthBox, "length", "CLIP LENGTH");
    lengthAtt = std::make_unique<ComboAttachment> (processor.apvts, "length", lengthBox);
    addAndMakeVisible (bookBtn);
    bookBtn.getProperties().set ("primary", true);
    bookBtn.onClick = [this] { overlay.open (BrowserOverlay::Kind::Songbook); };
    overlay.onClose = [this] { repaint(); };
    setupCombo (eraBox, "era", "ERA");
    setupCombo (sourceBox, "source", "CHORDS FROM");
    setupCombo (outputBox, "output", "PLAY");

    themeAtt  = std::make_unique<ComboAttachment> (processor.apvts, "theme", themeBox);
    genreAtt  = std::make_unique<ComboAttachment> (processor.apvts, "genre", genreBox);
    keyAtt    = std::make_unique<ComboAttachment> (processor.apvts, "key", keyBox);
    scaleAtt  = std::make_unique<ComboAttachment> (processor.apvts, "scale", scaleBox);
    eraAtt    = std::make_unique<ComboAttachment> (processor.apvts, "era", eraBox);
    sourceAtt = std::make_unique<ComboAttachment> (processor.apvts, "source", sourceBox);
    outputAtt = std::make_unique<ComboAttachment> (processor.apvts, "output", outputBox);

    genreBox.onChange = [this]
    {
        const int g = genreBox.getSelectedItemIndex();
        if (g >= 0 && g != shownGenre) { shownGenre = g; processor.applyGenrePreset (g); }
        repaint();
    };
    eraBox.onChange = [this] { processor.resetPicks (true, true); };

    // ---- melody tab
    setupCombo (instrumentBox, "instrument", "INSTRUMENT");
    instrumentAtt = std::make_unique<ComboAttachment> (processor.apvts, "instrument", instrumentBox);
    setupCombo (soundBox, "sound", "BUILT-IN SOUND");
    soundAtt = std::make_unique<ComboAttachment> (processor.apvts, "sound", soundBox);
    volumeSl.setSliderStyle (juce::Slider::LinearHorizontal);
    volumeSl.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    addAndMakeVisible (volumeSl);
    captions.push_back ({ &volumeSl, "SOUND VOLUME", false });
    volumeAtt = std::make_unique<SliderAttachment> (processor.apvts, "volume", volumeSl);
    spaceSl.setSliderStyle (juce::Slider::LinearHorizontal);
    spaceSl.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    addAndMakeVisible (spaceSl);
    captions.push_back ({ &spaceSl, "REVERB", false });
    spaceAtt = std::make_unique<SliderAttachment> (processor.apvts, "space", spaceSl);
    setupCombo (complexBox, "complex", "COMPLEXITY");
    complexAtt = std::make_unique<ComboAttachment> (processor.apvts, "complex", complexBox);
    setupCombo (mlibBox, "", "MELODY STYLE");
    mlibBox.onChange = [this] { processor.setPick (true, mlibBox.getSelectedItemIndex()); };
    addAndMakeVisible (generateBtn);
    generateBtn.getProperties().set ("primary", true);
    newProgBtn.getProperties().set ("primary", true);
    wheel.onFinished = [this]
    {
        const int t = spinTarget.getIndex();   // 0 melody, 1 both, 2 chords
        if (t != 2) { processor.resetBarSalts(); randomiseParam ("seed", 9999); }
        if (t != 0) { processor.resetPicks (true, false); randomiseParam ("progseed", 9999); }
    };
    addAndMakeVisible (wheel);
    spinTarget.setLabels ({ "Melody", "Both", "Chords" });
    spinTarget.setIndex (0);
    addAndMakeVisible (spinTarget);
    generateBtn.onClick = [this] { wheel.spin(); };
    rollMelody.onBarRegen = [this] (int bar) { processor.regenerateBar (bar); };

    setupKnob (densitySl, "HOW MANY NOTES");
    setupKnob (leapSl, "BIG JUMPS");
    setupKnob (gateSl, "NOTE LENGTH");
    setupKnob (swingSl, "BOUNCE");
    setupKnob (lowOctSl, "LOWEST NOTE");
    setupKnob (rangeSl, "PITCH SPAN");
    setupKnob (strumSl, "STRUM AMOUNT");
    setupKnob (humSl, "HUMANIZE");
    densityAtt = std::make_unique<SliderAttachment> (processor.apvts, "density", densitySl);
    leapAtt    = std::make_unique<SliderAttachment> (processor.apvts, "leap", leapSl);
    gateAtt    = std::make_unique<SliderAttachment> (processor.apvts, "gate", gateSl);
    swingAtt   = std::make_unique<SliderAttachment> (processor.apvts, "swing", swingSl);
    lowOctAtt  = std::make_unique<SliderAttachment> (processor.apvts, "lowoct", lowOctSl);
    rangeAtt   = std::make_unique<SliderAttachment> (processor.apvts, "range", rangeSl);
    strumAtt   = std::make_unique<SliderAttachment> (processor.apvts, "strum", strumSl);
    humAtt     = std::make_unique<SliderAttachment> (processor.apvts, "strumhum", humSl);

    // plain-English value readouts (set after the attachments, which install their own)
    auto percent = [] (juce::Slider& sl, const char* zero = nullptr)
    {
        sl.textFromValueFunction = [zero] (double v) { return (zero != nullptr && v < 0.5) ? juce::String (zero) : juce::String ((int) v) + "%"; };
        sl.updateText();
    };
    percent (densitySl); percent (leapSl); percent (gateSl); percent (swingSl, "Straight");
    percent (strumSl, "Off"); percent (humSl, "Off");
    lowOctSl.textFromValueFunction = [] (double v) { return "C" + juce::String ((int) v); };
    lowOctSl.updateText();
    rangeSl.textFromValueFunction = [] (double v) { return v < 1.5 ? juce::String ("1 octave") : juce::String ((int) v) + " octaves"; };
    rangeSl.updateText();

    // ---- chords tab
    setupCombo (levelBox, "level", "CHORD STYLE");
    setupCombo (pickBox, "", "PROGRESSION");
    setupCombo (strumDirBox, "strumdir", "STRUM DIRECTION");
    strumDirAtt = std::make_unique<ComboAttachment> (processor.apvts, "strumdir", strumDirBox);
    setupCombo (timingBox, "timing", "");
    timingAtt = std::make_unique<ComboAttachment> (processor.apvts, "timing", timingBox);
    setupCombo (chordsBox, "chords", "CHORDS");
    setupCombo (barsBox, "barsper", "BARS EACH");
    levelAtt  = std::make_unique<ComboAttachment> (processor.apvts, "level", levelBox);
    chordsAtt = std::make_unique<ComboAttachment> (processor.apvts, "chords", chordsBox);
    barsAtt   = std::make_unique<ComboAttachment> (processor.apvts, "barsper", barsBox);
    levelBox.onChange = [this] { processor.resetPicks (true, false); };
    pickBox.onChange  = [this] { processor.setPick (false, pickBox.getSelectedItemIndex()); };

    addAndMakeVisible (newProgBtn);
    newProgBtn.onClick = [this]
    {
        processor.resetPicks (true, false);
        randomiseParam ("progseed", 9999);
    };

    const auto noteNames = MelodyRipperProcessor::getNoteNames();
    const auto typeLong = MelodyRipperProcessor::getChordTypeLongNames();
    for (int i = 0; i < 8; ++i)
    {
        auto& rb = chordRoot[(size_t) i];
        auto& tb = chordType[(size_t) i];
        addChildComponent (rb);
        addChildComponent (tb);
        for (int n = 0; n < noteNames.size(); ++n) rb.addItem (noteNames[n], n + 1);
        for (int t = 0; t < typeLong.size(); ++t)
        {
            auto suffix = MelodyRipperProcessor::chordName (0, t).substring (1);
            tb.addItem (suffix.isEmpty() ? juce::String ("maj") : suffix, t + 1);
        }
        rb.onChange = [this, i]
        {
            processor.setChord (i, chordRoot[(size_t) i].getSelectedItemIndex(),
                                juce::jmax (0, chordType[(size_t) i].getSelectedItemIndex()));
        };
        tb.onChange = [this, i]
        {
            processor.setChord (i, juce::jmax (0, chordRoot[(size_t) i].getSelectedItemIndex()),
                                chordType[(size_t) i].getSelectedItemIndex());
        };
    }

    // ---- piano rolls + footer
    addAndMakeVisible (rollMelody);
    newProgBtn.setButtonText ("Shuffle");
    addChildComponent (rollChords);
    addChildComponent (overlay);

    addAndMakeVisible (saveMelodyBtn);
    addChildComponent (saveChordsBtn);
    saveMelodyBtn.onClick = [this] { saveMidi (false); };
    saveChordsBtn.onClick = [this] { saveMidi (true); };

    dragMelody.text = "DRAG MELODY  .mid  INTO FL";
    dragChords.text = "DRAG CHORDS  .mid  INTO FL";
    auto tempFolder = []
    {
        auto d = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("MelodyRipper");
        d.createDirectory();
        return d;
    };
    dragMelody.makeFile = [this, tempFolder] { return processor.writeMidiFile (false, tempFolder()); };
    dragChords.makeFile = [this, tempFolder] { return processor.writeMidiFile (true, tempFolder()); };
    rollMelody.makeFile = dragMelody.makeFile;
    rollChords.makeFile = dragChords.makeFile;
    rollMelody.resized();
    rollChords.resized();
    addAndMakeVisible (dragMelody);
    addChildComponent (dragChords);

    processor.getSnapshot (cardSnap);
    refreshLibraryBoxes (true);
    syncChordCards();
    shownGenre = genreBox.getSelectedItemIndex();

    applyTheme ((int) paramValue (processor, "theme"));
    setTab (false);
    rollMelody.refresh();
    rollChords.refresh();
    startTimerHz (30);
}

MelodyRipperEditor::~MelodyRipperEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void MelodyRipperEditor::setupCombo (juce::ComboBox& box, const juce::String& paramId, const juce::String& caption)
{
    addAndMakeVisible (box);
    if (paramId.isNotEmpty())
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (processor.apvts.getParameter (paramId)))
            box.addItemList (choice->choices, 1);
    if (caption.isNotEmpty()) captions.push_back ({ &box, caption, false });
}

void MelodyRipperEditor::setupKnob (juce::Slider& s, const juce::String& caption)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 18);
    s.setRotaryParameters (1.25f * pi, 2.75f * pi, true);
    s.setMouseDragSensitivity (180);
    addAndMakeVisible (s);
    captions.push_back ({ &s, caption, true });
}

void MelodyRipperEditor::randomiseParam (const char* id, int maxValue)
{
    if (auto* prm = processor.apvts.getParameter (id))
        prm->setValueNotifyingHost (prm->convertTo0to1 ((float) juce::Random::getSystemRandom().nextInt (maxValue + 1)));
}

void MelodyRipperEditor::saveMidi (bool chords)
{
    auto desk = juce::File::getSpecialLocation (juce::File::userDesktopDirectory);
    auto f = processor.writeMidiFile (chords, desk);
    statusText = f.existsAsFile() ? "Saved to Desktop: " + f.getFileName() : "Could not save the file";
    statusTicks = 150;
    repaint();
}

void MelodyRipperEditor::setTab (bool chords)
{
    chordsTab = chords;
    updateVisibility();
    repaint();
}

void MelodyRipperEditor::updateVisibility()
{
    const bool m = ! chordsTab, c = chordsTab;
    mlibBox.setVisible (m);
    complexBox.setVisible (m);
    instrumentBox.setVisible (m);
    soundBox.setVisible (m);
    wheel.setVisible (m);
    generateBtn.setVisible (false);
    spinTarget.setVisible (m);
    for (auto* s : { &densitySl, &leapSl, &gateSl, &swingSl, &lowOctSl, &rangeSl }) s->setVisible (m);
    rollMelody.setVisible (m);
    saveMelodyBtn.setVisible (m);
    dragMelody.setVisible (m);

    for (auto* b : { &levelBox, &pickBox, &chordsBox, &barsBox, &strumDirBox }) b->setVisible (c);
    strumSl.setVisible (c);
    humSl.setVisible (c);
    newProgBtn.setVisible (c);
    bookBtn.setVisible (c);
    rollChords.setVisible (c);
    saveChordsBtn.setVisible (c);
    dragChords.setVisible (c);

    const int count = cardSnap.slots.empty() ? 4 : juce::jlimit (1, 8, (int) cardSnap.slots.size());
    for (int i = 0; i < 8; ++i)
    {
        const bool show = c && i < count;
        chordRoot[(size_t) i].setVisible (show);
        chordType[(size_t) i].setVisible (show);
    }
}

void MelodyRipperEditor::applyTheme (int index)
{
    index = juce::jlimit (0, (int) getThemes().size() - 1, index);
    appliedTheme = index;
    theme = getThemes()[(size_t) index];
    laf.setTheme (theme);
    modeSwitch.setColours (theme.accent, theme.panel);
    rollMelody.setColours (theme.accent, theme.bg);
    rollChords.setColours (theme.accent, theme.bg);
    for (auto* h : { &dragMelody, &dragChords }) { h->accent = theme.accent; h->panel = theme.panel; }
    wheel.setColours (theme.accent, secondOf (theme.accent));
    playBtn.setColours (theme.accent, secondOf (theme.accent));
    spinTarget.setColours (theme.accent, secondOf (theme.accent));
    overlay.setColours (theme.accent, theme.bg, theme.panel);
    sendLookAndFeelChange();
    repaint();
}

void MelodyRipperEditor::syncChordCards()
{
    processor.getSnapshot (cardSnap);
    for (size_t i = 0; i < 8; ++i)
    {
        if (i < cardSnap.slots.size())
        {
            const auto& s = cardSnap.slots[i];
            chordRoot[i].setSelectedItemIndex (s.root, juce::dontSendNotification);
            if (s.type >= 0) chordType[i].setSelectedItemIndex (s.type, juce::dontSendNotification);
            else             chordType[i].setSelectedId (0, juce::dontSendNotification);
        }
    }
    const bool usable = paramValue (processor, "source") > 0.5f;
    for (auto& b : chordRoot) b.setEnabled (usable);
    for (auto& b : chordType) b.setEnabled (usable);
    updateVisibility();
}

void MelodyRipperEditor::refreshLibraryBoxes (bool force)
{
    const int genre = (int) paramValue (processor, "genre");
    const int era = (int) paramValue (processor, "era");
    const int level = (int) paramValue (processor, "level");
    const int minor = MelodyRipperProcessor::isMinorScaleIndex ((int) paramValue (processor, "scale")) ? 1 : 0;
    const int sig = (((genre * 8 + era) * 4 + level) * 2 + minor);

    if (force || sig != librarySig)
    {
        librarySig = sig;
        pickBox.clear (juce::dontSendNotification);
        pickBox.addItem ("Auto (random)", 1);
        int id = 2;
        for (auto& s : processor.getProgressionChoices()) pickBox.addItem (s, id++);

        mlibBox.clear (juce::dontSendNotification);
        mlibBox.addItem ("Random (generated)", 1);
        id = 2;
        for (auto& s : processor.getMelodyChoices()) mlibBox.addItem (s, id++);
    }

    auto syncSel = [&] (juce::ComboBox& box, const char* id)
    {
        const int want = juce::jlimit (0, juce::jmax (0, box.getNumItems() - 1), (int) paramValue (processor, id));
        if (box.getSelectedItemIndex() != want) box.setSelectedItemIndex (want, juce::dontSendNotification);
    };
    syncSel (pickBox, "pick");
    syncSel (mlibBox, "mlib");
}

void MelodyRipperEditor::timerCallback()
{
    processor.regenerateIfNeeded();
    refreshLibraryBoxes (false);

    const int v = processor.getVersion();
    if (v != uiVersion)
    {
        uiVersion = v;
        syncChordCards();
        repaint();
    }

    const int th = (int) paramValue (processor, "theme");
    if (th != appliedTheme) applyTheme (th);

    const bool popular = (int) paramValue (processor, "level") == 3;
    chordsBox.setEnabled (! popular);
    if (playBtn.getToggleState() != processor.previewOn.load())
        playBtn.setToggleState (processor.previewOn.load(), juce::dontSendNotification);
    {
        const int si = (int) paramValue (processor, "scale");
        const auto nm = si == MelodyRipperProcessor::getCustomScaleIndex() ? juce::String ("Custom") : MelodyRipperProcessor::getScaleName (si);
        if (scaleBtn.getButtonText() != nm) scaleBtn.setButtonText (nm);
    }

    const auto ct = processor.getChordText();
    if (ct != shownChord) { shownChord = ct; repaint (0, 0, kW, 56); }

    if (statusTicks > 0 && --statusTicks == 0) { statusText.clear(); repaint(); }

    auto& roll = chordsTab ? rollChords : rollMelody;
    roll.refresh();
    roll.setPlayhead (processor.running.load(), processor.loopPosBeats.load());
}

void MelodyRipperEditor::paint (juce::Graphics& g)
{
    const auto a1 = theme.accent, a2 = secondOf (theme.accent);

    // base: deep diagonal gradient with a soft colour glow in two corners
    g.setGradientFill (juce::ColourGradient (theme.bg.brighter (0.05f), 0.0f, 0.0f, theme.bg.darker (0.45f), (float) kW, (float) kH, false));
    g.fillAll();
    g.setGradientFill (juce::ColourGradient (a1.withAlpha (0.20f), 120.0f, 20.0f, a1.withAlpha (0.0f), 120.0f, 330.0f, true));
    g.fillRect (0, 0, kW, 360);
    g.setGradientFill (juce::ColourGradient (a2.withAlpha (0.16f), (float) kW - 80.0f, (float) kH - 40.0f, a2.withAlpha (0.0f), (float) kW - 80.0f, (float) kH - 360.0f, true));
    g.fillRect (0, 330, kW, kH - 330);

    // header strip with a gradient underline
    g.setGradientFill (juce::ColourGradient (theme.panel.withAlpha (0.85f), 0.0f, 0.0f, theme.panel.withAlpha (0.25f), 0.0f, 56.0f, false));
    g.fillRect (0, 0, kW, 56);
    g.setGradientFill (juce::ColourGradient (a1.withAlpha (0.0f), 0.0f, 0.0f, a1, (float) kW * 0.3f, 0.0f, false));
    g.fillRect (0, 55, kW / 2, 2);
    g.setGradientFill (juce::ColourGradient (a1, (float) kW * 0.3f, 0.0f, a2.withAlpha (0.0f), (float) kW, 0.0f, false));
    g.fillRect (kW / 2, 55, kW / 2, 2);

    juce::Font logo (juce::FontOptions (19.0f, juce::Font::bold));
    logo.setExtraKerningFactor (0.18f);
    g.setFont (logo);
    g.setColour (a1.withAlpha (0.25f));
    g.fillEllipse (20.0f, 21.0f, 14.0f, 14.0f);
    g.setGradientFill (juce::ColourGradient (a1.brighter (0.3f), 23.0f, 24.0f, a2, 31.0f, 32.0f, false));
    g.fillEllipse (23.0f, 24.0f, 8.0f, 8.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white, 42.0f, 0.0f, a1.brighter (0.5f), 240.0f, 0.0f, false));
    g.drawText ("MELODY RIPPER", 42, 12, 220, 32, juce::Justification::centredLeft);

    if (paramValue (processor, "source") < 0.5f)
    {
        g.setFont (juce::Font (juce::FontOptions (12.5f)));
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.drawText ("Playing:", 270, 12, 60, 32, juce::Justification::centredLeft);
        g.setFont (juce::Font (juce::FontOptions (16.0f, juce::Font::bold)));
        g.setColour (theme.accent);
        g.drawText (shownChord.isEmpty() ? "-" : shownChord, 328, 12, 70, 32, juce::Justification::centredLeft);
    }

    g.setFont (juce::Font (juce::FontOptions (11.5f, juce::Font::bold)));
    g.setColour (juce::Colours::white.withAlpha (0.5f));
    g.drawText ("COLOR", 770, 12, 52, 32, juce::Justification::centredRight);

    // tab panel: glassy gradient, bright top edge, soft glow
    const juce::Rectangle<float> panelR (20.0f, 122.0f, 920.0f, 148.0f);
    g.setColour (a1.withAlpha (0.07f));
    g.fillRoundedRectangle (panelR.expanded (3.0f), 13.0f);
    g.setGradientFill (juce::ColourGradient (theme.panel.brighter (0.22f).withAlpha (0.95f), 0.0f, panelR.getY(),
                                             theme.panel.darker (0.15f).withAlpha (0.95f), 0.0f, panelR.getBottom(), false));
    g.fillRoundedRectangle (panelR, 10.0f);
    g.setGradientFill (juce::ColourGradient (a1.withAlpha (0.55f), panelR.getX(), 0.0f, a2.withAlpha (0.55f), panelR.getRight(), 0.0f, false));
    g.drawRoundedRectangle (panelR, 10.0f, 1.0f);
    g.setGradientFill (juce::ColourGradient (a1.withAlpha (0.0f), panelR.getX() + 10.0f, 0.0f, a1.withAlpha (0.7f), panelR.getCentreX(), 0.0f, false));
    g.fillRect (panelR.getX() + 10.0f, panelR.getY(), panelR.getWidth() * 0.5f - 10.0f, 1.5f);
    g.setGradientFill (juce::ColourGradient (a2.withAlpha (0.7f), panelR.getCentreX(), 0.0f, a2.withAlpha (0.0f), panelR.getRight() - 10.0f, 0.0f, false));
    g.fillRect (panelR.getCentreX(), panelR.getY(), panelR.getWidth() * 0.5f - 10.0f, 1.5f);

    // captions
    for (const auto& c : captions)
    {
        if (! c.comp->isShowing() && ! c.comp->isVisible()) continue;
        if (! c.comp->isVisible()) continue;
        const auto b = c.comp->getBounds();
        if (c.centred)
        {
            g.setFont (juce::Font (juce::FontOptions (10.5f, juce::Font::bold)));
            g.setColour (juce::Colours::white.withAlpha (0.55f));
            g.drawText (c.text, b.getX() - 6, b.getBottom() + 1, b.getWidth() + 12, 14, juce::Justification::centred);
        }
        else
        {
            g.setFont (juce::Font (juce::FontOptions (10.5f, juce::Font::bold)));
            g.setColour (juce::Colours::white.withAlpha (0.5f));
            g.drawText (c.text, b.getX() + 2, b.getY() - 16, b.getWidth(), 14, juce::Justification::bottomLeft);
        }
    }

    // typical tempo, next to the GENRE caption
    g.setFont (juce::Font (juce::FontOptions (10.5f)));
    g.setColour (theme.accent.withAlpha (0.8f));
    g.drawText (MelodyRipperProcessor::getGenreTempoText (genreBox.getSelectedItemIndex()),
                genreBox.getX() + 54, genreBox.getY() - 16, 110, 14, juce::Justification::bottomLeft);

    if (chordsTab && paramValue (processor, "source") < 0.5f)
    {
        g.setFont (juce::Font (juce::FontOptions (11.5f)));
        g.setColour (theme.accent.withAlpha (0.85f));
        g.drawFittedText ("Chords follow what you play. Set CHORDS FROM to Progression to edit these cards.",
                          36, 248, 680, 16, juce::Justification::centredLeft, 1);
    }

    // footer
    g.setFont (juce::Font (juce::FontOptions (12.5f)));
    g.setColour (theme.accent);
    g.setFont (juce::Font (juce::FontOptions (10.5f, juce::Font::bold)));
    g.setColour (juce::Colours::white.withAlpha (0.5f));
    g.drawText ("LOOP TIMING", 660, 630, 86, 34, juce::Justification::centredRight);
    g.setFont (juce::Font (juce::FontOptions (11.0f)));
    g.setColour (juce::Colours::white.withAlpha (0.38f));
    if (statusText.isNotEmpty())
    {
        g.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
        g.setColour (theme.accent);
        g.drawText (statusText, 20, 668, 920, 18, juce::Justification::centredLeft);
    }
    else
    g.drawText ("Click: add note   Drag: move   Drag right edge: resize   Right-click or double-click: delete   "
                "Wheel: scroll   Shift+wheel: sideways   Ctrl+wheel: zoom   Arrow button on a bar: re-roll just that bar",
                20, 668, 920, 18, juce::Justification::centredLeft);
}

void MelodyRipperEditor::resized()
{
    modeSwitch.setBounds (390, 13, 210, 30);
    playBtn.setBounds (626, 13, 150, 30);
    themeBox.setBounds (830, 15, 110, 26);

    const int cy = 80, ch = 26;
    int x = 20;
    auto place = [&] (juce::ComboBox& b, int w) { b.setBounds (x, cy, w, ch); x += w + 14; };
    auto placeB = [&] (juce::Component& b, int w) { b.setBounds (x, cy, w, ch); x += w + 12; };
    place (genreBox, 128); x -= 2;
    place (keyBox, 60); x -= 2;
    placeB (scaleBtn, 150);
    place (eraBox, 112); x -= 2;
    place (sourceBox, 126); x -= 2;
    place (outputBox, 130); x -= 2;
    place (lengthBox, 110);
    scaleBox.setBounds (0, 0, 1, 1);

    // melody panel
    mlibBox.setBounds (36, 152, 196, 26);
    instrumentBox.setBounds (242, 152, 128, 26);
    wheel.setBounds (32, 178, 338, 46);
    spinTarget.setBounds (36, 246, 150, 26);
    generateBtn.setBounds (0, 0, 0, 0);
    complexBox.setBounds (194, 246, 84, 26);
    soundBox.setBounds (286, 246, 84, 26);
    int kx = 390;
    for (auto* s2 : { &densitySl, &leapSl, &gateSl, &swingSl, &lowOctSl, &rangeSl })
    {
        s2->setBounds (kx, 128, 90, 112);
        kx += 90;
    }
    volumeSl.setBounds (440, 648, 140, 18);
    spaceSl.setBounds (600, 648, 140, 18);

    // chords panel
    levelBox.setBounds (36, 152, 140, 26);
    pickBox.setBounds (186, 152, 160, 26);
    chordsBox.setBounds (354, 152, 52, 26);
    barsBox.setBounds (414, 152, 72, 26);
    newProgBtn.setBounds (494, 152, 90, 26);
    bookBtn.setBounds (592, 152, 104, 26);
    strumDirBox.setBounds (704, 152, 222, 26);
    strumSl.setBounds (732, 176, 92, 76);
    humSl.setBounds (832, 176, 92, 76);
    for (int i = 0; i < 8; ++i)
    {
        const int cx = 36 + i * 86;
        chordRoot[(size_t) i].setBounds (cx, 192, 80, 24);
        chordType[(size_t) i].setBounds (cx, 220, 80, 24);
    }

    rollMelody.setBounds (20, 278, 920, 346);
    rollChords.setBounds (20, 278, 920, 346);

    overlay.setBounds (getLocalBounds());
    dragMelody.setBounds (20, 630, 250, 34);
    dragChords.setBounds (20, 630, 250, 34);
    saveMelodyBtn.setBounds (280, 630, 150, 34);
    saveChordsBtn.setBounds (280, 630, 150, 34);
    timingBox.setBounds (752, 632, 188, 30);
}

