#include "Reels.h"
#include <cmath>
using namespace look;
using J = juce::Justification;

static constexpr float stepAngle = 1.62f;       // radians between two chords on a reel
static constexpr float gap = 6.0f;              // steel collar between reels

static int wrap (int i, int n) { return n > 0 ? ((i % n) + n) % n : 0; }

juce::Rectangle<float> Reels::boundsOf (int i) const
{
    const auto& r = reels[(size_t) i];
    const float w = (float) getWidth(), k = w / (float) view.clip.beats;
    return { (float) r.start * k, 0, (float) r.beats * k, (float) getHeight() };
}
int Reels::at (float x) const
{
    for (int i = 0; i < (int) reels.size(); ++i) if (boundsOf (i).withY (-1e4f).withHeight (2e4f).contains (x, 0)) return i;
    return -1;
}
bool Reels::spinning() const { for (auto& r : reels) if (r.t < 1) return true; return false; }

void Reels::update (const View& v, bool spin)
{
    const auto old = std::move (reels);
    view = v;
    reels.clear();
    const int n = v.clip.numProg;
    for (int i = 0; i < n; ++i)
    {
        const auto& c = v.clip.prog[(size_t) i];
        Reel r;
        if (i < (int) old.size()) r = old[(size_t) i];
        r.start = c.start; r.beats = c.beats;

        const bool live = v.live || i >= (int) v.slots.size();
        const theory::ProgChord now { c.semi, live ? c.type : v.slots[(size_t) i].type, 4 };
        r.locked = ! live && v.slots[(size_t) i].locked;

        const bool same = ! r.ring.empty() && r.ring[(size_t) wrap (r.shown, (int) r.ring.size())].semi == now.semi
                                           && r.ring[(size_t) wrap (r.shown, (int) r.ring.size())].type == now.type;
        if (! same)
        {
            auto ring = live ? std::vector<theory::ProgChord> { now } : proc.alternatives (i);
            if (ring.empty()) ring.push_back (now);
            if (spin && ring.size() > 2)
            {
                // run down the reel and stop on the new chord, one after another from the left
                const int laps = 7 + i * 2;
                r.ring = std::move (ring);
                r.from = r.pos = (float) -laps; r.t = 0; r.dur = 0.55f + 0.085f * (float) i;
            }
            else { r.ring = std::move (ring); r.pos = 0; r.t = 1; }
            r.target = 0; r.shown = 0;
        }
        reels.push_back (std::move (r));
    }
    repaint();
}

void Reels::setPlayhead (bool on, double b) { if (on != playing) repaint(); playing = on; beat = b; }

bool Reels::tick (float dt)
{
    bool any = false;
    for (int i = 0; i < (int) reels.size(); ++i)
    {
        auto& r = reels[(size_t) i];
        if (r.t < 1)
        {
            r.t = juce::jmin (1.0f, r.t + dt / r.dur);
            const float e = 1 - std::pow (1 - r.t, 3.0f);
            const float knock = r.t > 0.72f ? std::sin ((r.t - 0.72f) / 0.28f * juce::MathConstants<float>::pi) * 0.10f : 0;   // it overshoots, then settles
            r.pos = r.from + (r.target - r.from) * e + knock;
            any = true;
        }
        else if (dragging != i && std::abs (r.pos - r.target) > 0.002f)
        {
            r.pos += (r.target - r.pos) * juce::jmin (1.0f, dt * 18.0f);
            any = true;
        }
        const bool on = playing && beat >= r.start && beat < r.start + r.beats;
        const float g0 = r.glow;
        r.glow += ((on ? 1.0f : 0.0f) - r.glow) * juce::jmin (1.0f, dt * (on ? 25.0f : 7.0f));
        any |= std::abs (g0 - r.glow) > 0.003f;
    }
    if (any) repaint();
    return any;
}

void Reels::drawReel (juce::Graphics& g, int i)
{
    const auto& r = reels[(size_t) i];
    auto b = boundsOf (i).reduced (gap / 2, 0);
    const float cy = b.getCentreY(), R = b.getHeight() * 0.5f * 1.03f;
    const int n = (int) r.ring.size();

    g.saveState();
    g.reduceClipRegion (b.getSmallestIntegerContainer());
    const int mid = (int) std::lround (r.pos);
    const float speed = r.t < 1 ? 1 - r.t : 0;

    for (int k = mid - 2; k <= mid + 2; ++k)
    {
        const float a = ((float) k - r.pos) * stepAngle, a1 = a - stepAngle / 2, a2 = a + stepAngle / 2;
        if (a2 < -1.55f || a1 > 1.55f) continue;
        const float y1 = cy + R * std::sin (juce::jmax (-1.55f, a1)), y2 = cy + R * std::sin (juce::jmin (1.55f, a2));
        const auto& c = r.ring[(size_t) wrap (k, n)];
        const bool hand = ! view.live && i < (int) view.slots.size() && ! view.slots[(size_t) i].voicing.empty() && wrap (k, n) == wrap (r.shown, n);
        const int type = view.live ? c.type : hand ? view.clip.prog[(size_t) i].type : proc.effectiveType (c.semi, c.type);
        const bool odd = hand && theory::chordMask (view.clip.prog[(size_t) i].root, type) != view.clip.prog[(size_t) i].mask;       // no textbook name for these notes
        const auto col = finish().hi.interpolatedWith (finish().lo, 0.30f).interpolatedWith (finish().accent, 0.30f * r.glow);
        const auto tone = finish().pale;

        g.setColour (col);
        g.fillRect (b.getX(), y1, b.getWidth(), y2 - y1 + 0.5f);
        g.setColour (juce::Colours::black.withAlpha (0.50f)); g.fillRect (b.getX(), y1, b.getWidth(), 1.2f);      // seam between panels
        g.setColour (juce::Colours::white.withAlpha (0.12f)); g.fillRect (b.getX(), y1 + 1.2f, b.getWidth(), 1.0f);

        // lettering wraps with the surface
        const float squash = std::cos (a);
        if (squash < 0.12f) continue;
        g.saveState();
        g.addTransform (juce::AffineTransform::translation (0, -cy).scaled (1, squash).translated (0, cy + R * std::sin (a)));

        const bool narrow = b.getWidth() < 92;
        const auto name = theory::noteNameInKey (c.semi, view.key, view.minorKey);
        const juce::String suffix = type < 0 ? juce::String ("?") : juce::String (theory::chordType (type).suffix) + (odd ? "*" : "");
        float size = juce::jmin (40.0f, b.getHeight() * 0.66f);
        auto f1 = display (size), f2 = display (size * 0.66f);
        float w = musicWidth (f1, name) + (suffix.isEmpty() ? 0 : musicWidth (f2, suffix) + 2);
        const float room = b.getWidth() - (narrow ? 8 : 84);
        if (w > room) { size *= room / w; f1 = display (size); f2 = display (size * 0.66f); w = room; }
        const float base = cy + size * 0.27f;
        float x = b.getCentreX() - w / 2;
        g.setColour (tone.withAlpha (speed > 0.35f ? 0.55f : 1.0f));
        music (g, f1, name, x, base);
        if (suffix.isNotEmpty()) music (g, f2, suffix, x + musicWidth (f1, name) + 2, base - (suffix == "m" ? 0 : size * 0.06f));
        g.restoreState();
    }
    if (r.glow > 0.01f)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.10f * r.glow), b.getCentre(), juce::Colours::transparentWhite, { b.getRight() + 10, cy }, true));
        g.fillRect (b);
    }
    cylinder (g, b);

    g.restoreState();
    const bool over = i == hot && ! view.live && b.getWidth() > 84;
    if (r.locked || over)                                    // padlock on the left
    {
        const juce::Point<float> ce (b.getX() + 20, cy);
        if (r.locked) { g.setColour (finish().accent); g.fillEllipse (juce::Rectangle<float> (26, 26).withCentre (ce)); }
        juce::Path sh; sh.addCentredArc (ce.x + (r.locked ? 0 : 3.2f), ce.y - 2, 3.4f, 4.2f, 0, -1.57f, 1.57f, true);
        g.setColour (r.locked ? ink : finish().pale.withAlpha (0.8f)); g.strokePath (sh, juce::PathStrokeType (1.9f));
        g.fillRoundedRectangle (ce.x - 5.4f, ce.y - 1.6f, 10.8f, 7.6f, 1.8f);
    }
    if (over)                                                // next and previous on the right
        for (int s : { -1, 1 })
        {
            juce::Path p; const float y = cy + (float) s * 9, x = b.getRight() - 20;
            p.startNewSubPath (x - 6, y - (float) s * 2.5f); p.lineTo (x, y + (float) s * 2.5f); p.lineTo (x + 6, y - (float) s * 2.5f);
            g.setColour (finish().pale); g.strokePath (p, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
}

void Reels::paint (juce::Graphics& g)
{
    begin (*this);
    const auto full = getLocalBounds().toFloat();
    if (reels.empty())
    {
        auto r = full.reduced (gap / 2, 0);
        g.setColour (finish().lo.interpolatedWith (finish().hi, 0.35f)); g.fillRect (r);
        g.setColour (juce::Colours::white); g.setFont (display (26)); g.drawText ("Hold a chord on your keyboard", r, J::centred);
        cylinder (g, r);
        return;
    }
    const auto clip = g.getClipBounds().toFloat();
    for (int i = 0; i < (int) reels.size(); ++i)
    {
        const auto b = boundsOf (i);
        if (! b.intersects (clip)) continue;
        metal (g, { b.getX() - gap / 2, 0, gap, b.getHeight() });
        if (i == (int) reels.size() - 1) metal (g, { b.getRight() - gap / 2, 0, gap, b.getHeight() });
        drawReel (g, i);
    }
}

// ================================================================ interaction
juce::String Reels::hint() const
{
    if (view.live) return "Hold a chord on your keyboard and the melody follows it";
    if (hot >= 0 && hot < (int) reels.size() && reels[(size_t) hot].locked) return "Locked. Spin leaves this one alone";
    return "Scroll to change this chord. Click to hear it. Right-click for more";
}
void Reels::mouseMove (const juce::MouseEvent& e) { const int i = at (e.position.x); if (i != hot) { hot = i; repaint(); } }
void Reels::mouseExit (const juce::MouseEvent&)   { hot = -1; repaint(); }

void Reels::beginTurn (int i)
{
    // Re-rank the neighbours for the progression as it stands now.
    auto& r = reels[(size_t) i];
    r.t = 1;
    auto ring = proc.alternatives (i);
    if (! ring.empty()) { r.ring = std::move (ring); r.pos -= r.target; if (std::abs (r.pos) > 1) r.pos = 0; r.target = 0; r.shown = 0; }
    proc.pushUndo();
}

void Reels::turnTo (int i, int step)
{
    auto& r = reels[(size_t) i];
    if (step == r.shown) return;
    r.shown = step;
    const auto c = r.ring[(size_t) wrap (step, (int) r.ring.size())];
    proc.setSlotChord (i, c.semi, c.type, false);
    if (! proc.running.load()) proc.auditionChord (c.semi, c.type);
}

void Reels::mouseDown (const juce::MouseEvent& e)
{
    moved = turning = false;
    if (view.live) return;
    const int i = at (e.position.x);
    if (i < 0) return;
    if (e.mods.isPopupMenu()) { menu (i); return; }
    const auto b = boundsOf (i);
    if (e.position.x < b.getX() + 38 && b.getWidth() > 84) { proc.toggleLock (i); return; }
    if (e.position.x > b.getRight() - 38 && b.getWidth() > 84)
    {
        beginTurn (i);
        auto& r = reels[(size_t) i];
        r.target += e.position.y < b.getCentreY() ? -1.0f : 1.0f;
        turnTo (i, (int) r.target);
        return;
    }
    dragging = i;
    dragFrom = 0;
}
void Reels::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging < 0 || dragging >= (int) reels.size()) return;
    if (! moved && std::abs (e.getDistanceFromDragStartY()) < 4) return;
    auto& r = reels[(size_t) dragging];
    if (! moved) { moved = true; beginTurn (dragging); dragFrom = r.pos; }
    r.pos = dragFrom - (float) e.getDistanceFromDragStartY() / (30.0f);
    r.target = std::round (r.pos);
    turnTo (dragging, (int) r.target);
    repaint();
}
void Reels::mouseUp (const juce::MouseEvent&)
{
    if (dragging >= 0 && ! moved && dragging < (int) view.slots.size())
        proc.auditionSlot (dragging);
    dragging = -1;
    repaint();
}
void Reels::mouseDoubleClick (const juce::MouseEvent& e) { const int i = at (e.position.x); if (i >= 0 && ! view.live) menu (i); }
void Reels::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const int i = at (e.position.x);
    if (i < 0 || view.live) return;
    const auto now = juce::Time::getMillisecondCounter();
    if (now - lastWheel > 700 || hot != i) { beginTurn (i); wheel = 0; hot = i; }
    lastWheel = now;
    wheel -= w.deltaY * (w.isSmooth ? 2.2f : 4.0f);
    const float whole = juce::jlimit (-1.0f, 1.0f, std::trunc (wheel));
    if (whole == 0.0f) return;
    wheel = 0;
    auto& r = reels[(size_t) i];
    r.target += whole;
    turnTo (i, (int) r.target);
}

void Reels::menu (int i)
{
    if (i >= (int) view.slots.size()) return;
    const auto slot = view.slots[(size_t) i];
    juce::PopupMenu m;
    m.addSectionHeader ("Chord " + juce::String (i + 1));
    for (int s = 0; s < 12; ++s)
    {
        juce::PopupMenu q;
        for (int t = 0; t < theory::numChordTypes(); ++t)
        {
            if (t == 19 ) q.addColumnBreak();
            q.addItem (1000 + s * 100 + t, theory::chordNameInKey (s, t, view.key, view.minorKey) + "   " + theory::chordType (t).longName, true, s == slot.semi && t == slot.type);
        }
        if (s == 6) m.addColumnBreak();
        m.addSubMenu (theory::noteNameInKey (s, view.key, view.minorKey), q, true, nullptr, s == slot.semi);
    }
    m.addSeparator();
    juce::PopupMenu len;
    const double lens[] = { 2, 4, 8, 16 }; const char* names[] = { "Half a bar", "1 bar", "2 bars", "4 bars" };
    for (int k = 0; k < 4; ++k) len.addItem (10 + k, names[k], true, std::abs (slot.beats - lens[k]) < 0.01);
    m.addSubMenu ("Length", len);
    m.addItem (2, slot.locked ? "Unlock" : "Lock this chord");
    if (slot.edited()) m.addItem (4, "Put the original notes back");
    m.addItem (3, "Remove", view.slots.size() > 1);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withParentComponent (getTopLevelComponent() == this ? nullptr : findParentComponentOfClass<juce::AudioProcessorEditor>())
                       .withTargetScreenArea (localAreaToGlobal (boundsOf (i).getSmallestIntegerContainer())),
        [this, i, safe = juce::Component::SafePointer<Reels> (this)] (int id)
        {
            if (safe == nullptr || id == 0) return;
            if (id >= 1000) { const int s = (id - 1000) / 100, t = (id - 1000) % 100; proc.setSlotChord (i, s, t); proc.auditionChord (s, t); }
            else if (id >= 10) { const double l[] = { 2, 4, 8, 16 }; proc.setSlotBeats (i, l[id - 10]); }
            else if (id == 2) proc.toggleLock (i);
            else if (id == 3) proc.removeSlot (i);
            else if (id == 4) proc.resetVoicing (i);
        });
}
