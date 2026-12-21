#include "Sheet.h"
using namespace look;
using J = juce::Justification;

Sheet::Sheet (MelodyRipperProcessor& p) : proc (p)
{
    viewport.setViewedComponent (&list, false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (14);
    addAndMakeVisible (viewport);
    search.setFont (text (15));
    search.setJustification (J::centredLeft);
    search.setIndents (14, 0);
    search.onTextChange = [this] { rebuildList(); };
    search.onEscapeKey = [this] { close(); };
    addAndMakeVisible (search);
    setVisible (false);
}

void Sheet::open (Page p)
{
    if (showing && current == p) { close(); return; }
    current = p; showing = true;
    if (p == Page::Songbook) loaded = -1;
    search.setText ({}, juce::dontSendNotification);
    resized();
    rebuildList();
    setVisible (true);
    toFront (false);
    repaint();
}
void Sheet::close() { showing = false; if (onClose) onClose(); }

bool Sheet::tick (float dt)
{
    const float want = showing ? 1.0f : 0.0f;
    if (std::abs (slide - want) < 0.001f) { if (slide != want) { slide = want; if (! showing) setVisible (false); return true; } return false; }
    slide += (want - slide) * juce::jmin (1.0f, dt * 15.0f);
    return true;
}

void Sheet::refresh (const View& v) { view = v; repaint(); list.repaint(); }

juce::StringArray Sheet::tabs() const
{
    juce::StringArray t;
    if (current == Page::Songbook) { t.add ("Everything"); t.addArray (theory::collections()); }
    if (current == Page::Scales)   { t = theory::scaleGroups(); }
    return t;
}
void Sheet::chooseTab (int i) { (current == Page::Songbook ? songTab : scaleTab) = i; viewport.setViewPosition (0, 0); rebuildList(); repaint(); }

void Sheet::rebuildList()
{
    list.items.clear();
    const auto q = search.getText().trim().toLowerCase();
    if (current == Page::Songbook)
    {
        const auto& lib = theory::library();
        for (int i = 0; i < (int) lib.size(); ++i)
        {
            const auto& p = lib[(size_t) i];
            const bool in = songTab == 0 || (p.tags >> (songTab - 1)) & 1;
            const bool match = q.isEmpty() || (p.name + " " + p.roman + " " + p.note).toLowerCase().contains (q);
            if (match && (in || q.isNotEmpty())) list.items.push_back (i);
        }
        list.setSize (viewport.getWidth() - 14, juce::jmax (1, (int) list.items.size() * List::rowH));
    }
    else if (current == Page::Scales)
    {
        const auto& sc = theory::scales();
        for (int i = 0; i < (int) sc.size(); ++i)
            if (i != theory::customScaleIndex && (q.isEmpty() ? sc[(size_t) i].group == scaleTab : sc[(size_t) i].name.toLowerCase().contains (q))) list.items.push_back (i);
        list.setSize (viewport.getWidth() - 14, juce::jmax (1, (((int) list.items.size() + List::cols - 1) / List::cols) * List::cellH));
    }
    list.repaint();
}

void Sheet::resized()
{
    const bool song = current == Page::Songbook, sc = current == Page::Scales;
    viewport.setVisible (song || sc);
    search.setVisible (song || sc);
    search.setBounds (getWidth() - 400, 18, 270, 32);
    if (song) viewport.setBounds (212, 66, getWidth() - 224, getHeight() - 76);
    if (sc)   viewport.setBounds (212, 236, getWidth() - 224, getHeight() - 246);
}

juce::Rectangle<float> Sheet::tabArea (int i) const
{
    const float h = juce::jmin (32.0f, ((float) getHeight() - 78) / (float) juce::jmax (1, tabs().size()));
    return { 18, 66 + (float) i * h, 184, h };
}
juce::Rectangle<float> Sheet::keyArea (int semi) const
{
    const float w = 72; return { 214 + (float) semi * w, 98, w - 6, 92 };
}
juce::Rectangle<float> Sheet::tileArea (int i) const
{
    const int cols = 6, rows = ((int) genres().size() + cols - 1) / cols; const float w = ((float) getWidth() - 48) / (float) cols, h = ((float) getHeight() - 92) / (float) rows;
    return juce::Rectangle<float> (24 + (float) (i % cols) * w, 76 + (float) (i / cols) * h, w, h).reduced (6);
}

// =================================================================== painting
static void helpText (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title, const juce::StringArray& lines, bool numbered)
{
    g.setColour (finish().pale); g.setFont (display (21)); g.drawText (title, r.removeFromTop (34), J::centredLeft);
    int n = 1;
    for (const auto& l : lines)
    {
        juce::AttributedString a; a.setJustification (J::topLeft); a.setLineSpacing (3.0f);
        a.append (l, text (15.5f), finish().pale);
        juce::TextLayout t; t.createLayout (a, r.getWidth() - 36);
        auto row = r.removeFromTop (t.getHeight() + 13);
        if (numbered)
        {
            auto dot = juce::Rectangle<float> (24, 24).withPosition (row.getX(), row.getY() - 2);
            dome (g, dot, 12, finish().hi, 0, 0, 9);
            g.setColour (finish().pale); g.setFont (bold (14)); g.drawText (juce::String (n++), dot, J::centred);
        }
        else { g.setColour (finish().accent); g.fillEllipse (juce::Rectangle<float> (6, 6).withCentre ({ row.getX() + 12, row.getY() + 9 })); }
        t.draw (g, row.withTrimmedLeft (36));
    }
}

void Sheet::paint (juce::Graphics& g)
{
    begin (*this);
    plate (g, panel().reduced (2, 0).withTrimmedTop (6), 10, 1.4f);

    static const char* titles[] = { "Pick a genre", "The songbook", "Every scale", "How this works" };
    g.setColour (finish().pale); g.setFont (display (27));
    g.drawText (titles[(int) current], juce::Rectangle<float> (26, 16, 400, 36), J::centredLeft);
    if (current == Page::Songbook)
    {
        g.setFont (text (15)); g.setColour (finish().pale.withAlpha (0.75f));
        g.drawText (juce::String (theory::library().size()) + " progressions, shown in your key. Click one to load and hear it.", juce::Rectangle<float> (214, 18, 520, 34), J::centredLeft);
    }
    if (search.isVisible())
    {
        const auto b = search.getBounds().toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.10f)); g.fillRoundedRectangle (b, 16);
        g.setColour (finish().pale.withAlpha (0.35f)); g.drawRoundedRectangle (b.reduced (0.5f), 16, 1);
        if (search.isEmpty()) { g.setColour (finish().pale.withAlpha (0.6f)); g.setFont (text (15)); g.drawText (current == Page::Scales ? "Search all scales" : "Search names, songs or numerals", b.reduced (16, 0), J::centredLeft); }
    }
    dome (g, closeArea().reduced (2), 6, finish().accent, 0, 0);
    g.setColour (inkOn (finish().accent)); g.setFont (display (17)); g.drawText ("Done", closeArea(), J::centred);

    const auto t = tabs();
    const int sel = current == Page::Songbook ? songTab : scaleTab;
    for (int i = 0; i < t.size(); ++i)
    {
        const auto r = tabArea (i);
        const bool on = i == sel && search.isEmpty();
        if (on) dome (g, r.reduced (1, 2), 9, finish().hi, 0, 0, 8);
        else if (i == hotTab) { g.setColour (finish().hi.withAlpha (0.5f)); g.fillRoundedRectangle (r.reduced (1, 2), 9); }
        g.setColour (on ? inkOn (finish().hi) : finish().pale);
        g.setFont (on ? bold (15) : text (15));
        g.drawText (t[i], r.reduced (12, 0), J::centredLeft);
    }

    if (current == Page::Scales)
    {
        const bool custom = proc.param ("scale") == theory::customScaleIndex;
        g.setFont (text (15)); g.setColour (finish().pale.withAlpha (0.75f));
        g.drawText ("Choose one below, or build your own: switch notes on and off.", juce::Rectangle<float> (214, 18, 520, 34), J::centredLeft);
        g.setColour (finish().pale); g.setFont (bold (16));
        const auto name = custom ? juce::String ("Your own scale") : theory::scales()[(size_t) proc.param ("scale")].name;
        musicIn (g, bold (16), theory::keyName (view.key, view.minorKey) + " " + name, { 216, 68, 700, 24 }, J::centredLeft);
        for (int i = 0; i < 12; ++i)
        {
            const bool on = (view.scaleMask >> i) & 1;
            const auto r = keyArea (i);
            const auto col = i == 0 ? finish().accent : on ? finish().hi.brighter (0.15f) : finish().deep.interpolatedWith (finish().lo, 0.4f);
            dome (g, on ? r : r.translated (0, 1), 11, col, on ? 0.0f : 0.4f, i == hotKey ? 0.4f : 0, 11);
            g.setColour (on ? inkOn (col) : finish().pale.withAlpha (0.65f));
            musicIn (g, display (25), theory::noteNameInKey (i, view.key, view.minorKey), r.withTrimmedBottom (22), J::centred);
            static const char* deg[] = { "1", "b2", "2", "b3", "3", "4", "#4", "5", "b6", "6", "b7", "7" };
            musicIn (g, bold (13), deg[i], r.withTop (r.getBottom() - 30), J::centred);
        }
        g.setColour (finish().pale.withAlpha (0.15f)); g.fillRect (214.0f, 218.0f, (float) getWidth() - 240, 1.0f);
    }

    if (current == Page::Genres)
        for (int i = 0; i < (int) genres().size(); ++i)
        {
            const auto r = tileArea (i);
            const bool on = i == proc.param ("genre");
            if (on) dome (g, r, 6, finish().accent, 0, 0);
            else if (i == hotTile) { g.setColour (finish().hi.withAlpha (0.5f)); g.fillRoundedRectangle (r, 6); }
            g.setColour (on ? inkOn (finish().accent) : finish().pale);
            musicIn (g, display (25), genres()[(size_t) i].name, r.reduced (8, 0), J::centred);
        }

    if (current == Page::Help)
    {
        const float w = ((float) getWidth() - 100) / 3;
        helpText (g, { 28, 72, w, 400 }, "Start here", {
            "Pick a genre at the top. The key and scale can stay as they are.",
            "Press the big Spin button. Each spin gives new chords, a new melody and a new bass line. Keep spinning until something grabs you.",
            "Press play to hear it. Click a part to add it to the mix, right-click to take it out (greyed means out).",
            "Not quite right? Click the dice in one lane to spin only that part, or use the dropdowns under the rolls to change its mood and feel.",
            "Drag Rip all into your song for the MIDI, or Audio for a WAV of how it sounds." }, true);
        helpText (g, { 50 + w, 72, w, 400 }, "Play it through your synth in FL", {
            "Open this plugin's wrapper settings (the gear) and set the MIDI output port to 1.",
            "Open your synth's wrapper settings and set its MIDI input port to 1.",
            "In a lane's header, set Sound to Off so you only hear your synth.",
            "Press play in FL." }, true);
        helpText (g, { 72 + 2 * w, 72, w, 400 }, "Good to know", {
            "Essentials keeps things simple. Flip the switch to Studio for every knob, and Runs for little piano and guitar flourishes.",
            "Each lane has its own sound, volume and dice at the top right. Drag any note, click to add one, right-click to remove one.",
            "The colour follows the music: dusky for dark chords, golden for bright ones. Tweak can fix it to one colour.",
            "Undo goes back a hundred steps.",
            "Grand piano: Salamander by Alexander Holm, CC BY 3.0. Basses: PBF and D. Smolken, public domain." }, false);
    }
}

void Sheet::List::paint (juce::Graphics& g)
{
    begin (*this);
    const auto clip = g.getClipBounds();
    if (items.empty()) { g.setColour (finish().pale.withAlpha (0.7f)); g.setFont (text (16)); g.drawText ("Nothing matches. Try a shorter word.", getLocalBounds().withHeight (40), J::centredLeft); return; }

    if (sheet.current == Page::Scales)
    {
        const float w = (float) getWidth() / cols;
        for (int i = 0; i < (int) items.size(); ++i)
        {
            const juce::Rectangle<float> r ((float) (i % cols) * w, (float) (i / cols * cellH), w, (float) cellH);
            if (! r.toNearestInt().intersects (clip)) continue;
            const bool on = sheet.proc.param ("scale") == items[(size_t) i];
            if (on) dome (g, r.reduced (3), 10, finish().hi, 0, 0, 8);
            else if (i == hot) { g.setColour (finish().hi.withAlpha (0.5f)); g.fillRoundedRectangle (r.reduced (3), 10); }
            g.setColour (on ? inkOn (finish().hi) : finish().pale); g.setFont (on ? bold (15) : text (15));
            g.drawFittedText (theory::scales()[(size_t) items[(size_t) i]].name, r.reduced (14, 0).toNearestInt(), J::centredLeft, 1, 0.85f);
        }
        return;
    }

    for (int i = clip.getY() / rowH; i < (int) items.size() && i * rowH < clip.getBottom(); ++i)
    {
        const auto& p = theory::library()[(size_t) items[(size_t) i]];
        const juce::Rectangle<float> r (0, (float) (i * rowH), (float) getWidth(), (float) rowH);
        const bool on = sheet.loaded == items[(size_t) i];
        if (on || i == hot) { g.setColour (finish().hi.withAlpha (on ? 0.55f : 0.35f)); g.fillRoundedRectangle (r.reduced (2, 1), 10); }
        else { g.setColour (finish().pale.withAlpha (0.10f)); g.fillRect (12.0f, r.getBottom() - 0.5f, r.getWidth() - 24, 1.0f); }

        auto name = juce::Rectangle<float> (14, r.getY(), 230, r.getHeight());
        g.setColour (finish().pale);
        g.setFont (bold (16));
        const bool hasNote = p.note.isNotEmpty();
        g.drawFittedText (p.name, (hasNote ? name.withTrimmedBottom (18).translated (0, 3) : name).toNearestInt(), J::centredLeft, 1, 0.8f);
        if (hasNote) { g.setColour (finish().pale.withAlpha (0.70f)); g.setFont (text (13)); g.drawFittedText (p.note, name.withTrimmedTop (24).translated (0, -1).toNearestInt(), J::centredLeft, 1, 0.8f); }

        // the progression itself, in colour and in your key
        double total = 0; for (auto& c : p.chords) total += c.beats;
        const float x0 = 256, room = addButton (i).getX() - 12 - x0;
        float x = x0;
        for (const auto& c : p.chords)
        {
            const float w = juce::jmin (room * (float) (c.beats / total), 150.0f * (float) juce::jmax (1.0, c.beats / 8.0));
            const juce::Rectangle<float> b (x, r.getY() + 9, w - 3, r.getHeight() - 18);
            const auto col = finish().hi.interpolatedWith (finish().lo, i == hot || on ? 0.0f : 0.45f);
            g.setColour (juce::Colours::black.withAlpha (0.25f)); g.fillRoundedRectangle (b.translated (0, 1.8f), 3);
            g.setGradientFill (juce::ColourGradient (col.brighter (0.15f), 0, b.getY(), col.darker (0.16f), 0, b.getBottom(), false)); g.fillRoundedRectangle (b, 3);
            g.setColour (inkOn (col));
            musicIn (g, display (21), theory::chordNameInKey (c.semi, c.type, sheet.view.key, p.minor), b.reduced (5, 0), J::centred);
            x += w;
        }
        const auto a = addButton (i);
        const bool ah = i == hot && hotAdd;
        g.setColour (ah ? finish().accent : finish().pale.withAlpha (i == hot ? 0.85f : 0.45f));
        if (ah) g.fillRoundedRectangle (a, 14); else g.drawRoundedRectangle (a.reduced (0.7f), 14, 1.4f);
        g.setColour (ah ? inkOn (finish().accent) : finish().pale.withAlpha (i == hot ? 1.0f : 0.75f)); g.setFont (bold (14)); g.drawText ("Add to end", a, J::centred);
    }
}

// ================================================================ interaction
int Sheet::List::indexAt (juce::Point<int> p) const
{
    const int i = sheet.current == Page::Scales ? (p.y / cellH) * cols + juce::jlimit (0, cols - 1, p.x * cols / juce::jmax (1, getWidth())) : p.y / rowH;
    return i >= 0 && i < (int) items.size() ? i : -1;
}
void Sheet::List::mouseMove (const juce::MouseEvent& e)
{
    const int i = indexAt (e.getPosition());
    const bool a = sheet.current == Page::Songbook && i >= 0 && addButton (i).contains (e.position);
    if (i != hot || a != hotAdd) { hot = i; hotAdd = a; repaint(); }
}
juce::String Sheet::List::hint() const
{
    if (sheet.current == Page::Scales) return "Click a scale and the melody moves into it";
    return hotAdd ? "Chain this after the chords you already have" : "Click to load this progression and hear it";
}
void Sheet::List::mouseUp (const juce::MouseEvent& e)
{
    const int i = indexAt (e.getPosition());
    if (i < 0 || e.mouseWasDraggedSinceMouseDown()) return;
    const int id = items[(size_t) i];
    if (sheet.current == Page::Scales)
    {
        if (sheet.willChange) sheet.willChange (false, false);
        sheet.proc.setScale (id);
        return;
    }
    const bool add = addButton (i).contains (e.position);
    if (sheet.willChange) sheet.willChange (true, false);
    sheet.loaded = add ? -1 : id;
    sheet.proc.loadProgression (id, add);
    if (! sheet.proc.hostPlaying.load()) sheet.proc.previewOn = true;
}

void Sheet::mouseMove (const juce::MouseEvent& e)
{
    int t = -1, k = -1, q = -1;
    for (int i = 0; i < tabs().size(); ++i) if (tabArea (i).contains (e.position)) t = i;
    if (current == Page::Scales) for (int i = 0; i < 12; ++i) if (keyArea (i).contains (e.position)) k = i;
    if (current == Page::Genres) for (int i = 0; i < (int) genres().size(); ++i) if (tileArea (i).contains (e.position)) q = i;
    if (t != hotTab || k != hotKey || q != hotTile) { hotTab = t; hotKey = k; hotTile = q; repaint(); }
}
void Sheet::mouseDown (const juce::MouseEvent& e)
{
    if (closeArea().contains (e.position)) { close(); return; }
    mouseMove (e);
    if (hotTab >= 0) { search.setText ({}, juce::dontSendNotification); chooseTab (hotTab); }
    if (hotKey > 0)  { if (willChange) willChange (false, false); proc.setCustomScale (view.scaleMask ^ (1 << hotKey)); }
    if (hotTile >= 0) { if (willChange) willChange (true, true); proc.setGenre (hotTile); if (! proc.hostPlaying.load()) proc.previewOn = true; close(); }
}
