#include "PluginEditor.h"
#include <cmath>

namespace
{
    constexpr float pi = juce::MathConstants<float>::pi;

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
    accent = t.accent; panel = t.panel; bg = t.bg;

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
            g.setColour (accent);
            g.strokePath (fill, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }

    // skirt (flared base of the DM-1100)
    const float kr = R - 7.0f;
    g.setColour (Colours::black.withAlpha (0.55f));
    g.fillEllipse (c.x - kr, c.y - kr + 3.0f, kr * 2.0f, kr * 2.0f);

    juce::ColourGradient skirt (Colour (0xff35363a), c.x - kr * 0.6f, c.y - kr * 0.7f,
                                Colour (0xff060607), c.x + kr * 0.7f, c.y + kr * 0.8f, false);
    g.setGradientFill (skirt);
    g.fillEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f);
    g.setColour (Colours::white.withAlpha (0.12f));
    g.drawEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f, 1.0f);
    g.setColour (Colours::black.withAlpha (0.7f));
    g.drawEllipse (c.x - kr + 2.5f, c.y - kr + 2.5f, (kr - 2.5f) * 2.0f, (kr - 2.5f) * 2.0f, 1.2f);

    // fluted black body (ridges rotate with the knob, light comes from the top left)
    const float fr = kr * 0.80f;
    g.setColour (Colour (0xff0d0d0f));
    g.fillEllipse (c.x - fr, c.y - fr, fr * 2.0f, fr * 2.0f);

    const int flutes = 30;
    const float lightAngle = -0.785f;
    for (int i = 0; i < flutes; ++i)
    {
        const float a = angle + (float) i * 2.0f * pi / (float) flutes;
        const float lit = 0.5f + 0.5f * std::cos (a - lightAngle);
        const auto p0 = polar (c, fr * 0.80f, a);
        const auto p1 = polar (c, fr * 0.99f, a);
        g.setColour (Colour::greyLevel (0.09f + 0.36f * lit));
        g.drawLine (p0.x, p0.y, p1.x, p1.y, 2.1f);
    }
    g.setColour (Colours::black.withAlpha (0.55f));
    g.drawEllipse (c.x - fr, c.y - fr, fr * 2.0f, fr * 2.0f, 1.2f);

    // spun-silver inlay
    const float sr = kr * 0.54f;
    juce::ColourGradient silver (Colour (0xfff6f8fa), c.x - sr * 0.45f, c.y - sr * 0.55f,
                                 Colour (0xff6b7177), c.x + sr * 0.8f, c.y + sr * 0.9f, false);
    silver.addColour (0.42, Colour (0xffc4c9ce));
    g.setGradientFill (silver);
    g.fillEllipse (c.x - sr, c.y - sr, sr * 2.0f, sr * 2.0f);

    for (float r = sr * 0.14f; r < sr; r += sr * 0.07f)
    {
        g.setColour (Colours::black.withAlpha (0.09f));
        g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 0.6f);
        g.setColour (Colours::white.withAlpha (0.10f));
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
    g.setColour (Colours::black.withAlpha (0.7f));
    g.drawEllipse (c.x - sr, c.y - sr, sr * 2.0f, sr * 2.0f, 1.4f);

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

    // fixed highlight on the skirt
    juce::Path spec;
    spec.addCentredArc (c.x, c.y, kr - 1.5f, kr - 1.5f, 0.0f, -1.25f, -0.45f, true);
    g.setColour (Colours::white.withAlpha (0.16f));
    g.strokePath (spec, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void FuturisticLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    const auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (0.5f);
    g.setColour (panel.brighter (0.07f));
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
    const bool on = button.getToggleState();

    g.setColour (on ? accent : panel.brighter (down ? 0.22f : (highlighted ? 0.14f : 0.07f)));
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
    g.setColour (button.getToggleState() ? bg : juce::Colours::white.withAlpha (button.isEnabled() ? 0.95f : 0.4f));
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
    juce::ColourGradient grad (accent.brighter (0.35f), thumb.getX(), thumb.getY(), accent.darker (0.15f), thumb.getX(), thumb.getBottom(), false);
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

void PianoRoll::setColours (juce::Colour a, juce::Colour b) { accent = a; bg = b; repaint(); }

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
    g.setColour (bg.brighter (0.08f));
    g.fillRect (toolbarArea);
    g.setFont (juce::Font (juce::FontOptions (11.5f, juce::Font::bold)));
    g.setColour (juce::Colours::white.withAlpha (0.55f));
    g.drawText ("TIME", keyW + 4, 0, 38, toolbarH, juce::Justification::centredLeft);
    g.drawText ("PITCH", vMinus.getX() - 44, 0, 42, toolbarH, juce::Justification::centredLeft);
    g.setColour (accent.withAlpha (0.9f));
    g.drawText (target == Target::Melody ? "MELODY NOTES" : "CHORD NOTES", getWidth() - 160, 0, 150, toolbarH,
                juce::Justification::centredRight);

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
                g.setColour (accent.withAlpha (0.22f));
                g.fillRoundedRectangle (r.expanded (1.5f), 3.0f);
                g.setColour ((hot ? accent.brighter (0.4f) : accent).withMultipliedAlpha (vel));
                g.fillRoundedRectangle (r, 2.5f);
                g.setColour (juce::Colours::black.withAlpha (0.35f));
                g.drawRoundedRectangle (r, 2.5f, 1.0f);
            }
        };
        drawNotes (ghostNotes(), true);
        drawNotes (editNotes(), false);

        if (playing)
        {
            const double loopLen = juce::jmax (1.0, snap.bars * 4.0);
            const float x = beatToX (std::fmod (playBeats, loopLen));
            g.setColour (juce::Colours::white.withAlpha (0.85f));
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
        g.setColour (bg.brighter (0.12f));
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

    g.setColour (accent.withAlpha (0.25f));
    g.drawRect (getLocalBounds().toFloat(), 1.0f);
}

void PianoRoll::mouseDown (const juce::MouseEvent& e)
{
    mode = Mode::None;
    dragIdx = -1;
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
    mode = Mode::None;
    dragIdx = -1;
    seenVersion = -1;   // reload the (sorted) notes from the processor on the next tick
    repaint();
}

void PianoRoll::mouseMove (const juce::MouseEvent& e)
{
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

    addAndMakeVisible (previewBtn);
    previewBtn.setClickingTogglesState (true);
    previewBtn.setToggleState (processor.previewOn.load(), juce::dontSendNotification);
    previewBtn.onClick = [this] { processor.previewOn = previewBtn.getToggleState(); };

    setupCombo (themeBox, "theme", "");
    setupCombo (genreBox, "genre", "GENRE");
    setupCombo (keyBox, "key", "KEY");
    setupCombo (scaleBox, "scale", "SCALE");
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
    setupCombo (mlibBox, "", "MELODY STYLE");
    mlibBox.onChange = [this] { processor.setPick (true, mlibBox.getSelectedItemIndex()); };
    addAndMakeVisible (generateBtn);
    generateBtn.onClick = [this] { randomiseParam ("seed", 9999); };

    setupKnob (densitySl, "DENSITY");
    setupKnob (leapSl, "LEAPS");
    setupKnob (gateSl, "NOTE LENGTH");
    setupKnob (swingSl, "SWING");
    setupKnob (lowOctSl, "LOW OCTAVE");
    setupKnob (rangeSl, "RANGE");
    densityAtt = std::make_unique<SliderAttachment> (processor.apvts, "density", densitySl);
    leapAtt    = std::make_unique<SliderAttachment> (processor.apvts, "leap", leapSl);
    gateAtt    = std::make_unique<SliderAttachment> (processor.apvts, "gate", gateSl);
    swingAtt   = std::make_unique<SliderAttachment> (processor.apvts, "swing", swingSl);
    lowOctAtt  = std::make_unique<SliderAttachment> (processor.apvts, "lowoct", lowOctSl);
    rangeAtt   = std::make_unique<SliderAttachment> (processor.apvts, "range", rangeSl);

    // ---- chords tab
    setupCombo (levelBox, "level", "CHORD STYLE");
    setupCombo (pickBox, "", "PROGRESSION");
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
    addChildComponent (rollChords);

    addAndMakeVisible (saveMelodyBtn);
    addChildComponent (saveChordsBtn);
    saveMelodyBtn.onClick = [this] { saveMidi (false); };
    saveChordsBtn.onClick = [this] { saveMidi (true); };

    dragMelody.text = "Drag melody .mid into FL";
    dragChords.text = "Drag chords .mid into FL";
    auto tempFolder = []
    {
        auto d = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("MelodyRipper");
        d.createDirectory();
        return d;
    };
    dragMelody.makeFile = [this, tempFolder] { return processor.writeMidiFile (false, tempFolder()); };
    dragChords.makeFile = [this, tempFolder] { return processor.writeMidiFile (true, tempFolder()); };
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
    generateBtn.setVisible (m);
    for (auto* s : { &densitySl, &leapSl, &gateSl, &swingSl, &lowOctSl, &rangeSl }) s->setVisible (m);
    rollMelody.setVisible (m);
    saveMelodyBtn.setVisible (m);
    dragMelody.setVisible (m);

    for (auto* b : { &levelBox, &pickBox, &chordsBox, &barsBox }) b->setVisible (c);
    newProgBtn.setVisible (c);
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
    if (previewBtn.getToggleState() != processor.previewOn.load())
        previewBtn.setToggleState (processor.previewOn.load(), juce::dontSendNotification);

    const auto ct = processor.getChordText();
    if (ct != shownChord) { shownChord = ct; repaint (0, 0, kW, 56); }

    if (statusTicks > 0 && --statusTicks == 0) { statusText.clear(); repaint(); }

    auto& roll = chordsTab ? rollChords : rollMelody;
    roll.refresh();
    roll.setPlayhead (processor.running.load(), processor.loopPosBeats.load());
}

void MelodyRipperEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (theme.bg.brighter (0.03f), 0.0f, 0.0f, theme.bg.darker (0.3f), 0.0f, (float) kH, false));
    g.fillAll();

    // header
    g.setColour (theme.accent.withAlpha (0.25f));
    g.drawHorizontalLine (56, 0.0f, (float) kW);

    juce::Font logo (juce::FontOptions (19.0f, juce::Font::bold));
    logo.setExtraKerningFactor (0.18f);
    g.setFont (logo);
    g.setColour (theme.accent.withAlpha (0.25f));
    g.fillEllipse (20.0f, 21.0f, 14.0f, 14.0f);
    g.setColour (theme.accent);
    g.fillEllipse (23.0f, 24.0f, 8.0f, 8.0f);
    g.setColour (juce::Colours::white);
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

    // tab panel
    const juce::Rectangle<float> panelR (20.0f, 122.0f, 920.0f, 140.0f);
    g.setColour (theme.panel);
    g.fillRoundedRectangle (panelR, 10.0f);
    g.setColour (theme.accent.withAlpha (0.22f));
    g.drawRoundedRectangle (panelR, 10.0f, 1.0f);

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
            g.drawText (c.text, b.getX(), b.getBottom() + 1, b.getWidth(), 14, juce::Justification::centred);
        }
        else
        {
            g.setFont (juce::Font (juce::FontOptions (10.5f, juce::Font::bold)));
            g.setColour (juce::Colours::white.withAlpha (0.5f));
            g.drawText (c.text, b.getX() + 2, b.getY() - 16, b.getWidth(), 14, juce::Justification::bottomLeft);
        }
    }

    g.setFont (juce::Font (juce::FontOptions (11.5f)));
    g.setColour (juce::Colours::white.withAlpha (0.6f));
    if (! chordsTab)
    {
        g.drawFittedText ("Typical tempo\n" + MelodyRipperProcessor::getGenreTempoText (genreBox.getSelectedItemIndex()),
                          200, 192, 120, 40, juce::Justification::centredLeft, 3);
    }
    else if (paramValue (processor, "source") < 0.5f)
    {
        g.setColour (theme.accent.withAlpha (0.8f));
        g.drawFittedText ("Chords follow what you play. Set CHORDS FROM to Progression to use these cards.",
                          36, 244, 880, 16, juce::Justification::centredLeft, 1);
    }

    // footer
    g.setFont (juce::Font (juce::FontOptions (12.5f)));
    g.setColour (theme.accent);
    g.drawText (statusText, 400, 628, 540, 30, juce::Justification::centredLeft);
    g.setFont (juce::Font (juce::FontOptions (11.0f)));
    g.setColour (juce::Colours::white.withAlpha (0.38f));
    g.drawText ("Click: add note   Drag: move   Drag right edge: resize   Right-click or double-click: delete   "
                "Wheel: scroll   Shift+wheel: sideways   Ctrl+wheel: zoom",
                20, 662, 920, 20, juce::Justification::centredLeft);
}

void MelodyRipperEditor::resized()
{
    modeSwitch.setBounds (390, 13, 210, 30);
    previewBtn.setBounds (650, 15, 100, 26);
    themeBox.setBounds (830, 15, 110, 26);

    const int cy = 80, ch = 26;
    int x = 20;
    auto place = [&] (juce::ComboBox& b, int w) { b.setBounds (x, cy, w, ch); x += w + 14; };
    place (genreBox, 150);
    place (keyBox, 70);
    place (scaleBox, 150);
    place (eraBox, 130);
    place (sourceBox, 150);
    place (outputBox, 150);

    // melody panel
    mlibBox.setBounds (36, 152, 260, 26);
    generateBtn.setBounds (36, 196, 150, 32);
    int kx = 330;
    for (auto* s : { &densitySl, &leapSl, &gateSl, &swingSl, &lowOctSl, &rangeSl })
    {
        s->setBounds (kx, 126, 92, 112);
        kx += 98;
    }

    // chords panel
    levelBox.setBounds (36, 152, 170, 26);
    pickBox.setBounds (220, 152, 260, 26);
    chordsBox.setBounds (494, 152, 70, 26);
    barsBox.setBounds (578, 152, 90, 26);
    newProgBtn.setBounds (684, 152, 150, 26);
    for (int i = 0; i < 8; ++i)
    {
        const int cx = 36 + i * 112;
        chordRoot[(size_t) i].setBounds (cx, 192, 104, 24);
        chordType[(size_t) i].setBounds (cx, 220, 104, 24);
    }

    rollMelody.setBounds (20, 270, 920, 350);
    rollChords.setBounds (20, 270, 920, 350);

    dragMelody.setBounds (20, 628, 190, 30);
    dragChords.setBounds (20, 628, 190, 30);
    saveMelodyBtn.setBounds (220, 628, 160, 30);
    saveChordsBtn.setBounds (220, 628, 160, 30);
}

