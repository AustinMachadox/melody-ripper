#include "Controls.h"
#include <cmath>
using namespace look;
using J = juce::Justification;

static void drawIcon (juce::Graphics& g, Dome::Icon icon, juce::Rectangle<float> r, bool on)
{
    const auto ce = r.getCentre(); const float s = juce::jmin (r.getWidth(), r.getHeight());
    juce::Path p;
    if (icon == Dome::Icon::Heart)                 // a heart: filled when the melody is saved
    {
        const float k = s * 0.2f;
        p.startNewSubPath (ce.x, ce.y + k * 1.15f);
        p.cubicTo (ce.x - k * 2.3f, ce.y - k * 0.2f, ce.x - k * 1.0f, ce.y - k * 1.8f, ce.x, ce.y - k * 0.6f);
        p.cubicTo (ce.x + k * 1.0f, ce.y - k * 1.8f, ce.x + k * 2.3f, ce.y - k * 0.2f, ce.x, ce.y + k * 1.15f);
        p.closeSubPath();
        if (on) g.fillPath (p); else g.strokePath (p, juce::PathStrokeType (s * 0.075f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        return;
    }
    if (icon == Dome::Icon::Headphones)            // clean headphones; a slash cuts through them when the part is muted
    {
        const float k = s * 0.235f, th = s * 0.075f;
        const float top = ce.y - k * 0.95f, cupTop = ce.y + k * 0.05f, cupH = k * 0.95f, cupW = k * 0.52f;
        if (on) g.setColour (inkOn (finish().accent).withAlpha (0.5f));
        juce::Path band;
        band.startNewSubPath (ce.x - k, cupTop + cupH * 0.3f);
        band.lineTo (ce.x - k, ce.y);
        band.addCentredArc (ce.x, ce.y, k, ce.y - top, 0, -1.5708f, 1.5708f, false);
        band.lineTo (ce.x + k, cupTop + cupH * 0.3f);
        g.strokePath (band, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        for (const float sx : { -1.0f, 1.0f })
            g.fillRoundedRectangle (juce::Rectangle<float> (cupW, cupH).withCentre ({ ce.x + sx * (k - cupW * 0.12f), cupTop + cupH * 0.5f }), cupW * 0.42f);
        if (on)
        {
            const float d = k * 1.1f;
            const juce::Point<float> a0 (ce.x - d, ce.y - d * 0.95f), a1 (ce.x + d, ce.y + d * 0.95f);
            g.setColour (finish().accent); g.drawLine (a0.x, a0.y, a1.x, a1.y, th * 1.5f);
            g.setColour (inkOn (finish().accent)); g.drawLine (a0.x, a0.y, a1.x, a1.y, th * 0.8f);
        }
        return;
    }
    switch (icon)
    {
        case Dome::Icon::Play:
            if (on) p.addRoundedRectangle (juce::Rectangle<float> (s * 0.32f, s * 0.32f).withCentre (ce), s * 0.05f);
            else { const float k = s * 0.21f; p.addTriangle (ce.x - k * 0.75f, ce.y - k, ce.x - k * 0.75f, ce.y + k, ce.x + k * 1.1f, ce.y); p = p.createPathWithRoundedCorners (s * 0.05f); }
            g.fillPath (p); break;
        case Dome::Icon::Undo:
        case Dome::Icon::Redo:
        {
            const float k = s * 0.18f;
            p.addCentredArc (0, k * 0.2f, k, k, 0, -1.35f, 2.2f, true);
            juce::PathStrokeType (s * 0.075f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded).createStrokedPath (p, p);
            p.addTriangle (-k * 1.75f, -k * 0.15f, -k * 0.2f, -k * 0.15f, -k * 1.0f, k * 0.95f);
            p.applyTransform (juce::AffineTransform::scale (icon == Dome::Icon::Redo ? -1.0f : 1.0f, 1.0f).translated (ce));
            g.fillPath (p); break;
        }
        case Dome::Icon::Plus:  p.addRoundedRectangle (juce::Rectangle<float> (s * .10f, s * .42f).withCentre (ce), s * .04f);
                                p.addRoundedRectangle (juce::Rectangle<float> (s * .42f, s * .10f).withCentre (ce), s * .04f); p.setUsingNonZeroWinding (true); g.fillPath (p); break;
        case Dome::Icon::Minus: p.addRoundedRectangle (juce::Rectangle<float> (s * .42f, s * .10f).withCentre (ce), s * .04f); g.fillPath (p); break;
        case Dome::Icon::Help:  g.setFont (display (s * 0.62f)); g.drawText ("?", r, J::centred); break;
        case Dome::Icon::Tweak:
            for (int i = 0; i < 3; ++i)
            {
                const float y = ce.y + (float) (i - 1) * s * 0.16f, k = ce.x + (i == 1 ? -0.10f : 0.10f) * s;
                g.fillRoundedRectangle (ce.x - s * 0.24f, y - s * 0.022f, s * 0.48f, s * 0.044f, s * 0.02f);
                g.fillEllipse (juce::Rectangle<float> (s * 0.13f, s * 0.13f).withCentre ({ k, y }));
            }
            break;
        case Dome::Icon::Drop:
            g.setColour (finish().accent); g.fillEllipse (juce::Rectangle<float> (s * 0.42f, s * 0.42f).withCentre (ce)); break;
        default: break;
    }
}

// One die: a rounded square with pips. face 1 to 6.
static void drawDie (juce::Graphics& g, juce::Point<float> centre, float size, float turn, int face, juce::Colour body, juce::Colour pip)
{
    juce::Path sq; sq.addRoundedRectangle (juce::Rectangle<float> (size, size).withCentre ({ 0, 0 }), size * 0.22f);
    const auto xf = juce::AffineTransform::rotation (turn).translated (centre);
    g.setColour (juce::Colours::black.withAlpha (0.22f)); g.fillPath (sq, xf.translated (1.5f, 2.5f));
    g.setColour (body); g.fillPath (sq, xf);
    g.setColour (juce::Colours::white.withAlpha (0.35f)); g.strokePath (sq, juce::PathStrokeType (1.0f), xf);
    g.setColour (pip);
    const float o = size * 0.26f, r = size * 0.075f;
    auto dot = [&] (float px, float py) { const auto q = juce::Point<float> (px * o, py * o).transformedBy (xf); g.fillEllipse (q.x - r, q.y - r, r * 2, r * 2); };
    if (face & 1) dot (0, 0);
    if (face >= 2) { dot (-1, -1); dot (1, 1); }
    if (face >= 4) { dot (1, -1); dot (-1, 1); }
    if (face == 6) { dot (-1, 0); dot (1, 0); }
}

static void drawSpark (juce::Graphics& g, juce::Point<float> c, float r, juce::Colour col)
{
    juce::Path p;
    for (int i = 0; i < 8; ++i)
    {
        const float a = (float) i * juce::MathConstants<float>::pi / 4.0f, rr = (i % 2 == 0) ? r : r * 0.28f;
        const auto q = juce::Point<float> (c.x + std::cos (a) * rr, c.y + std::sin (a) * rr);
        if (i == 0) p.startNewSubPath (q); else p.lineTo (q);
    }
    p.closeSubPath();
    g.setColour (col); g.fillPath (p);
}

// The extras drawn over the Spin button: a flash that sweeps across, two dice that tumble, sparks that fly out.
static void paintFun (juce::Graphics& g, juce::Rectangle<float> r, float t, int seed, juce::Colour col, float radius, bool stacked = false, bool solo = false)
{
    const bool moving = t < 1.0f;
    const auto ink = inkOn (col);
    const float ds = solo ? juce::jmin (r.getHeight() * 0.62f, 22.0f) : stacked ? juce::jmin (r.getHeight() * 0.25f, 30.0f) : juce::jmin (r.getHeight() * 0.40f, 40.0f);
    const float cy = solo ? r.getCentreY() : stacked ? r.getY() + r.getHeight() * 0.30f : r.getCentreY();

    if (moving)
    {
        // sweeping flash, clipped to the button
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path clip; clip.addRoundedRectangle (r, radius); g.reduceClipRegion (clip);
        const float sweep = juce::jlimit (0.0f, 1.0f, t / 0.7f);
        const float x = r.getX() - 60.0f + sweep * (r.getWidth() + 120.0f);
        juce::Path band; band.addQuadrilateral (x, r.getY(), x + 46.0f, r.getY(), x + 6.0f, r.getBottom(), x - 40.0f, r.getBottom());
        g.setColour (juce::Colours::white.withAlpha (0.42f * (1.0f - sweep * 0.5f))); g.fillPath (band);
    }

    // dice
    const float cxL = solo ? r.getCentreX() - ds * 0.525f : stacked ? r.getCentreX() - ds * 0.525f : r.getX() + 38.0f + ds * 0.5f;
    for (int d = 0; d < 2; ++d)
    {
        const float ph = moving ? t : 1.0f;
        const float hop = moving ? -std::abs (std::sin (ph * 9.4f + (float) d * 1.2f)) * (1.0f - ph) * 22.0f : 0.0f;
        const float turn = moving ? (1.0f - ph) * (7.5f + (float) d * 2.0f) * (d ? -1.0f : 1.0f) : (d ? 0.22f : -0.16f);
        const int face = moving ? 1 + (int) ((ph * 20.0f + (float) d * 3.0f + (float) (seed % 5)) ) % 6 : (d ? 2 : 5);
        drawDie (g, { cxL + (float) d * ds * 1.05f, cy + hop + (d ? 5.0f : 0.0f) }, ds, turn, juce::jlimit (1, 6, face), ink.withAlpha (0.92f), col.brighter (0.25f));
    }

    // sparks
    if (moving)
    {
        const auto origin = juce::Point<float> (cxL + ds * 0.5f, cy);
        for (int i = 0; i < 16; ++i)
        {
            const float h1 = std::fmod ((float) ((seed + i * 7919) % 1000) / 1000.0f * 7.31f + (float) i * 0.618f, 1.0f);
            const float h2 = std::fmod ((float) ((seed / 3 + i * 104729) % 1000) / 1000.0f * 3.7f + (float) i * 0.37f, 1.0f);
            const float ang = (h1 - 0.5f) * 3.6f - 0.25f;            // mostly out to the right and up
            const float dist = (30.0f + 330.0f * h2) * (1.0f - std::pow (1.0f - t, 2.2f));
            const float life = juce::jlimit (0.0f, 1.0f, 1.0f - t * (0.85f + 0.3f * h2));
            const auto at = juce::Point<float> (origin.x + std::cos (ang) * dist, origin.y + std::sin (ang) * dist * 0.55f - 14.0f * t);
            if (! r.expanded (6).contains (at)) continue;
            drawSpark (g, at, 3.0f + 6.0f * h2 * life, juce::Colours::white.withAlpha (0.85f * life));
        }
    }
}

void Dome::paint (juce::Graphics& g)
{
    begin (*this);
    const auto r = getLocalBounds().toFloat().reduced (margin);
    if (quiet)
    {
        g.setColour (finish().pale.withAlpha (! isEnabled() ? 0.3f : down ? 0.28f : hover ? 0.20f : 0.10f)); g.fillRoundedRectangle (r, 5);
        g.setColour (finish().pale.withAlpha (isEnabled() ? 1.0f : 0.4f)); g.setFont (bold (14)); g.drawText (label, r, J::centred);
        return;
    }
    if (icon == Icon::Expand)                      // four corner brackets to grow the lane. When it is big they turn in to the middle, to shrink it back
    {
        const auto ic = colour ? colour() : finish().pale; const auto ce = r.getCentre(); const float s = juce::jmin (r.getWidth(), r.getHeight()) * 0.80f;
        if (hover || down) { g.setColour (ic.withAlpha (down ? 0.20f : 0.12f)); g.fillRoundedRectangle (r, 6); }
        g.setColour (ic.withAlpha (on ? 1.0f : 0.82f));
        const float th = s * 0.10f, leg = s * 0.26f, far = s * 0.46f - th * 0.5f, near = s * 0.16f;
        for (const float dx : { -1.0f, 1.0f })
            for (const float dy : { -1.0f, 1.0f })
            {
                juce::Path t;
                if (! on) { const juce::Point<float> v (ce.x + dx * far, ce.y + dy * far); t.startNewSubPath (v.x - dx * leg, v.y); t.lineTo (v); t.lineTo (v.x, v.y - dy * leg); }          // the corner points out
                else      { const juce::Point<float> v (ce.x + dx * near, ce.y + dy * near); t.startNewSubPath (v.x + dx * leg, v.y); t.lineTo (v); t.lineTo (v.x, v.y + dy * leg); }       // the corner points in
                g.strokePath (t, juce::PathStrokeType (th, juce::PathStrokeType::mitered, juce::PathStrokeType::butt));
            }
        return;
    }
    if (icon == Icon::Headphones)                  // just the icon, no button plate
    {
        const auto ic = finish().pale; const auto ce = r.getCentre(); const float s = juce::jmin (r.getWidth(), r.getHeight()) * 0.82f;
        const float k = s * 0.30f, th = s * 0.085f;
        if (hover || down) { g.setColour (ic.withAlpha (down ? 0.20f : 0.12f)); g.fillRoundedRectangle (r, 6); }
        g.setColour (ic.withAlpha (on ? 0.38f : 0.95f));
        const float top = ce.y - k * 0.95f, cupTop = ce.y + k * 0.05f, cupH = k * 0.95f, cupW = k * 0.52f;
        juce::Path band;
        band.startNewSubPath (ce.x - k, cupTop + cupH * 0.3f); band.lineTo (ce.x - k, ce.y);
        band.addCentredArc (ce.x, ce.y, k, ce.y - top, 0, -1.5708f, 1.5708f, false);
        band.lineTo (ce.x + k, cupTop + cupH * 0.3f);
        g.strokePath (band, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        for (const float sx : { -1.0f, 1.0f })
            g.fillRoundedRectangle (juce::Rectangle<float> (cupW, cupH).withCentre ({ ce.x + sx * (k - cupW * 0.12f), cupTop + cupH * 0.5f }), cupW * 0.42f);
        if (on)
        {
            const float d = k * 1.15f;
            g.setColour (ic); g.drawLine (ce.x - d, ce.y - d * 0.95f, ce.x + d, ce.y + d * 0.95f, th * 0.9f);
        }
        return;
    }
    const auto col = colour ? colour() : finish().accent;
    const bool live = isEnabled();
    dome (g, r, juce::jmin (radius, r.getHeight() / 2), live ? col : finish().lo.interpolatedWith (col, 0.12f), down || on ? 1.0f : 0.0f, on ? 1.0f : (hover && live ? 0.35f : 0.0f));
    g.setColour (inkOn (col).withAlpha (live ? 1.0f : 0.35f));
    if (! live) g.setColour (juce::Colours::white.withAlpha (0.30f));
    auto face = r.translated (0, down || on ? 1.0f : 0.0f);
    if (fun && live)
    {
        const bool stacked = r.getWidth() < 200.0f;
        if (diceOnly) { paintFun (g, face, burst, seed, col, juce::jmin (radius, r.getHeight() / 2), true, true); return; }
        paintFun (g, face, burst, seed, col, juce::jmin (radius, r.getHeight() / 2), stacked);
        if (stacked) face.removeFromTop (face.getHeight() * 0.48f); else face.removeFromLeft (118.0f);
        g.setColour (inkOn (col));
    }
    if (icon != Icon::None) { drawIcon (g, icon, face, on); return; }
    g.setFont (display (fontSize));
    auto lines = juce::StringArray::fromLines (label);
    const float lh = fontSize * 1.02f;
    if (sub.isNotEmpty())
    {
        const bool narrow = face.getWidth() < 200.0f;
        g.drawText (label, face.withTrimmedBottom (narrow ? 20 : 30), J::centred);
        g.setFont (text (narrow ? 12.5f : 15.5f)); g.setColour (inkOn (col).withAlpha (0.78f));
        g.drawText (sub, narrow ? face.withTop (face.getBottom() - 22).withTrimmedBottom (4) : face.withTop (face.getBottom() - 34).withTrimmedBottom (10), J::centred);
        return;
    }
    auto box = face.withSizeKeepingCentre (face.getWidth(), lh * (float) lines.size());
    for (auto& l : lines) g.drawText (l, box.removeFromTop (lh), J::centred);
}

void Rotary::paint (juce::Graphics& g)
{
    begin (*this);
    const int pos = state ? state() : 0;
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    plate (g, r, 9.0f, 1.0f);
    g.setFont (bold (8.5f));
    for (int i = 0; i < 2; ++i)
    {
        g.setColour (finish().pale.withAlpha (i == pos ? 1.0f : 0.5f));
        g.drawText (i == 0 ? left : right, juce::Rectangle<float> (i == 0 ? r.getX() + 6 : r.getX() + r.getWidth() * 0.6f, r.getY() + 6, i == 0 ? r.getWidth() * 0.62f : r.getWidth() * 0.4f - 6, 12), i == 0 ? J::centredLeft : J::centredRight);
    }
    // the slot the switch slides in
    auto slot = juce::Rectangle<float> (r.getX() + 10, r.getCentreY() + 2, r.getWidth() - 20, 22.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff0b0712), 0, slot.getY(), juce::Colour (0xff2a2038), 0, slot.getBottom(), false));
    g.fillRoundedRectangle (slot, 11.0f);
    g.setColour (juce::Colours::white.withAlpha (0.14f)); g.drawRoundedRectangle (slot.expanded (0.5f), 11.0f, 1.0f);
    // the lit half shows which side is on
    const float tw = 38.0f, th = 28.0f;
    const float tx = pos ? slot.getRight() - tw - 2 : slot.getX() + 2;
    auto thumb = juce::Rectangle<float> (tx, slot.getCentreY() - th * 0.5f, tw, th);
    g.setColour (finish().accent.withAlpha (0.35f)); g.fillRoundedRectangle (pos ? juce::Rectangle<float> (slot.getX() + 3, slot.getY() + 3, thumb.getX() - slot.getX() - 2, slot.getHeight() - 6) : juce::Rectangle<float> (thumb.getRight() - 4, slot.getY() + 3, slot.getRight() - thumb.getRight() + 1, slot.getHeight() - 6), 8.0f);
    g.setColour (juce::Colours::black.withAlpha (0.4f)); g.fillRoundedRectangle (thumb.translated (1.5f, 3.0f).expanded (1.0f), 8.0f);
    g.setGradientFill (juce::ColourGradient (finish().pale.interpolatedWith (juce::Colours::white, 0.35f), thumb.getX(), thumb.getY(), finish().hi.interpolatedWith (finish().pale, 0.3f), thumb.getX(), thumb.getBottom(), false));
    g.fillRoundedRectangle (thumb, 7.0f);
    g.setColour (finish().deep); g.drawRoundedRectangle (thumb, 7.0f, 1.0f);
    for (int k = -2; k <= 2; ++k)
    {
        const float x = thumb.getCentreX() + k * 5.0f;
        g.setColour (finish().deep.withAlpha (0.6f)); g.drawLine (x, thumb.getY() + 6, x, thumb.getBottom() - 6, 1.4f);
        g.setColour (juce::Colours::white.withAlpha (0.6f)); g.drawLine (x + 1.2f, thumb.getY() + 6, x + 1.2f, thumb.getBottom() - 6, 1.0f);
    }
    g.setColour (juce::Colours::white.withAlpha (0.5f)); g.drawLine (thumb.getX() + 6, thumb.getY() + 1.5f, thumb.getRight() - 6, thumb.getY() + 1.5f, 1.5f);
}

void Lamp::paint (juce::Graphics& g)
{
    begin (*this);
    const bool on = state && state();
    auto r = getLocalBounds().toFloat();
    if (padlock)
    {
        const auto cell = r.removeFromLeft (30.0f); const auto ce = cell.getCentre();
        const auto tint = tintOf ? tintOf() : finish().accent;
        const auto col = on ? tint.interpolatedWith (juce::Colours::white, 0.2f) : tint.withAlpha (hover ? 0.95f : 0.62f);
        if (on) { g.setGradientFill (juce::ColourGradient (tint.withAlpha (0.45f), ce, tint.withAlpha (0.0f), ce.translated (17, 0), true)); g.fillEllipse (ce.x - 17, ce.y - 17, 34, 34); }
        const float bw = 15.0f, bh = 11.0f;
        const juce::Rectangle<float> body (ce.x - bw * 0.5f, ce.y - 1.0f, bw, bh);
        g.setColour (col);
        juce::Path sh;                                                  // the loop: down over both sides when shut, lifted and swung aside when open
        const float sw = 9.0f, top = ce.y - 8.0f;
        if (on) { sh.startNewSubPath (ce.x - sw * 0.5f, ce.y - 0.5f); sh.lineTo (ce.x - sw * 0.5f, top + 4); sh.addCentredArc (ce.x, top + 4, sw * 0.5f, 4.0f, 0, -1.5708f, 1.5708f, false); sh.lineTo (ce.x + sw * 0.5f, ce.y - 0.5f); }
        else    { sh.startNewSubPath (ce.x - sw * 0.5f, ce.y - 0.5f); sh.lineTo (ce.x - sw * 0.5f, top + 1); sh.addCentredArc (ce.x, top + 1, sw * 0.5f, 4.0f, 0, -1.5708f, 1.5708f, false); sh.lineTo (ce.x + sw * 0.5f, top - 1.0f); }
        g.strokePath (sh, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.fillRoundedRectangle (body, 2.5f);
        g.setColour (inkOn (col).withAlpha (0.85f)); g.fillEllipse (ce.x - 1.6f, body.getY() + 3.0f, 3.2f, 3.2f); g.fillRect (ce.x - 0.7f, body.getY() + 5.5f, 1.4f, 3.0f);
        engrave (g, label, r, text (14.5f), J::centredLeft, hover ? 1.0f : on ? 0.96f : 0.72f);
        return;
    }
    auto l = r.removeFromLeft (30.0f).withSizeKeepingCentre (15, 15);
    if (on) { g.setGradientFill (juce::ColourGradient (finish().accent.withAlpha (0.55f), l.getCentre(), finish().accent.withAlpha (0.0f), l.getCentre().translated (15, 0), true)); g.fillEllipse (l.expanded (9)); }
    dome (g, l, 7.5f, on ? finish().accent.interpolatedWith (juce::Colours::white, 0.35f) : finish().deep.brighter (0.25f), 0, on ? 1.0f : 0.0f, 6.0f);
    engrave (g, label, r, text (14.5f), J::centredLeft, hover ? 1.0f : on ? 0.96f : 0.72f);
}

void Field::paint (juce::Graphics& g)
{
    begin (*this);
    auto r = getLocalBounds().toFloat().reduced (4.0f);
    slotField (g, r, big ? 8.0f : 6.0f, hover || open);
    if (big)
    {
        g.setColour (juce::Colours::white);
        musicIn (g, display (size), value ? value() : juce::String(), r.reduced (44, 0), J::centred);
        juce::Path q; const juce::Point<float> c (r.getRight() - 28, r.getCentreY());
        q.startNewSubPath (c.x - 7, c.y - 3); q.lineTo (c.x, c.y + 4); q.lineTo (c.x + 7, c.y - 3);
        g.setColour (finish().accent); g.strokePath (q, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        return;
    }
    auto in = r.reduced (12, 0);
    auto arrow = in.removeFromRight (10);
    in.removeFromRight (4);
    if (caption.isNotEmpty())
    {
        g.setColour (juce::Colours::white.withAlpha (dim ? 0.3f : 0.66f));
        const auto f = text (size * 0.88f);
        const float w = musicWidth (f, caption);
        musicIn (g, f, caption, in.removeFromLeft (w + 8), J::centredLeft);
    }
    g.setColour (juce::Colours::white.withAlpha (dim ? 0.4f : 1.0f));
    musicIn (g, bold (size), value ? value() : juce::String(), in, J::centredLeft);
    juce::Path p; const auto ce = arrow.getCentre();
    p.startNewSubPath (ce.x - 4, ce.y - 2); p.lineTo (ce.x, ce.y + 2.5f); p.lineTo (ce.x + 4, ce.y - 2);
    g.setColour (finish().accent);
    g.strokePath (p, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}
void Field::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    const auto now = juce::Time::getMillisecondCounter();
    if (! onStep || std::abs (w.deltaY) < 0.01f || now - lastStep < 90) return;
    lastStep = now;
    onStep (w.deltaY > 0 ? -1 : 1);
    repaint();
}

// ======================================================================= knob
Knob::Knob (MelodyRipperProcessor& p, const char* id, juce::String n, std::function<juce::String (int)> f)
    : proc (p), prm (p.apvts.getParameter (id)), name (std::move (n)), format (std::move (f)) {}
void Knob::refresh() { if (! juce::approximatelyEqual (prm->getValue(), shown)) { shown = prm->getValue(); repaint(); } }
void Knob::mouseDown (const juce::MouseEvent&) { proc.pushUndo(); dragging = true; startValue = prm->getValue(); prm->beginChangeGesture(); repaint(); }
void Knob::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging) return;
    const float px = (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY());
    prm->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, startValue + px / (e.mods.isShiftDown() ? 700.0f : 170.0f)));
    refresh();
}
void Knob::mouseUp (const juce::MouseEvent&) { if (dragging) prm->endChangeGesture(); dragging = false; repaint(); }
void Knob::mouseDoubleClick (const juce::MouseEvent&) { prm->setValueNotifyingHost (prm->getDefaultValue()); refresh(); }
void Knob::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    const auto now = juce::Time::getMillisecondCounter();
    if (now - lastWheel > 900) { proc.pushUndo(); wheelAcc = 0; }
    lastWheel = now;
    const auto& range = prm->getNormalisableRange();
    const float steps = range.end - range.start;
    wheelAcc += w.deltaY * juce::jmax (4.0f, steps * 0.18f);
    const float whole = std::trunc (wheelAcc);
    if (whole == 0.0f) return;
    wheelAcc -= whole;
    prm->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, prm->getValue() + whole / steps));
    refresh();
}
void Knob::paint (juce::Graphics& g)
{
    begin (*this);
    const float v = prm->getValue();
    const auto b = getLocalBounds().toFloat();
    const float R = 23.0f;
    const juce::Point<float> ce (b.getCentreX(), 38.0f);
    constexpr float a0 = -2.35f, a1 = 2.35f;

    for (int i = 0; i <= 12; ++i)         // a row of tiny lamps instead of a ring
    {
        const float t = (float) i / 12.0f, a = a0 + t * (a1 - a0);
        const auto p = ce.getPointOnCircumference (R + 8.5f, a);
        const bool lit = t <= v + 0.004f;
        g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillEllipse (juce::Rectangle<float> (6.2f, 6.2f).withCentre (p.translated (0, -0.6f)));
        g.setColour (lit ? finish().accent.interpolatedWith (juce::Colours::white, 0.45f) : finish().deep.withAlpha (0.8f));
        g.fillEllipse (juce::Rectangle<float> (4.8f, 4.8f).withCentre (p));
    }
    knob (g, ce, R);
    const float a = a0 + v * (a1 - a0);
    const auto p1 = ce.getPointOnCircumference (R * 0.26f, a), p2 = ce.getPointOnCircumference (R * 0.64f, a);
    g.setColour (juce::Colours::black.withAlpha (0.45f)); g.drawLine ({ p1.translated (0, 1.2f), p2.translated (0, 1.2f) }, 4.2f);
    g.setColour (finish().pale); g.drawLine ({ p1, p2 }, 3.6f);

    const auto lab = juce::Rectangle<float> (b.getX(), 72.0f, b.getWidth(), 18.0f);
    if (hover || dragging) engrave (g, format ((int) std::lround (prm->convertFrom0to1 (v))), lab, bold (14.5f), J::centred);
    else                   engrave (g, name, lab, text (14.5f), J::centred, 0.92f);
}

void LaneVol::paint (juce::Graphics& g)
{
    begin (*this);
    if (prm == nullptr) return;
    const float v = prm->getValue();
    const auto b = getLocalBounds().toFloat();
    const float cy = b.getCentreY(), x0 = 12.0f, x1 = b.getWidth() - 12.0f, tx = x0 + v * (x1 - x0);
    const juce::Rectangle<float> groove (x0, cy - 4.0f, x1 - x0, 8.0f);
    g.setColour (juce::Colours::black.withAlpha (0.45f)); g.fillRoundedRectangle (groove.expanded (1.5f), 5.0f);
    g.setColour (finish().deep); g.fillRoundedRectangle (groove, 4.0f);
    g.setColour (finish().accent.interpolatedWith (juce::Colours::white, 0.2f)); g.fillRoundedRectangle (groove.withRight (tx), 4.0f);
    knob (g, { tx, cy }, 9.0f);
    if (hover) engrave (g, juce::String (juce::roundToInt (prm->convertFrom0to1 (v))) + "%", b.withTrimmedLeft (b.getWidth() * 0.45f).withTop (b.getY() - 12.0f).withHeight (13.0f), text (11.5f), J::centredRight, 0.95f);
}

// ==================================================================== choices
void Segment::tick (float dt)
{
    const float want = (float) (current ? current() : 0);
    if (at < 0) at = want;
    if (std::abs (at - want) < 0.002f) { if (! juce::approximatelyEqual (at, want)) { at = want; repaint(); } return; }
    at += (want - at) * juce::jmin (1.0f, dt * 16.0f);
    repaint();
}
void Segment::paint (juce::Graphics& g)
{
    begin (*this);
    auto r = getLocalBounds().toFloat().reduced (4);
    slotField (g, r, 7, false);
    r = r.reduced (3);
    const float w = r.getWidth() / (float) juce::jmax (1, options.size());
    const float p = at < 0 ? (float) (current ? current() : 0) : at;
    const auto plate = juce::Rectangle<float> (r.getX() + p * w, r.getY(), w, r.getHeight()).reduced (1);
    dome (g, plate, 5, dim ? finish().hi : finish().accent, 0, 0);
    for (int i = 0; i < options.size(); ++i)
    {
        const bool on = std::abs ((float) i - p) < 0.5f;
        g.setColour ((on ? inkOn (dim ? finish().hi : finish().accent) : finish().pale.withAlpha (0.82f)).withMultipliedAlpha (dim ? 0.45f : 1.0f));
        g.setFont (on ? bold (size) : text (size));
        g.drawText (options[i], juce::Rectangle<float> (r.getX() + (float) i * w, r.getY(), w, r.getHeight()), J::centred);
    }
}

juce::Rectangle<float> Mixer::cell (int i) const
{
    const auto r = getLocalBounds().toFloat().reduced (7);
    const float w = r.getWidth() / 3.62f;
    return juce::Rectangle<float> (r.getX() + (float) i * w, r.getY(), i == 3 ? r.getWidth() - 3 * w : w, r.getHeight()).reduced (2, 1);
}
juce::Rectangle<float> Mixer::speaker (int i) const { const auto c = cell (i); return juce::Rectangle<float> (26, 26).withCentre ({ c.getX() + 22, c.getCentreY() }); }
int Mixer::at (juce::Point<float> p) const
{
    for (int i = 0; i < 4; ++i) if (cell (i).expanded (2, 6).contains (p)) return i < 3 && p.x < speaker (i).getRight() + 2 ? i + 10 : i;
    return -1;
}
juce::String Mixer::hint() const
{
    static const char* n[] = { "chords", "melody", "bass" };
    if (hot == 3) return "Hear everything";
    if (hot >= 10) return juce::String ("Click to add the ") + n[hot - 10] + " to the mix, right-click to take it out. Hold and drag, or scroll, to set how loud it is";
    if (hot >= 0) return juce::String ("Click to add the ") + n[hot] + " to the mix, right-click to take it out";
    return "What you hear, spin and rip";
}
void Mixer::mouseUp (const juce::MouseEvent& e)
{
    const int was = pressed; pressed = -1;
    if (fade >= 0) { param (fade)->endChangeGesture(); fade = -1; if (onFade) onFade(); repaint(); return; }
    const int i = at (e.position), now = proc.parts();
    if (i < 0 || i != was || ! onPick) return;
    const int next = i == 3 ? (int) MelodyRipperProcessor::All : now | (1 << (i % 10));      // a click on a name or its speaker adds that part
    if (next != 0 && next != now) onPick (next);             // something always stays on
    repaint();
}
juce::RangedAudioParameter* Mixer::param (int part) const { static const char* ids[] = { "chordvol", "melvol", "bassvol" }; return proc.apvts.getParameter (ids[part]); }
void Mixer::setLevel (int part, float v)
{
    auto* p = param (part);
    const float want = p->convertTo0to1 (juce::jlimit (0.0f, 125.0f, std::abs (v - 100.0f) < 3.0f ? 100.0f : v));       // settles on 100
    if (! juce::approximatelyEqual (want, p->getValue())) p->setValueNotifyingHost (want);
}
void Mixer::mouseDown (const juce::MouseEvent& e)
{
    pressed = at (e.position); held = 0; downY = e.position.y;
    if (pressed < 0 || pressed == 3) return;
    if (e.mods.isPopupMenu())          // right-click takes the part out of the mix and greys it, on the name or the speaker
    {
        const int now = proc.parts(), next = now & ~(1 << (pressed % 10));
        if (next != 0 && next != now && onPick) onPick (next);
        pressed = -1; repaint(); return;
    }
    if (pressed >= 10) from = (float) proc.level (pressed - 10);
}
void Mixer::mouseDrag (const juce::MouseEvent& e)
{
    if (pressed < 10) return;
    if (fade < 0 && std::abs (e.position.y - downY) > 4) held = 1;
    if (fade < 0 && held >= 1) tick (0);
    if (fade >= 0) setLevel (fade, from + (downY - e.position.y) * 0.9f);
}
void Mixer::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const int i = at (e.position);
    if (i < 0 || i == 3) return;
    wheelUp += w.deltaY * 20.0f;
    const float whole = std::trunc (wheelUp);
    if (whole != 0) { wheelUp -= whole; auto* p = param (i % 10); p->setValueNotifyingHost (p->convertTo0to1 (juce::jlimit (0.0f, 125.0f, (float) proc.level (i % 10) + whole))); }
}
void Mixer::tick (float dt)
{
    if (pressed >= 10 && fade < 0 && (held += dt) >= 0.22f)
    {
        fade = pressed - 10;
        param (fade)->beginChangeGesture();
        if (onFade) onFade();
        repaint();
    }
    const int now = proc.level (0) * 40000 + proc.level (1) * 200 + proc.level (2);
    if (now != shownLevels) { shownLevels = now; repaint(); if (fade >= 0 && onFade) onFade(); }
}
void Fader::paint (juce::Graphics& g)
{
    begin (*this);
    const auto r = getLocalBounds().toFloat().reduced (16, 12);
    plate (g, r, 10, 1.0f);
    const float v = (float) proc.level (part) / 125.0f;
    const auto track = juce::Rectangle<float> (r.getCentreX() - 5, r.getY() + 18, 10, r.getHeight() - 56);
    slotField (g, track, 5, false);
    const float y = track.getBottom() - v * track.getHeight();
    g.setColour (finish().accent); g.fillRoundedRectangle (track.withTop (y).reduced (2, 1), 3);
    g.setColour (finish().pale.withAlpha (0.5f)); g.fillRect (track.getX() - 8, track.getBottom() - 0.8f * track.getHeight(), 5.0f, 1.5f);      // 100%
    dome (g, juce::Rectangle<float> (34, 16).withCentre ({ r.getCentreX(), y }), 5, finish().accent, 0, 0);
    g.setColour (finish().pale); g.setFont (bold (16)); g.drawText (juce::String (proc.level (part)) + "%", r.withTop (r.getBottom() - 32), J::centred);
}
void Mixer::paint (juce::Graphics& g)
{
    begin (*this);
    slotField (g, getLocalBounds().toFloat().reduced (4), 7, false);
    static const char* names[] = { "Chords", "Melody", "Bass", "All" };
    const int now = proc.parts();
    for (int i = 0; i < 4; ++i)
    {
        const auto c = cell (i);
        const bool on = i == 3 ? now == MelodyRipperProcessor::All : (now >> i) & 1;
        if (on) dome (g, c, 5, finish().accent, 0, 0);
        else if (hot == i) { g.setColour (finish().pale.withAlpha (0.10f)); g.fillRoundedRectangle (c, 5); }
        const auto col = on ? inkOn (finish().accent) : finish().pale.withAlpha (0.80f);
        auto words = c;
        if (i < 3)
        {
            const auto k = speaker (i); const auto o = k.getCentre();
            g.setColour (on ? ink.withAlpha (hot == i + 10 ? 0.30f : 0.16f) : finish().pale.withAlpha (hot == i + 10 ? 0.34f : 0.14f)); g.fillEllipse (k);
            const float a0 = -2.5f, lev = juce::jmin (1.0f, (float) proc.level (i) / 125.0f);          // its level, as a ring around it
            juce::Path ring; ring.addCentredArc (o.x, o.y, 15.2f, 15.2f, 0, a0, -a0, true);
            g.setColour (on ? ink.withAlpha (0.16f) : finish().pale.withAlpha (0.14f)); g.strokePath (ring, juce::PathStrokeType (2.4f));
            if (lev > 0.01f) { ring.clear(); ring.addCentredArc (o.x, o.y, 15.2f, 15.2f, 0, a0, a0 - 2 * a0 * lev, true); g.setColour (on ? ink.withAlpha (0.75f) : finish().accent.withAlpha (0.6f)); g.strokePath (ring, juce::PathStrokeType (2.4f)); }
            juce::Path p;                                     // a speaker, with sound coming out of it or crossed out
            p.addRectangle (o.x - 7.5f, o.y - 2.6f, 4.0f, 5.2f);
            p.addTriangle (o.x - 5.5f, o.y, o.x + 0.2f, o.y - 6.2f, o.x + 0.2f, o.y + 6.2f); p.setUsingNonZeroWinding (true);
            g.setColour (on ? ink : finish().pale.withAlpha (0.85f)); g.fillPath (p);
            juce::Path q; const juce::PathStrokeType pen (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
            if (on) { q.addCentredArc (o.x + 1, o.y, 3.4f, 3.4f, 0, 0.75f, 2.4f, true); q.addCentredArc (o.x + 1, o.y, 7.0f, 7.0f, 0, 0.75f, 2.4f, true); }
            else    { q.startNewSubPath (o.x + 3, o.y - 2.8f); q.lineTo (o.x + 8.6f, o.y + 2.8f); q.startNewSubPath (o.x + 8.6f, o.y - 2.8f); q.lineTo (o.x + 3, o.y + 2.8f); }
            g.strokePath (q, pen);
            words = c.withLeft (k.getRight() + 4).withTrimmedRight (3);
        }
        g.setColour (col); g.setFont (on ? bold (17) : text (17));
        g.drawText (names[i], words, J::centred);
    }
}

const int Tiles::order[16] = { 0, 10, 2, 3, 4, 5, 6, 8, 7, 9, 11, 12, 13, 14, 15, 16 };      // Strum is a pair of knobs now, so it has no tile
juce::String Tiles::hint() const
{
    static const char* h[] = { "Hold each chord", "Strum the notes, low to high", "Repeat the chord in time", "Play between the beats", "Short hits", "The 3-3-2 bounce",
                               "One note at a time, climbing", "One note at a time, up then down", "One note at a time, falling", "Rolling between low and high notes", "Guitar strumming, down and up", "One note at a time, in a surprising order",
                               "Reggaeton: the dembow stabs", "Bossa nova comping", "Country: the bass note, then the chord", "Funk: tight sixteenth stabs", "Travis picking: a steady bass under a rolling top" };
    static const char* b[] = { "The line a bass player would choose for this genre", "One long note per chord", "Root, then fifth", "Root and octave", "Steady eighths", "Between the beats", "The 3-3-2 bounce", "A step on every beat", "Slides between notes" };
    if (bass()) return hot >= 0 ? b[juce::jmin (hot, 8)] : "How the bass is played";
    return hot >= 0 ? h[order[hot]] : "How the chords are played";
}
void Tiles::mouseUp (const juce::MouseEvent& e)
{
    if (bass()) proc.choose ("bassfeel", at (e.x, e.y));
    else        proc.choose ("chordstyle", order[at (e.x, e.y)]);
    if (! proc.hostPlaying.load() && ! proc.running.load()) proc.previewOn = true;
    repaint();
    if (onPicked) onPicked();
}
void Tiles::paint (juce::Graphics& g)
{
    begin (*this);
    if (popup)
    {
        const auto card = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (finish().deep); g.fillRoundedRectangle (card, 10.0f);
        g.setColour (finish().accent.withAlpha (0.6f)); g.drawRoundedRectangle (card, 10.0f, 1.6f);
    }
    const float w = (float) getWidth() / (float) cols(), h = (float) getHeight() / (float) rows();
    const bool low = bass();
    const int now = proc.param (low ? "bassfeel" : "chordstyle");
    static Clip clip;                                        // message thread only
    for (int i = 0; i < count(); ++i)
    {
        const int id = low ? i : order[i];
        const bool on = id == now;
        const float cx = (float) (i % cols()) * w, cy = (float) (i / cols()) * h;
        const auto r = juce::Rectangle<float> (cx, cy, w, h - 20).reduced (4, 4);
        if (on) dome (g, r, 6, finish().accent, 0, 0);
        else slotField (g, r, 6, i == hot);

        GenSettings s; s.chordStyle = low ? 0 : id; s.genre = proc.param ("genre"); s.bassFeel = id; s.bassLine = low; s.rate = proc.param ("rate"); s.bass = false; s.seed = 3;
        clip.numProg = 1; clip.beats = 4; clip.prog[0] = { 0, 0, 0, theory::chordMask (0, 0), 0, 4 };
        voiceChords (s, clip);
        if (low) { clip.numChords = clip.numBass; for (int k = 0; k < clip.numBass; ++k) clip.chords[(size_t) k] = clip.bass[(size_t) k]; }
        int lo = 127, hi = 0;
        for (int k = 0; k < clip.numChords; ++k) { lo = juce::jmin (lo, clip.chords[(size_t) k].pitch); hi = juce::jmax (hi, clip.chords[(size_t) k].pitch); }
        const auto pic = r.reduced (9, 11);
        g.setColour (on ? inkOn (finish().accent) : finish().accent.withAlpha (i == hot ? 1.0f : 0.85f));
        for (int k = 0; k < clip.numChords; ++k)
        {
            const auto& n = clip.chords[(size_t) k];
            const float y = pic.getBottom() - 3.4f - (float) (n.pitch - lo) / (float) juce::jmax (1, hi - lo) * (pic.getHeight() - 3.4f);
            const float x = pic.getX() + juce::jmin (3.0f, (float) n.start * (! low && id == 1 ? 9.0f : 1.0f)) / 4.0f * pic.getWidth();
            g.fillRoundedRectangle (x, y, juce::jmin (pic.getRight() - x, juce::jmax (1.8f, (float) n.length / 4.0f * pic.getWidth() - 0.9f)), 3.4f, 1.1f);
        }
        g.setColour (finish().pale.withAlpha (on ? 1.0f : 0.84f)); g.setFont (on ? bold (13) : text (13));
        g.drawText (low ? bassFeels()[i] : chordStyles()[id], juce::Rectangle<float> (cx, cy + h - 19, w, 18), J::centred);
    }
}

// ===================================================================== ticket
bool Ticket::tick (float dt)
{
    const float wantLift = hover && feed >= 1.0f ? 1.0f : 0.0f, f0 = feed, l0 = lift;
    feed = juce::jmin (1.0f, feed + dt * 2.4f);
    lift += (wantLift - lift) * juce::jmin (1.0f, dt * 14.0f);
    const bool moved = std::abs (f0 - feed) > 1e-4f || std::abs (l0 - lift) > 1e-3f;
    if (moved) repaint();
    return moved;
}

void Ticket::mouseDrag (const juce::MouseEvent& e)
{
    if (started || e.getDistanceFromDragStart() < 6 || ! makeFile) return;
    started = true;
    const auto f = makeFile();
    if (! f.existsAsFile()) return;
    feed = 0.0f;
    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
}

void Ticket::paint (juce::Graphics& g)
{
    begin (*this);
    // A slim plate. It sinks away when you pull it out, then slides back ready for the next one.
    const float ease = 1.0f - std::pow (1.0f - feed, 3.0f);
    auto r = getLocalBounds().toFloat().reduced (10).translated (0, -2.0f * lift);
    juce::Path slot; slot.addRoundedRectangle (getLocalBounds().toFloat().reduced (10), 8);
    g.setColour (finish().deep.withAlpha (0.55f)); g.fillPath (slot);
    if (ease < 0.02f) return;
    g.setOpacity (1);
    r = r.translated (0, (1.0f - ease) * 10.0f);
    dome (g, r, 8, finish().lo.interpolatedWith (finish().hi, 0.55f + 0.25f * lift), 1.0f - ease, 0);
    g.setColour (finish().pale.withAlpha (ease));
    g.setFont (display (labelSize)); g.drawText (label, r.withTrimmedBottom (r.getHeight() * 0.36f).translated (0, 4), J::centred);
    g.setColour (finish().accent.withAlpha (ease));
    g.setFont (text (subSize)); g.drawText (sub, r.withTrimmedTop (r.getHeight() * 0.54f).translated (0, -4), J::centred);
}

void WelcomeTip::paint (juce::Graphics& g)
{
    begin (*this);
    const auto r = getLocalBounds().toFloat().reduced (6.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (r.translated (0, 3.0f), 12.0f);
    g.setColour (finish().deep.withAlpha (0.97f)); g.fillRoundedRectangle (r, 12.0f);
    g.setColour (finish().accent.withAlpha (0.8f)); g.drawRoundedRectangle (r.reduced (0.75f), 12.0f, 1.5f);
    auto t = r.reduced (22.0f, 14.0f);
    g.setColour (finish().pale); g.setFont (display (22)); g.drawText ("Start here", t.removeFromTop (30.0f), juce::Justification::centredLeft);
    g.setFont (bold (15.5f)); g.setColour (finish().pale.withAlpha (0.92f));
    g.drawFittedText ("1. Pick a genre and press Spin.\n2. Press play to hear it.\n3. Drag Rip all (the MIDI) into your synth's piano roll in FL.\nThe ? button has the full guide.", t.removeFromTop (92.0f).toNearestInt(), juce::Justification::topLeft, 5);
    g.setFont (bold (12.5f)); g.setColour (finish().pale.withAlpha (0.55f)); g.drawText ("Click to close. This only shows once.", t, juce::Justification::bottomRight);
}
