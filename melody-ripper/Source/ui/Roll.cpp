#include "Roll.h"
#include <map>
#include <set>
#include <optional>
#include <cmath>
using namespace look;
using J = juce::Justification;

static bool blackKey (int p) { const int c = p % 12; return c == 1 || c == 3 || c == 6 || c == 8 || c == 10; }

// ==================================================================== geometry
std::array<float, 3> Roll::wantShare() const
{
    if (customFor == proc.shownParts()) return custom;                       // the lanes were sized by hand
    switch (proc.shownParts())
    {
        case Parts::Melody:                 return { 1.0f, 0, 0 };            // the melody has the page to itself
        case Parts::Chords | Parts::Melody: return { 0.56f, 0.44f, 0 };
        case Parts::Bass:                   return { 0, 0, 1 };
        case Parts::Chords | Parts::Bass:   return { 0, 0.60f, 0.40f };
        case Parts::Melody | Parts::Bass:   return { 0.64f, 0, 0.36f };
        case Parts::All:                    return { 0.46f, 0.28f, 0.26f };
        default:                            return { 0, 1, 0 };
    }
}
Roll::Lane Roll::lane (int i) const
{
    const float root = i == 1 && strip() ? rootH + 4 : 0.0f;
    return { { (float) gutter, laneTop (i) + header, (float) (getWidth() - gutter), juce::jmax (1.0f, laneHeight (i) - header - root - 4) },
             i == 0 ? mLow : i == 1 ? cLow : bLow, i == 0 ? mHigh : i == 1 ? cHigh : bHigh };
}

juce::Rectangle<float> Roll::noteBounds (const Note& n, const Lane& l) const
{
    const float h = juce::jlimit (9.0f, 18.0f, l.row() - 1.0f), y = l.y (n.pitch) + l.row() * 0.5f;
    const float x1 = xAt (n.start), x2 = juce::jmax (x1 + 8.0f, xAt (n.start + n.length) - 1.5f);
    return { x1, y - h / 2, x2 - x1, h };
}
juce::Rectangle<float> Roll::chordBounds (const Note& n, const Lane& l, int gap) const
{
    const float x1 = xAt (n.start) + 1.5f, x2 = juce::jmax (x1 + 5.0f, xAt (n.start + n.length) - 0.5f);
    if (n.pitch < 48 && strip()) return { x1, laneTop (2) - rootH - 3, x2 - x1, rootH };
    const float h = juce::jlimit (6.0f, 22.0f, l.row() * (float) gap - 1.5f), y = l.y (n.pitch) + l.row() * 0.5f;
    return { x1, y - h / 2, x2 - x1, h };
}
juce::Rectangle<float> Roll::bassBounds (const Note& n, const Lane& l) const
{
    const float x1 = xAt (n.start) + 1.5f, x2 = juce::jmax (x1 + 5.0f, xAt (n.start + n.length) - 0.5f), h = juce::jlimit (11.0f, 22.0f, l.row());
    return { x1, l.y (n.pitch) + l.row() * 0.5f - h / 2, x2 - x1, h };
}
juce::Rectangle<float> Roll::marked() const
{
    auto a = ghost;
    if (hotChord >= 0 && hotChord < (int) chords.size()) a = a.getUnion (chordBounds (chords[(size_t) hotChord], chordLane(), gaps[(size_t) hotChord]));
    if (hotLow >= 0 && hotLow < (int) low.size())        a = a.getUnion (bassBounds (low[(size_t) hotLow], bassLane()));
    if (hotNote >= 0 && hotNote < (int) notes.size())    a = a.isEmpty() ? noteBounds (notes[(size_t) hotNote], melodyLane()) : a.getUnion (noteBounds (notes[(size_t) hotNote], melodyLane()));
    return a;
}
int Roll::hit (juce::Point<float> p) const
{
    if (! open (0)) return -1;
    const auto l = melodyLane();
    for (int i = (int) notes.size() - 1; i >= 0; --i) if (noteBounds (notes[(size_t) i], l).expanded (1.5f, 1.5f).contains (p)) return i;
    return -1;
}
int Roll::chordHit (juce::Point<float> p) const
{
    if (! open (1)) return -1;
    const auto l = chordLane();
    for (int i = 0; i < (int) chords.size(); ++i) if (chordBounds (chords[(size_t) i], l, gaps[(size_t) i]).contains (p)) return i;
    return -1;
}

int Roll::bassHit (juce::Point<float> p) const
{
    if (! open (2)) return -1;
    const auto l = bassLane();
    for (int i = (int) low.size() - 1; i >= 0; --i) if (bassBounds (low[(size_t) i], l).expanded (0, 2).contains (p)) return i;
    return -1;
}
juce::Rectangle<float> Roll::blockBounds (int i, bool bass) const { return bass ? bassBounds (low[(size_t) i], bassLane()) : chordBounds (chords[(size_t) i], chordLane(), gaps[(size_t) i]); }
bool Roll::byHand (int i, bool bass) const { return i >= 0 && i < (int) view.slots.size() && (bass ? view.slots[(size_t) i].bassByHand : ! view.slots[(size_t) i].chordHand.empty()); }

void Roll::computeRange (bool keepView)
{
    const int oldBL = bLow, oldBH = bHigh;
    const int oldLow = cLow, oldHigh = cHigh;
    const int base = 12 * proc.param ("lowoct");
    int lo = notes.empty() ? base : 127, hi = notes.empty() ? base + 14 : 0;
    for (const auto& n : notes) { lo = juce::jmin (lo, n.pitch); hi = juce::jmax (hi, n.pitch); }
    lo = juce::jmax (0, lo - 3); hi = juce::jmin (127, hi + 3);
    while (hi - lo < 17) { if (hi < 127) ++hi; if (lo > 0 && hi - lo < 17) --lo; }
    mLow = lo; mHigh = hi;
    if (open (0) && ! open (1) && ! open (2)) { mLow = juce::jmin (mLow, 36); mHigh = juce::jmax (mHigh, 96); }       // the melody on its own gets the whole keyboard

    lo = 127; hi = 0;
    gaps.assign (chords.size(), 3);
    const bool bass = strip();
    for (const auto& n : chords) if (! bass || n.pitch >= 48) { lo = juce::jmin (lo, n.pitch); hi = juce::jmax (hi, n.pitch); }
    if (hi < lo) { lo = 52; hi = 68; }
    for (size_t i = 0; i < chords.size(); ++i)                  // closest two notes that sound together
        for (size_t j = i + 1; j < chords.size() && j < i + 8; ++j)
            if (chords[j].start < chords[i].start + chords[i].length && chords[i].pitch != chords[j].pitch && (! bass || juce::jmin (chords[i].pitch, chords[j].pitch) >= 48))
            {
                const int d = std::abs (chords[i].pitch - chords[j].pitch);
                gaps[i] = juce::jmin (gaps[i], d); gaps[j] = juce::jmin (gaps[j], d);
            }
    int bl = 127, bh = 0;
    for (const auto& n : low) { bl = juce::jmin (bl, n.pitch); bh = juce::jmax (bh, n.pitch); }
    if (bh < bl) { bl = 30; bh = 42; }
    bLow = bl - 2; bHigh = bh + 2;
    while (bHigh - bLow < 13) { ++bHigh; if (bHigh - bLow < 13) --bLow; }
    if (keepView) { bLow = juce::jmin (oldBL, bl); bHigh = juce::jmax (oldBH, bh); }

    cLow = lo - 2; cHigh = hi + 2;                              // a little room to move notes into
    while (cHigh - cLow < 16) { ++cHigh; if (cHigh - cLow < 16) --cLow; }
    if (keepView) { cLow = juce::jmin (oldLow, lo); cHigh = juce::jmax (oldHigh, hi); }
    if (single() && open (1)) { cLow = juce::jmin (cLow, lo - 9); cHigh = juce::jmax (cHigh, hi + 9); while (cHigh - cLow < 30) { ++cHigh; --cLow; } }          // a chords lane that fills the roll gets room to move around in
    if (single() && open (2)) { bLow = juce::jmin (bLow, bl - 7); bHigh = juce::jmax (bHigh, bh + 7); while (bHigh - bLow < 26) { ++bHigh; --bLow; } }
    cLow = juce::jmax (0, cLow); bLow = juce::jmax (0, bLow); cHigh = juce::jmin (127, cHigh); bHigh = juce::jmin (127, bHigh);
}

void Roll::update (const View& v, bool spinChords, bool spinMelody)
{
    if (grabbed >= 0 || mode == Mode::Erase) return;
    const bool holding = mode == Mode::Chord || mode == Mode::HandMove || mode == Mode::HandStretch;
    if (spinChords) { oldChords = chords; oldLow = low; rollC = 0; }
    if (spinMelody) { oldNotes = notes; rollM = 0; if (! barsOnly) animA = animB = -1; barsOnly = false; }
    view = v;
    notes.assign (v.clip.melody.begin(), v.clip.melody.begin() + v.clip.numMelody);
    while (! notes.empty() && notes.back().start >= v.clip.beats) notes.pop_back();
    chords.assign (v.clip.chords.begin(), v.clip.chords.begin() + v.clip.numChords);
    low.assign (v.clip.bass.begin(), v.clip.bass.begin() + v.clip.numBass);
    computeRange (holding);
    clampView();
    if (selB >= (int) std::ceil (v.clip.beats / 4.0 - 1e-6)) { selA = selB = -1; if (onSelection) onSelection(); }
    hotChord = hotLow = -1; ghost = {};
    if (! started) { started = true; share = wantShare(); }
    hotNote = -1; dirty = true;

    // the rows behind only need drawing again if the key, the scale, the range or the chords under them changed
    juce::uint64 k = 14695981039346656037ULL;
    auto eat = [&k] (double x) { k = (k ^ (juce::uint64) juce::roundToInt (x * 16)) * 1099511628211ULL; };
    for (int x : { v.key, v.scaleMask, v.minorKey ? 1 : 0, mLow, mHigh, cLow, cHigh, bLow, bHigh, strip() ? 1 : 0, v.clip.numProg }) eat (x);
    eat (v.clip.beats); eat (vStart); eat (vSpan);
    for (int i = 0; i < v.clip.numProg; ++i) { const auto& c = v.clip.prog[(size_t) i]; eat (c.mask); eat (c.root); eat (c.start); }
    if (k != bedKey) { bedKey = k; bedDirty = true; }
    repaint();
}

void Roll::setPlayhead (bool on, double b)
{
    if (! on && ! playing) return;
    const bool same = on && playing && b >= beat && b - beat < 1.0;
    const double was = beat;
    playing = on; beat = b;
    if (on && zoomed() && (b < vStart || b > vStart + vSpan)) { animView = false; vStart = std::floor (b / vSpan) * vSpan; clampView(); bedDirty = dirty = true; repaint(); return; }
    if (! same) { repaint(); return; }

    // Only redraw what moved: the line itself, and notes that are still flashing or have just ended.
    float x1 = juce::jmin (xAt (was), xAt (b)) - 62, x2 = xAt (b) + 4;
    auto add = [&] (const Note& n, juce::Rectangle<float> r, double tail)
    {
        if (b < n.start || was > n.start + n.length + tail + 0.05 || (b - n.start > 1.8 && b < n.start + n.length)) return;
        x1 = juce::jmin (x1, r.getX() - 10); x2 = juce::jmax (x2, r.getRight() + 10);
    };
    const auto m = melodyLane(), c = chordLane(), l = bassLane();
    const int mix = proc.shownParts();
    if (mix & Parts::Chords) for (size_t i = 0; i < chords.size(); ++i) add (chords[i], chordBounds (chords[i], c, 2), 0);
    if (mix & Parts::Bass)   for (const auto& n : low) add (n, bassBounds (n, l), 0);
    if (mix & Parts::Melody) for (const auto& n : notes) add (n, noteBounds (n, m), 0.3);
    repaint (juce::Rectangle<float> (x1, 0, x2 - x1, (float) getHeight()).getSmallestIntegerContainer());
}

int Roll::slotAt (double b) const
{
    int k = 0;
    while (k + 1 < view.clip.numProg && view.clip.prog[(size_t) k + 1].start <= b + 1e-6) ++k;
    return k;
}
int Roll::snapped (int pitch, bool any) const
{
    if (any) return pitch;
    for (int d = 0; d < 7; ++d)
        for (int p : { pitch - d, pitch + d })
            if ((view.scaleMask >> (((p - view.key) % 12 + 12) % 12)) & 1) return p;
    return pitch;
}

bool Roll::tick (float dt)
{
    bool any = false;
    const auto want = wantShare();
    if (share != want)
    {
        bool there = true;
        for (size_t i = 0; i < 3; ++i) { share[i] += (want[i] - share[i]) * juce::jmin (1.0f, dt * 13.0f); there &= std::abs (share[i] - want[i]) < 0.003f; }
        if (there) share = want;
        bedDirty = dirty = any = true;
        if (onLayout) onLayout();
    }
    if (animView)
    {
        const double k = 1.0 - std::exp (-(double) dt * 16.0);
        const double span = vSpan > 0.0 ? vSpan : view.clip.beats;
        vSpan = span + (tSpan - span) * k; vStart += (tStart - vStart) * k;
        if (std::abs (tSpan - vSpan) < 0.004 && std::abs (tStart - vStart) < 0.004) { vSpan = tSpan; vStart = tStart; animView = false; }
        if (vSpan >= view.clip.beats - 1e-6) { vSpan = 0.0; vStart = 0.0; animView = false; }
        else clampView();
        bedDirty = dirty = any = true;
    }
    for (auto* r : { &rollC, &rollM }) if (*r < 1) { *r = juce::jmin (1.0f, *r + dt / 0.85f); any = dirty = true; }
    if (any) repaint();
    return any;
}

// Columns roll in one after another, left to right, with the reels above them.
float Roll::columnRoll (double start, float t) const
{
    const float at = (float) (start / view.clip.beats) * 0.45f;
    const float u = juce::jlimit (0.0f, 1.0f, (t - at) / 0.55f);
    return u < 0.5f ? 4 * u * u * u : 1 - std::pow (-2 * u + 2, 3.0f) / 2;
}

// ==================================================================== painting
void Roll::drawNote (juce::Graphics& g, const Note& n, juce::Rectangle<float> r, float glow, bool hot)
{
    const float loud = (float) n.velocity / 127.0f;
    const auto col = finish().melody.interpolatedWith (finish().lo, 0.40f * (1.0f - loud)).interpolatedWith (juce::Colours::white, 0.6f * glow);
    const float rad = r.getHeight() / 2;                         // melody notes are pills, chord notes are blocks
    if (glow > 0.01f)
    {
        g.setColour (finish().melody.withAlpha (0.12f * glow)); g.fillRoundedRectangle (r.expanded (9), rad + 9);
        g.setColour (finish().melody.withAlpha (0.22f * glow)); g.fillRoundedRectangle (r.expanded (4), rad + 4);
    }
    g.setColour (finish().deep.withAlpha (0.8f)); g.fillRoundedRectangle (r.expanded (1.4f), rad + 1.4f);
    g.setGradientFill (juce::ColourGradient (col.interpolatedWith (juce::Colours::white, 0.25f), 0, r.getY(), col, 0, r.getBottom(), false));
    g.fillRoundedRectangle (r, rad);
    if (hot) { g.setColour (juce::Colours::white); g.drawRoundedRectangle (r.expanded (2.5f), rad + 2.5f, 1.4f); }
}

void Roll::drawMelody (juce::Graphics& g, const std::vector<Note>& set, float t)
{
    const auto l = melodyLane();
    if (l.r.getHeight() < 24) return;
    for (const auto& n : set)
    {
        auto r = noteBounds (n, l);
        const bool rolls = animA < 0 || (n.start >= animA * 4.0 - 1e-6 && n.start < (animB + 1) * 4.0 - 1e-6);
        if (t < 1 && ! rolls && &set == &oldNotes) continue;                      // bars that were not spun stay put
        if (t < 1 && rolls) r = r.translated (0, (&set == &oldNotes ? -columnRoll (n.start, t) : 1.0f - columnRoll (n.start, t)) * l.r.getHeight() * 1.1f);
        if (r.getBottom() < l.r.getY() || r.getY() > l.r.getBottom()) continue;
        drawNote (g, n, r, 0, false);
    }
    if (&set != &oldNotes && proc.param ("harmony") > 0)                  // the second voice, lighter and not to be edited
        for (const auto& h : harmonyFor (view.clip, proc.param ("harmony"), view.scaleMask, view.key))
        {
            if (animA >= 0 && t < 1) continue;
            const auto r = noteBounds (h, l).reduced (0, 1.5f);
            if (r.getBottom() < l.r.getY() || r.getY() > l.r.getBottom()) continue;
            g.setColour (finish().pale.withAlpha (0.30f)); g.fillRoundedRectangle (r, 3.0f);
            g.setColour (finish().pale.withAlpha (0.55f)); g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
        }
}

void Roll::drawBlock (juce::Graphics& g, juce::Rectangle<float> r, int pitch, juce::Colour col, bool name)
{
    g.setColour (finish().deep.withAlpha (0.6f)); g.fillRoundedRectangle (r.translated (0, 1.5f), 3);
    g.setGradientFill (juce::ColourGradient (col.interpolatedWith (juce::Colours::white, 0.16f), 0, r.getY(), col.interpolatedWith (finish().lo, 0.18f), 0, r.getBottom(), false));
    g.fillRoundedRectangle (r, 3);
    if (name && r.getHeight() >= 10.5f && r.getWidth() > 20)
    {
        g.setColour (inkOn (col));
        musicIn (g, bold (juce::jmin (14.0f, r.getHeight() + 0.5f)), theory::noteNameInKey (((pitch - view.key) % 12 + 12) % 12, view.key, view.minorKey), r.withTrimmedLeft (7).withWidth (juce::jmin (r.getWidth() - 8, 26.0f)), J::centredLeft);
    }
}

void Roll::drawChords (juce::Graphics& g, const std::vector<Note>& set, float t, bool names)
{
    const auto l = chordLane();
    const bool on = proc.hears (Parts::Chords), split2 = strip();
    const float end = laneTop (2), floorY = end - (split2 ? rootH + 7 : 0);
    for (size_t i = 0; i < set.size(); ++i)
    {
        const auto& n = set[i];
        auto r = chordBounds (n, l, &set == &chords ? gaps[i] : 2);
        const bool root = split2 && n.pitch < 48;              // the root rolls inside its own row
        const float span = root ? rootH + 8 : floorY - l.r.getY() + 10;
        if (t < 1) r = r.translated (0, (&set == &oldChords ? -columnRoll (n.start, t) : 1.0f - columnRoll (n.start, t)) * span);
        const float top = root ? floorY : l.r.getY() - 2, bottom = root ? end : floorY;
        r = r.getIntersection ({ r.getX(), top, r.getWidth(), bottom - top });
        if (r.getHeight() < 1) continue;
        auto col = finish().accent.interpolatedWith (finish().hi, n.pitch < 48 ? 0.55f : 0.18f);
        if (! on) col = col.interpolatedWith (finish().lo, 0.62f);
        drawBlock (g, r, n.pitch, col, names);
    }
}

void Roll::drawBass (juce::Graphics& g, const std::vector<Note>& set, float t)
{
    const auto l = bassLane();
    for (const auto& n : set)
    {
        auto r = bassBounds (n, l);
        if (t < 1) r = r.translated (0, (&set == &oldLow ? -columnRoll (n.start, t) : 1.0f - columnRoll (n.start, t)) * (l.r.getHeight() + 10));
        r = r.getIntersection ({ r.getX(), l.r.getY() - 2, r.getWidth(), l.r.getHeight() + 4 });
        if (r.getHeight() >= 1) drawBlock (g, r, n.pitch, finish().accent.interpolatedWith (finish().hi, 0.48f), t >= 1);
    }
}

// The scale you are in, drawn across the lane: rows outside it are dark. With strength, the notes of each chord light up as well.
void Roll::litRows (juce::Graphics& g, const Lane& l, float strength)
{
    const float row = l.row(), left = (float) gutter, right = (float) getWidth();
    juce::Graphics::ScopedSaveState keepInside (g);
    g.reduceClipRegion (juce::Rectangle<int> (gutter, (int) l.r.getY(), getWidth() - gutter, (int) l.r.getHeight() + 1));
    for (int p = l.low; p <= l.high; ++p)
    {
        const int deg = ((p - view.key) % 12 + 12) % 12;
        const bool in = (view.scaleMask >> deg) & 1;
        const juce::Rectangle<float> r (left, l.y (p) + 0.5f, right - left, row - 1);
        if (! in) { g.setColour (juce::Colours::black.withAlpha (0.20f)); g.fillRect (r); }
        else if (strength <= 0) { g.setColour (finish().accent.withAlpha (deg == 0 ? 0.17f : 0.085f)); g.fillRect (r); }
    }
    if (strength <= 0) return;
    for (int i = 0; i < view.clip.numProg; ++i)
    {
        const auto& ch = view.clip.prog[(size_t) i];
        const float x1 = xAt (ch.start), x2 = xAt (ch.start + ch.beats);
        for (int p = l.low; p <= l.high; ++p)
        {
            if (! ((ch.mask >> (p % 12)) & 1)) continue;
            const bool root = p % 12 == ch.root;
            const juce::Rectangle<float> r (x1 + 1, l.y (p) + 0.5f, x2 - x1 - 2, row - 1);
            g.setColour (finish().accent.withAlpha (root ? 0.27f : 0.15f)); g.fillRect (r);
            if (row > 7.0f && x2 - x1 > 70)
            {
                g.setColour (finish().pale.withAlpha (root ? 0.85f : 0.60f));
                musicIn (g, bold (juce::jlimit (9.5f, 12.0f, row + 1)), theory::noteNameInKey (((p - view.key) % 12 + 12) % 12, view.key, view.minorKey), r.withTrimmedLeft (5).withWidth (24), J::centredLeft);
            }
        }
    }
}

// A slim keyboard with the notes of the scale named on it
void Roll::keyboard (juce::Graphics& g, const Lane& l)
{
    const float row = l.row();
    for (int p = l.low; p <= l.high; ++p)
    {
        const int deg = ((p - view.key) % 12 + 12) % 12;
        const bool in = (view.scaleMask >> deg) & 1, blk = blackKey (p);
        const juce::Rectangle<float> k (0, l.y (p) + 0.4f, (float) gutter - 4, row - 0.8f);
        const auto col = in ? (blk ? finish().accent.interpolatedWith (finish().lo, 0.35f) : finish().pale.interpolatedWith (finish().hi, 0.10f))
                            : (blk ? finish().deep : finish().lo.interpolatedWith (finish().hi, 0.30f));
        g.setColour (col); g.fillRect (k);
        if (in && row > 7.5f)
        {
            g.setColour (inkOn (col).withAlpha (deg == 0 ? 1.0f : 0.8f));
            musicIn (g, bold (juce::jlimit (8.5f, 12.0f, row + 1)), theory::noteNameInKey (deg, view.key, view.minorKey) + (deg == 0 ? juce::String (p / 12) : juce::String()), k.withTrimmedLeft (6), J::centredLeft);
        }
    }
}

// Everything that stays put while notes come and go
void Roll::drawBed (juce::Graphics& g)
{
    const float w = (float) getWidth();
    for (int i = 0; i < 3; ++i)
    {
        const float top = laneTop (i), h = laneHeight (i);
        if (h < 2) continue;
        // the melody sits on a raised shelf, so the lanes never blur together
        g.setGradientFill (i == 0 ? juce::ColourGradient (finish().lo.interpolatedWith (finish().hi, 0.16f), 0, top, finish().lo.interpolatedWith (finish().deep, 0.35f), 0, top + h, false)
                                  : juce::ColourGradient (finish().deep.interpolatedWith (finish().lo, 0.35f), 0, top, finish().deep, 0, top + h, false));
        g.fillRect (0.0f, top, w, h + 1);
        if (top > 1) { g.setColour (finish().deep.darker (0.4f)); g.fillRect (0.0f, top - 2, w, 3.0f); }

        const auto l = lane (i);
        if (l.r.getHeight() > 24)
        {
            const float end = top + h;
            g.saveState(); g.reduceClipRegion (juce::Rectangle<float> (0, l.r.getY(), w, l.r.getHeight()).toNearestInt());
            litRows (g, l, i == 1 ? 0.0f : 1.0f);
            keyboard (g, l);
            g.restoreState();
            if (single())                                                       // a lane on its own: a line for every note, stronger at each C, and finer beats
            {
                g.saveState(); g.reduceClipRegion (juce::Rectangle<float> ((float) gutter, l.r.getY(), w - (float) gutter, l.r.getHeight()).toNearestInt());
                for (int p = l.low; p <= l.high + 1; ++p)
                {
                    g.setColour (finish().pale.withAlpha (p % 12 == 0 ? 0.20f : 0.055f));
                    g.fillRect ((float) gutter, l.y (p) + l.row() - 0.5f, w - (float) gutter, p % 12 == 0 ? 1.3f : 1.0f);
                }
                const float beatW = xAt (1.0) - xAt (0.0);
                if (beatW > 36.0f)
                    for (double b = 0.25; b < view.clip.beats; b += 0.25)
                    {
                        const bool half = std::fmod (b, 0.5) < 0.01, whole = std::fmod (b, 1.0) < 0.01;
                        if (whole || (! half && beatW < 90.0f) || xAt (b) < (float) gutter || xAt (b) > w) continue;
                        g.setColour (finish().pale.withAlpha (half ? 0.045f : 0.028f)); g.fillRect (xAt (b) - 0.5f, l.r.getY(), 1.0f, l.r.getHeight());
                    }
                g.restoreState();
            }
            for (double b = 0; b < view.clip.beats - 0.01; b += 1.0)            // bars and beats, shared by all lanes
            {
                if (xAt (b) < (float) gutter - 0.5f || xAt (b) > w) continue;
                g.setColour (finish().pale.withAlpha (std::fmod (b, 4.0) < 0.01 ? 0.16f : 0.05f));
                g.fillRect (xAt (b) - 0.5f, l.r.getY(), 1.0f, end - l.r.getY());
            }
            if (i == 1 && strip())
            {
                const float y = end - rootH - 7;
                g.setColour (finish().pale.withAlpha (0.12f)); g.fillRect (0.0f, y, w, 1.0f);
                g.setColour (finish().pale.withAlpha (0.75f)); g.setFont (text (12.5f)); g.drawText ("Root", juce::Rectangle<float> (0, y + 2, (float) gutter - 4, rootH + 3), J::centred);
            }
        }
        if (h > (float) header)
        {
            static const char* titles[] = { "Melody", "Chords", "Bass" };
            g.setFont (display (24)); g.setColour (i == 0 ? finish().melody : finish().accent);
            g.drawText (titles[i], juce::Rectangle<float> (12, top + 1, 110, (float) header - 2), J::centredLeft);
        }
    }
}

void Roll::drawNotes (juce::Graphics& g)
{
    auto inside = [&] (int i, float above, auto&& draw)
    {
        const auto l = lane (i);
        if (l.r.getHeight() < 12) return;
        g.saveState(); g.reduceClipRegion (juce::Rectangle<float> ((float) gutter, l.r.getY() - above, (float) (getWidth() - gutter), laneTop (i) + laneHeight (i) - l.r.getY() + above).toNearestInt());
        draw(); g.restoreState();
    };
    inside (1, 2, [&] { if (rollC < 1) drawChords (g, oldChords, rollC, false); drawChords (g, chords, rollC, rollC >= 1); });
    inside (2, 2, [&] { if (rollC < 1) drawBass (g, oldLow, rollC); drawBass (g, low, rollC); });
    inside (0, 0, [&] { if (rollM < 1) drawMelody (g, oldNotes, rollM); drawMelody (g, notes, rollM); });
}

namespace { struct ScopedFinish { look::Finish saved; explicit ScopedFinish (const look::Finish& f) : saved (look::finish()) { look::setFinish (f); } ~ScopedFinish() { look::setFinish (saved); } }; }

void Roll::paint (juce::Graphics& g)
{
    begin (*this);
    std::optional<ScopedFinish> own_;
    if (useOwn) own_.emplace (own);
    const float s = scaleOf (g);
    const int w = juce::roundToInt ((float) getWidth() * s), h = juce::roundToInt ((float) getHeight() * s);
    auto onto = [&] (juce::Image& i, auto&& draw)
    {
        juce::Graphics q (i);
        q.addTransform (juce::AffineTransform::scale ((float) w / (float) getWidth(), (float) h / (float) getHeight()));
        draw (q);
    };
    if (bed.getWidth() != w || bed.getHeight() != h)
    {
        bed = juce::Image (juce::Image::RGB, w, h, true, juce::SoftwareImageType());
        still = juce::Image (juce::Image::RGB, w, h, true, juce::SoftwareImageType());
        bedDirty = dirty = true;
    }
    if (bedDirty) { onto (bed, [this] (juce::Graphics& q) { drawBed (q); }); bedDirty = false; dirty = true; }
    const bool moving = rollC < 1 || rollM < 1 || share != wantShare();          // in motion the notes go straight to the screen
    if (moving) { blit (g, bed, getLocalBounds().toFloat()); drawNotes (g); }
    else
    {
        if (dirty)
        {
            { juce::Image::BitmapData from (bed, juce::Image::BitmapData::readOnly), to (still, juce::Image::BitmapData::writeOnly); for (int y = 0; y < h; ++y) std::memcpy (to.getLinePointer (y), from.getLinePointer (y), (size_t) (w * from.pixelStride)); }
            onto (still, [this] (juce::Graphics& q) { drawNotes (q); });
            dirty = false;
        }
        blit (g, still, getLocalBounds().toFloat());
    }
    const auto m = melodyLane(), c = chordLane(), bl = bassLane();
    juce::Graphics::ScopedSaveState onlyTime (g);
    g.reduceClipRegion (juce::Rectangle<int> (gutter, 0, getWidth() - gutter, getHeight()));

    if (selA >= 0)                                      // the bars picked to copy
    {
        const float x1 = xAt (juce::jmin (selA, selB) * 4.0), x2 = xAt ((juce::jmax (selA, selB) + 1) * 4.0);
        if (open (selLane))
        {
            const juce::Rectangle<float> band (x1, laneTop (selLane) + (float) header, x2 - x1, laneHeight (selLane) - (float) header);
            g.setColour (finish().accent.withAlpha (0.22f)); g.fillRect (band);
            g.setColour (finish().pale.withAlpha (0.9f)); g.drawRect (band, 1.6f);
        }
    }

    if (notes.empty() && m.r.getHeight() > 60 && rollM >= 1)
    {
        const juce::String msg (view.live ? "Your melody appears here while you play" : "Click to write your own melody. The lit rows are notes in the chord");
        const auto f = text (16);
        const auto box = juce::Rectangle<float> (musicWidth (f, msg) + 40, 36).withCentre (m.r.getCentre());
        g.setColour (finish().deep.withAlpha (0.82f)); g.fillRoundedRectangle (box, 6);
        g.setColour (finish().pale); g.setFont (f); g.drawText (msg, box, J::centred);
    }
    if (! ghost.isEmpty())
    {
        g.setColour (finish().pale.withAlpha (0.14f)); g.fillRoundedRectangle (ghost, 3);
        g.setColour (finish().pale.withAlpha (0.75f)); g.drawRoundedRectangle (ghost.reduced (0.7f), 3, 1.4f);
        musicIn (g, bold (juce::jlimit (9.5f, 14.0f, ghost.getHeight() + 0.5f)), "+ " + theory::noteNameInKey (((ghostPitch - view.key) % 12 + 12) % 12, view.key, view.minorKey), ghost.withTrimmedLeft (7).withWidth (50), J::centredLeft);
    }
    if (hotChord >= 0 && hotChord < (int) chords.size())
    {
        g.setColour (juce::Colours::white); g.drawRoundedRectangle (chordBounds (chords[(size_t) hotChord], c, gaps[(size_t) hotChord]).expanded (1.5f), 4, 1.6f);
    }
    if (hotLow >= 0 && hotLow < (int) low.size())
    {
        g.setColour (juce::Colours::white); g.drawRoundedRectangle (bassBounds (low[(size_t) hotLow], bl).expanded (1.5f), 4, 1.6f);
    }
    if (hotNote >= 0 && hotNote < (int) notes.size()) drawNote (g, notes[(size_t) hotNote], noteBounds (notes[(size_t) hotNote], m), 0, true);

    if (playing)
    {
        auto flash = [&] (const Note& n, juce::Rectangle<float> r)
        {
            if (beat < n.start || beat >= n.start + n.length) return;
            const float hitGlow = (float) std::exp (-(beat - n.start) * 2.2);
            g.setColour (juce::Colours::white.withAlpha (0.20f + 0.50f * hitGlow)); g.fillRoundedRectangle (r, 3);
            g.setColour (finish().accent.withAlpha (0.16f + 0.20f * hitGlow)); g.drawRoundedRectangle (r.expanded (2.5f), 5, 4);
            if (r.getHeight() >= 10.5f && r.getWidth() > 20)
            {
                g.setColour (ink);
                musicIn (g, bold (juce::jmin (14.0f, r.getHeight() + 0.5f)), theory::noteNameInKey (((n.pitch - view.key) % 12 + 12) % 12, view.key, view.minorKey), r.withTrimmedLeft (7).withWidth (juce::jmin (r.getWidth() - 8, 26.0f)), J::centredLeft);
            }
        };
        if (! moving && proc.hears (Parts::Chords) && open (1)) for (size_t i = 0; i < chords.size(); ++i) flash (chords[i], chordBounds (chords[i], c, gaps[i]));
        if (! moving && proc.hears (Parts::Bass) && open (2))   for (const auto& n : low) flash (n, bassBounds (n, bl));
        if (! moving && proc.hears (Parts::Melody) && m.r.getHeight() > 24)
            for (const auto& n : notes)
            {
                const double since = beat - n.start;
                if (since < 0 || since > n.length + 0.3) continue;
                drawNote (g, n, noteBounds (n, m), since <= n.length ? 1.0f : 1.0f - (float) ((since - n.length) / 0.3), false);
            }
        const float x = xAt (beat);
        if (x >= (float) gutter && x <= (float) getWidth())
        {
        auto line = [&] (float y1, float y2)
        {
            const float x0 = juce::jmax ((float) gutter, x - 60);
            g.setGradientFill (juce::ColourGradient (finish().pale.withAlpha (0.0f), x - 60, 0, finish().pale.withAlpha (0.13f), x, 0, false)); g.fillRect (x0, y1, x - x0, y2 - y1);
            g.setColour (finish().pale); g.fillRect (x - 0.75f, y1, 1.5f, y2 - y1);
        };
        if (m.r.getHeight() > 24) line (m.r.getY(), m.r.getBottom());
        if (c.r.getHeight() > 24) line (c.r.getY(), laneTop (2));
        if (bl.r.getHeight() > 24) line (bl.r.getY(), (float) getHeight());
        }
    }
    drawScrollbar (g);
}

// ================================================================ interaction
juce::String Roll::hint() const
{
    if ((hotChord >= 0 || hotLow >= 0) && hotEnd) return "Drag the end to make this note longer or shorter";
    if (hotChord >= 0 && chords[(size_t) hotChord].pitch < 48) return "The root follows the chord. Drag it sideways, or pull its end to change how long it lasts";
    if (hotChord >= 0) return "Drag up or down to change the note, sideways to move it in time, or pull its end. Right-click to take it out. Shift reaches notes outside the scale";
    if (hotLow >= 0) return "Drag to move this note, pull its end to change its length. Right-click to take it out";
    if (! ghost.isEmpty()) return ghost.getY() >= laneTop (2) ? "Click to add a bass note" : "Click to add this note to the chord";
    if (hotNote >= 0) return "Drag to move, pull the end to stretch, right-click to erase";
    if (hotBar) return "Drag the bar to slide left and right. Scroll the mouse wheel to zoom in and out";
    if (hotHeader >= 0) return proc.focusPart.load() != 0 ? "Double-click to bring the other lanes back" : "Double-click to make this lane big and hide the others. They keep playing";
    return {};
}
int Roll::headerAt (juce::Point<float> p) const
{
    for (int i = 0; i < 3; ++i)
        if (open (i) && p.y >= laneTop (i) && p.y < laneTop (i) + (float) header && p.x < (float) gutter + 110.0f) return i;
    return -1;
}
void Roll::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int i = headerAt (e.position);
    if (i < 0) return;
    const int bit = i == 0 ? (int) Parts::Melody : i == 1 ? (int) Parts::Chords : (int) Parts::Bass;
    proc.focusPart = proc.focusPart.load() == bit ? 0 : bit;        // the same again brings the others back
    focusChanged();
}
int Roll::dividerAt (float y) const
{
    for (int i = 1; i < 3; ++i)
    {
        if (! open (i)) continue;
        bool before = false; for (int k = 0; k < i; ++k) before |= open (k);
        if (before && std::abs (y - laneTop (i)) <= 5.0f) return i;
    }
    return -1;
}

void Roll::mouseMove (const juce::MouseEvent& e)
{
    hotHeader = headerAt (e.position);
    hotBar = barShown() && barRect().expanded (0.0f, 5.0f).contains (e.position);
    if (dividerAt (e.position.y) >= 0) { setMouseCursor (juce::MouseCursor::UpDownResizeCursor); hotNote = hotChord = hotLow = -1; ghost = {}; repaint(); return; }
    setMouseCursor (selMode ? juce::MouseCursor::IBeamCursor : juce::MouseCursor::NormalCursor);
    if (selMode) { if (! ghost.isEmpty()) { ghost = {}; hotNote = hotChord = hotLow = -1; repaint(); } setMouseCursor (juce::MouseCursor::IBeamCursor); return; }
    const auto before = marked();
    const int h = hit (e.position);
    const bool moved = h != hotNote;
    hotNote = h;
    const bool end = h >= 0 && e.position.x > noteBounds (notes[(size_t) h], melodyLane()).getRight() - 7;

    // chords and bass: light up the note under the mouse, or show where a click would add one
    int over = -1, overLow = -1; juce::Rectangle<float> g0; int gp = 0; bool tail = false;
    const bool canEdit = ! view.live && view.clip.numProg > 0 && h < 0;
    const bool bass = e.position.y >= laneTop (2);
    const auto l = bass ? bassLane() : chordLane();
    const int ci = ! canEdit ? -1 : bass ? bassHit (e.position) : chordHit (e.position);
    if (ci >= 0)
    {
        (bass ? overLow : over) = ci;
        const auto b = blockBounds (ci, bass);
        tail = e.position.x > b.getRight() - juce::jmin (9.0f, b.getWidth() * 0.4f);
    }
    else if (canEdit && open (bass ? 2 : 1) && l.r.contains (e.position))
    {
        const double at = beatAt (e.position.x);
        const int sl = slotAt (at);
        const auto& ch = view.clip.prog[(size_t) sl];
        gp = snapped (l.pitch (e.position.y), e.mods.isShiftDown());
        bool room = bass || gp >= 48;
        double from = ch.start, len = ch.beats;
        if (bass || byHand (sl, false)) { from = std::floor (at * 4.0) / 4.0; len = juce::jmin (blockLength, ch.start + ch.beats - from); }
        else { room &= ch.numNotes < 8; for (int k = 0; k < ch.numNotes; ++k) room &= ch.notes[(size_t) k] != gp; }
        if (room)
        {
            const float gh = bass ? bassBounds ({ gp, 0, 1, 90 }, l).getHeight() : juce::jlimit (9.0f, 20.0f, l.row() * 2 - 1);
            g0 = { xAt (from) + 1.5f, l.y (gp) + l.row() / 2 - gh / 2, xAt (from + len) - xAt (from) - 2, gh };
        }
    }
    if (moved || over != hotChord || overLow != hotLow || g0 != ghost)
    {
        hotChord = over; hotLow = overLow; ghost = g0; ghostPitch = gp;
        for (const auto& a : { before, marked() }) if (! a.isEmpty()) repaint (a.expanded (6).getSmallestIntegerContainer());
    }
    hotEnd = tail;
    setMouseCursor (end || tail ? juce::MouseCursor::LeftRightResizeCursor : h >= 0 || ci >= 0 ? juce::MouseCursor::DraggingHandCursor
                                : ! ghost.isEmpty() ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

// A press on the chords or the bass. Nothing changes until the mouse moves, unless it adds or removes a note.
void Roll::blockDown (const juce::MouseEvent& e, bool bass)
{
    const auto l = bass ? bassLane() : chordLane();
    const auto part = bass ? Parts::Bass : Parts::Chords;
    if (e.position.x < (float) gutter) { if (l.r.withLeft (0).contains (e.position)) proc.auditionNote (l.pitch (e.position.y), part); return; }
    if (view.clip.numProg == 0) return;
    const int h = bass ? bassHit (e.position) : chordHit (e.position);
    if (h < 0 && ! l.r.contains (e.position)) return;

    handBass = bass; undoSaved = false; pressAt = e.position; handAt = -1;
    if (h >= 0)
    {
        pressed = (bass ? low : chords)[(size_t) h];
        const auto b = blockBounds (h, bass);
        atEnd = e.position.x > b.getRight() - juce::jmin (9.0f, b.getWidth() * 0.4f);
    }
    else
    {
        pressed = { snapped (l.pitch (e.position.y), e.mods.isShiftDown()), std::floor (beatAt (e.position.x) * 4.0) / 4.0, 0, 92 };
        atEnd = false;
    }
    grabBeat = beatAt (e.position.x);
    slot = slotAt (pressed.start + 1.0e-6);
    const auto& c = view.clip.prog[(size_t) slot];
    const bool own = bass || byHand (slot, false);
    const int pitch = pressed.pitch;

    voicing.assign (c.notes.begin(), c.notes.begin() + c.numNotes);
    auto find = [&] (int p) { const auto it = std::find (voicing.begin(), voicing.end(), p); return it == voicing.end() ? -1 : (int) (it - voicing.begin()); };
    voice = bass || pitch < 48 ? -1 : find (pitch); lift = 0;
    if (voice < 0 && h >= 0 && ! bass && pitch >= 48) { voice = find (pitch - 12); lift = 12; }       // patterns that climb also play the lowest note an octave up

    if (e.mods.isPopupMenu() || e.mods.isCtrlDown())
    {
        mode = Mode::None;
        if (h < 0 || (! bass && pitch < 48)) return;
        if (own)
        {
            takeHand (pressed);
            int left = 0; for (const auto& n : hand) left += n.pitch >= 48;
            if (handAt < 0 || (! bass && left < 2)) return;                    // a chord keeps at least one note
            proc.pushUndo(); hand.erase (hand.begin() + handAt); pushHand();
        }
        else if (voice >= 0 && voicing.size() > 1) { proc.pushUndo(); voicing.erase (voicing.begin() + voice); proc.setVoicing (slot, voicing); }
        return;
    }
    if (h < 0)
    {
        if (own)
        {
            if (! bass && pitch < 48) return;
            takeHand (pressed);
            const double room = c.start + c.beats - pressed.start;
            pressed.length = juce::jmin (blockLength, room);
            Note n = pressed; n.start -= c.start;
            hand.push_back (n); handAt = (int) hand.size() - 1;
            proc.pushUndo(); undoSaved = true;
            mode = Mode::HandMove;
            pushHand();
        }
        else
        {
            if (pitch < 48 || voicing.size() >= 8 || voice >= 0) return;
            proc.pushUndo(); undoSaved = true;
            voicing.push_back (pitch); voice = (int) voicing.size() - 1;
            mode = Mode::Chord;
            proc.setVoicing (slot, voicing);
            pressed.start = c.start; pressed.length = c.beats;
        }
    }
    else mode = Mode::Chord;
    lastPitch = pitch;
    proc.auditionNote (pitch, part);
}

void Roll::takeHand (const Note& target)
{
    const auto& c = view.clip.prog[(size_t) slot];
    hand.clear(); handAt = -1;
    double best = 1e9;
    for (auto n : handBass ? low : chords)
    {
        if (n.start < c.start - 1e-6 || n.start >= c.start + c.beats - 1e-6) continue;
        const double off = std::abs (n.start - target.start);
        if (n.pitch == target.pitch && target.length > 0 && off < best) { best = off; handAt = (int) hand.size(); }
        n.start -= c.start;
        hand.push_back (n);
    }
}
void Roll::pushHand() { proc.setHand (slot, handBass, hand); }

void Roll::push()
{
    for (int i = 0; i < (int) notes.size() && i < maxMelody; ++i) view.clip.melody[(size_t) i] = notes[(size_t) i];
    view.clip.numMelody = juce::jmin (maxMelody, (int) notes.size());
    proc.setMelody (notes);
    dirty = true;
    repaint();
}

void Roll::eraseAt (juce::Point<float> p)
{
    const int h = hit (p);
    if (h < 0) return;
    notes.erase (notes.begin() + h);
    hotNote = -1;
    push();
}

void Roll::mouseDown (const juce::MouseEvent& e)
{
    if (barShown() && barRect().expanded (0.0f, 5.0f).contains (e.position))            // the slide bar: grab the handle, or click the track to jump there
    {
        const auto r = barRect(); const double total = view.clip.beats, sp = vSpan > 0.0 ? vSpan : total;
        const float tw = juce::jmax (30.0f, r.getWidth() * (float) (sp / total)), room = r.getWidth() - tw;
        const float tx = r.getX() + (room > 0.0f && total - sp > 1e-6 ? room * (float) (vStart / (total - sp)) : 0.0f);
        if (sp >= total - 1e-6) return;
        if (e.position.x >= tx && e.position.x <= tx + tw) { barDrag = true; barGrab = e.position.x - tx; }
        else { const double f = juce::jlimit (0.0, 1.0, (double) (e.position.x - tw * 0.5f - r.getX()) / juce::jmax (1.0f, room)); glideTo (f * (total - sp), sp); }
        repaint(); return;
    }
    if (const int d = dividerAt (e.position.y); d >= 0)           // grab the bar between two lanes to make one bigger
    {
        divider = d; custom = share; customFor = proc.shownParts(); return;
    }
    if (selMode || e.mods.isShiftDown())                 // shift-drag picks bars without the Select button
    {
        const int ln = laneAt (e.position.y);
        if (e.position.x >= (float) gutter && ln >= 0) { selDrag = true; selLane = ln; selA = selB = barAt (e.position.x); grabKeyboardFocus(); if (onSelection) onSelection(); repaint(); }
        return;
    }
    if (view.live) return;
    const auto l = melodyLane();
    if (e.position.y >= laneTop (2))
    {
        ghost = {}; blockDown (e, true); return;
    }
    if (e.position.y >= laneTop (1)) { ghost = {}; blockDown (e, false); return; }
    if (! l.r.withLeft (0).contains (e.position)) return;
    if (e.position.x < (float) gutter) { proc.auditionNote (l.pitch (e.position.y)); return; }

    proc.pushUndo();
    if (e.mods.isPopupMenu() || e.mods.isCtrlDown()) { mode = Mode::Erase; eraseAt (e.position); return; }

    const int h = hit (e.position);
    if (h >= 0)
    {
        const auto& n = notes[(size_t) h];
        grabbed = h;
        mode = e.position.x > noteBounds (n, l).getRight() - 7 ? Mode::Stretch : Mode::Move;
        startBeat = n.start; lastLength = n.length;
    }
    else if ((int) notes.size() < maxMelody)
    {
        Note n;
        n.pitch = l.pitch (e.position.y);
        n.start = juce::jlimit (0.0, view.clip.beats - 0.25, std::floor (beatAt (e.position.x) * 4.0) / 4.0);
        n.length = juce::jmin (juce::jmax (0.25, std::round (lastLength * 4.0) / 4.0), view.clip.beats - n.start);
        n.velocity = 100;
        notes.push_back (n);
        grabbed = (int) notes.size() - 1;
        mode = Mode::Move;
        startBeat = n.start;
        push();
    }
    if (grabbed < 0) return;
    grabBeat = beatAt (e.position.x);
    lastPitch = notes[(size_t) grabbed].pitch;
    hotNote = grabbed;
    proc.auditionNote (lastPitch);
    repaint();
}

void Roll::mouseDrag (const juce::MouseEvent& e)
{
    if (barDrag)
    {
        const auto r = barRect(); const double total = view.clip.beats, sp = vSpan > 0.0 ? vSpan : total;
        const float tw = juce::jmax (30.0f, r.getWidth() * (float) (sp / total)), room = juce::jmax (1.0f, r.getWidth() - tw);
        animView = false; vStart = juce::jlimit (0.0, total - sp, (double) ((e.position.x - barGrab - r.getX()) / room) * (total - sp)); tStart = vStart; tSpan = sp;
        bedDirty = dirty = true; repaint(); return;
    }
    if (divider >= 0)
    {
        int prev = divider - 1; while (prev > 0 && ! open (prev)) --prev;
        const float h = (float) juce::jmax (1, getHeight()), minShare = ((float) header + 34.0f) / h;
        const float want = juce::jlimit (laneTop (prev) / h + minShare, (laneTop (divider) + laneHeight (divider)) / h - minShare, e.position.y / h);
        const float was = laneTop (divider) / h, d = want - was;
        custom[(size_t) prev] += d; custom[(size_t) divider] -= d; share = custom;
        bedDirty = dirty = true; if (onLayout) onLayout(); repaint();
        return;
    }
    if (selDrag) { const int b = barAt (e.position.x); if (b != selB) { selB = b; repaint(); } return; }
    if (mode == Mode::Erase)          // sweep over notes to wipe them, like FL
    {
        eraseAt (e.position);
        return;
    }
    if (mode == Mode::Chord || mode == Mode::HandMove || mode == Mode::HandStretch)
    {
        const auto l = handBass ? bassLane() : chordLane();
        const auto part = handBass ? Parts::Bass : Parts::Chords;
        const double d = std::round ((beatAt (e.position.x) - grabBeat) * 4.0) / 4.0;
        const int up = (int) std::round ((pressAt.y - e.position.y) / l.row());
        const bool isRoot = ! handBass && pressed.pitch < 48;
        if (mode == Mode::Chord)
        {
            const bool own = handBass || byHand (slot, false);
            if (std::abs (d) < 0.01 && (up == 0 || atEnd || isRoot)) return;
            if (std::abs (d) > 0.01 || own)                // sideways, or already timed by hand: from now on it is this one note
            {
                if (voice >= 0 && voice < (int) voicing.size()) pressed.pitch = voicing[(size_t) voice] + lift;
                takeHand (pressed);
                if (handAt < 0) return;
                mode = atEnd ? Mode::HandStretch : Mode::HandMove;
            }
            else
            {
                if (voice < 0) return;
                const int p = juce::jlimit (48, 88, snapped (lastPitch + up, e.mods.isShiftDown()) - lift);
                if (p == voicing[(size_t) voice] || std::find (voicing.begin(), voicing.end(), p) != voicing.end()) return;
                if (! undoSaved) { proc.pushUndo(); undoSaved = true; }
                voicing[(size_t) voice] = p;
                proc.setVoicing (slot, voicing);
                proc.auditionNote (p + lift, part);
                return;
            }
        }
        const auto& c = view.clip.prog[(size_t) slot];
        auto& n = hand[(size_t) handAt];
        const auto was = n;
        if (mode == Mode::HandStretch)
        {
            const double start = c.start + n.start;
            n.length = juce::jlimit (0.125, view.clip.beats - start, std::round (beatAt (e.position.x) * 4.0) / 4.0 - start);
            blockLength = juce::jlimit (0.25, 4.0, std::round (n.length * 4.0) / 4.0);
        }
        else
        {
            n.start = juce::jlimit (0.0, juce::jmax (0.0, c.beats - 0.25), pressed.start - c.start + d);
            if (! isRoot)
            {
                n.pitch = juce::jlimit (handBass ? 24 : 48, handBass ? 52 : 88, up == 0 ? lastPitch : snapped (lastPitch + up, e.mods.isShiftDown()));
                if (n.pitch != was.pitch) proc.auditionNote (n.pitch, part);
            }
        }
        if (n.pitch == was.pitch && std::abs (n.start - was.start) < 1e-6 && std::abs (n.length - was.length) < 1e-6) return;
        if (! undoSaved) { proc.pushUndo(); undoSaved = true; }
        pushHand();
        return;
    }
    if (grabbed < 0 || grabbed >= (int) notes.size()) return;
    auto& n = notes[(size_t) grabbed];
    const double d = std::round ((beatAt (e.position.x) - grabBeat) * 4.0) / 4.0;
    if (mode == Mode::Move)
    {
        n.start = juce::jlimit (0.0, juce::jmax (0.0, view.clip.beats - 0.25), startBeat + d);
        n.pitch = melodyLane().pitch (e.position.y);
        if (n.pitch != lastPitch) { lastPitch = n.pitch; proc.auditionNote (n.pitch); }
    }
    else
    {
        n.length = juce::jlimit (0.125, view.clip.beats - n.start, std::round (beatAt (e.position.x) * 4.0) / 4.0 - n.start);
        lastLength = n.length;
    }
    push();
}
void Roll::mouseUp (const juce::MouseEvent&) { if (barDrag) { barDrag = false; repaint(); return; } if (divider >= 0) { divider = -1; return; } if (selDrag) { selDrag = false; return; } grabbed = -1; handAt = -1; mode = Mode::None; computeRange(); dirty = bedDirty = true; repaint(); }

void Roll::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const bool alone = single();
    const bool zoomKey = e.mods.isCtrlDown() || e.mods.isCommandDown();
    const bool noteVel = e.mods.isAltDown() && hit (e.position) >= 0;
    if ((alone && ! e.mods.isShiftDown() && ! noteVel && w.deltaX == 0.0f && w.deltaY != 0.0f) || zoomKey || (e.mods.isAltDown() && ! alone))     // zoom around the mouse
    {
        if (e.position.x >= (float) gutter && w.deltaY != 0.0f)
        {
            const double at = beatAt (e.position.x), was = span(), frac = juce::jlimit (0.0, 1.0, (at - vStart) / juce::jmax (0.001, was));
            const double base = animView ? tSpan : was, total = view.clip.beats;
            const double want = juce::jlimit (juce::jmin (2.0, total), total, base / std::exp (juce::jlimit (-1.0f, 1.0f, w.deltaY) * 0.55));
            glideTo (at - frac * want, want);
        }
        return;
    }
    if (zoomed() && (e.mods.isShiftDown() || w.deltaX != 0.0f || hit (e.position) < 0))               // slide along the clip
    {
        const double from = animView ? tStart : vStart, sp = animView ? tSpan : span();
        glideTo (from - (w.deltaX != 0.0f ? w.deltaX : w.deltaY) * sp * 0.5, sp);
        return;
    }
    const int h = hit (e.position);
    if (h < 0 || view.live) return;
    const auto now = juce::Time::getMillisecondCounter();
    if (now - lastWheel > 800) proc.pushUndo();
    lastWheel = now;
    auto& n = notes[(size_t) h];
    n.velocity = juce::jlimit (10, 127, n.velocity + juce::roundToInt (w.deltaY * 40.0f));
    push();
}

// ===================================================================== zoom and copy
// The view moves to where it is going a little at a time, so zooming and sliding feel smooth
void Roll::glideTo (double start, double span)
{
    const double total = view.clip.beats;
    tSpan = juce::jlimit (juce::jmin (2.0, total), total, span);
    tStart = juce::jlimit (0.0, juce::jmax (0.0, total - tSpan), start);
    if (vSpan <= 0.0) { vSpan = total; vStart = 0.0; }
    animView = true;
}

void Roll::drawScrollbar (juce::Graphics& g)
{
    if (! barShown()) return;
    const auto r = barRect();
    const double total = view.clip.beats, span = vSpan > 0.0 ? vSpan : total;
    g.setColour (juce::Colours::black.withAlpha (0.30f)); g.fillRoundedRectangle (r, 4.5f);
    const float tw = juce::jmax (30.0f, r.getWidth() * (float) (span / total)), tx = r.getX() + (r.getWidth() - tw) * (total - span > 1e-6 ? (float) (vStart / (total - span)) : 0.0f);
    const bool all = span >= total - 1e-6;
    g.setColour (finish().pale.withAlpha (all ? 0.16f : barDrag ? 0.75f : 0.45f)); g.fillRoundedRectangle (tx, r.getY(), tw, r.getHeight(), 4.5f);
}

void Roll::clampView()
{
    const double total = view.clip.beats;
    if (vSpan > 0.0 && vSpan >= total - 1e-6) vSpan = 0.0;
    if (vSpan <= 0.0) { vStart = 0.0; return; }
    vStart = juce::jlimit (0.0, juce::jmax (0.0, total - vSpan), vStart);
}

void Roll::zoomBy (double factor)
{
    const double total = view.clip.beats, was = animView ? tSpan : span(), from = animView ? tStart : vStart;
    const double centre = from + was * 0.5, want = juce::jlimit (juce::jmin (2.0, total), total, was / factor);
    glideTo (centre - want * 0.5, want);
}

void Roll::zoomFit() { glideTo (0.0, view.clip.beats); }

bool Roll::copyBars()
{
    if (selA < 0) return false;
    const int a = juce::jmin (selA, selB), b = juce::jmax (selA, selB), n = b - a + 1;
    board = {}; board.lane = selLane; board.bars = n;
    const double from = a * 4.0, to = (b + 1) * 4.0;
    auto take = [&] (const std::vector<Note>& set) { for (const auto& nt : set) if (nt.start >= from - 1e-6 && nt.start < to - 1e-6) { Note c = nt; c.start -= from; board.notes.push_back (c); } };
    if (selLane == 0) take (notes);
    else if (selLane == 2) { take (low); for (int k = 0; k < n; ++k) { const int sl = slotAt ((a + k) * 4.0 + 0.01); board.roots.push_back (sl >= 0 && sl < view.clip.numProg ? view.clip.prog[(size_t) sl].root : 0); } }
    else
        for (int k = 0; k < n; ++k)
        {
            Board::Chord c; const int sl = slotAt ((a + k) * 4.0 + 0.01);
            if (sl >= 0 && sl < (int) view.slots.size() && view.slots[(size_t) sl].beats <= 4.01)
            { const auto& s = view.slots[(size_t) sl]; c.ok = true; c.semi = s.semi; c.type = s.type; c.voicing = s.voicing; c.hand = s.chordHand; }
            board.chords.push_back (c);
        }
    static const char* names[] = { "melody", "chords", "bass" };
    if (onSay) onSay ("Copied " + juce::String (n) + (n == 1 ? " bar of " : " bars of ") + names[selLane] + ". Pick a bar and press Paste");
    if (onSelection) onSelection();
    return true;
}

bool Roll::pasteBars()
{
    if (board.lane < 0 || view.live) return false;
    const int bars = (int) std::ceil (view.clip.beats / 4.0 - 1e-6);
    const int dst = selA >= 0 ? juce::jmin (selA, selB) : 0;
    const int n = juce::jmin (board.bars, bars - dst);
    if (n <= 0) { if (onSay) onSay ("There is no room there. Pick an earlier bar"); return false; }
    proc.pushUndo();
    if (board.lane == 1)
    {
        for (int k = 0; k < n; ++k)
        {
            const int to = slotAt ((dst + k) * 4.0 + 0.01);
            if (to < 0 || to >= (int) view.slots.size() || view.slots[(size_t) to].beats > 4.01 || ! board.chords[(size_t) k].ok) continue;
            const auto& c = board.chords[(size_t) k];
            proc.setSlotChord (to, c.semi, c.type, false);
            proc.resetVoicing (to);
            if (! c.voicing.empty()) proc.setVoicing (to, c.voicing);
            if (! c.hand.empty()) proc.setHand (to, false, c.hand);
        }
    }
    else if (board.lane == 2)
    {
        std::map<int, std::vector<Note>> perSlot; std::set<int> skipped;
        for (int k = 0; k < n; ++k)
        {
            const int to = slotAt ((dst + k) * 4.0 + 0.01);
            if (to < 0 || to >= (int) view.slots.size() || view.slots[(size_t) to].beats > 4.01) continue;
            perSlot[to];
            const int dstRoot = view.clip.prog[(size_t) to].root;
            int shift = ((dstRoot - board.roots[(size_t) k]) % 12 + 18) % 12 - 6;
            for (const auto& nt : board.notes)
                if (nt.start >= k * 4.0 - 1e-6 && nt.start < (k + 1) * 4.0 - 1e-6)
                { Note c = nt; c.start = nt.start - k * 4.0; c.pitch = juce::jlimit (24, 60, nt.pitch + shift); perSlot[to].push_back (c); }
        }
        for (auto& kv : perSlot) if (! kv.second.empty()) proc.setHand (kv.first, true, kv.second);
    }
    else
    {
        std::vector<Note> out;
        for (const auto& nt : notes) if (nt.start < dst * 4.0 - 1e-6 || nt.start >= (dst + n) * 4.0 - 1e-6) out.push_back (nt);
        for (const auto& nt : board.notes)
            if (nt.start < n * 4.0 - 1e-6) { Note c = nt; c.start += dst * 4.0; c.length = juce::jmin (c.length, view.clip.beats - c.start); if (c.length > 0.02 && (int) out.size() < maxMelody) out.push_back (c); }
        std::stable_sort (out.begin(), out.end(), [] (const Note& x, const Note& y) { return x.start < y.start; });
        proc.setMelody (out);
    }
    selLane = board.lane;
    selA = juce::jmin (bars - 1, dst + n); selB = selA;           // ready for the next paste, one bar on
    if (onSelection) onSelection();
    if (onSay) onSay ("Pasted");
    repaint();
    return true;
}

bool Roll::keyPressed (const juce::KeyPress& k)
{
    if (! (k.getModifiers().isCommandDown() || k.getModifiers().isCtrlDown())) return false;
    if (k.getKeyCode() == 'C' || k.getKeyCode() == 'c') return copyBars();
    if (k.getKeyCode() == 'V' || k.getKeyCode() == 'v') return pasteBars();
    return false;
}
