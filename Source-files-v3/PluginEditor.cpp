#include "PluginEditor.h"
#include <cmath>

const std::array<Theme, 9>& getThemes()
{
    static const std::array<Theme, 9> t = {{
        { "Ocean",  juce::Colour (0xff12161f), juce::Colour (0xff1e2633), juce::Colour (0xff4aa8ff) },
        { "Purple", juce::Colour (0xff17131f), juce::Colour (0xff272036), juce::Colour (0xffa66bff) },
        { "Pink",   juce::Colour (0xff1d1219), juce::Colour (0xff33202d), juce::Colour (0xffff5fa8) },
        { "Red",    juce::Colour (0xff1c1212), juce::Colour (0xff331f1f), juce::Colour (0xffff4d4d) },
        { "Orange", juce::Colour (0xff1d1610), juce::Colour (0xff33271a), juce::Colour (0xffff9a3c) },
        { "Gold",   juce::Colour (0xff1b1910), juce::Colour (0xff322e19), juce::Colour (0xffffd447) },
        { "Green",  juce::Colour (0xff111c15), juce::Colour (0xff1c3224), juce::Colour (0xff4ade80) },
        { "Teal",   juce::Colour (0xff0f1c1c), juce::Colour (0xff1a3232), juce::Colour (0xff2dd4cf) },
        { "Mono",   juce::Colour (0xff141414), juce::Colour (0xff262626), juce::Colour (0xffe5e5e5) },
    }};
    return t;
}

// ============================================================== PianoRoll
void PianoRoll::setColours (juce::Colour accentColour, juce::Colour bgColour)
{
    accent = accentColour;
    bg = bgColour;
    repaint();
}

void PianoRoll::setPlayhead (bool isRunning, double beats)
{
    if (isRunning != playing || (isRunning && std::abs (beats - playBeats) > 0.01))
    {
        playing = isRunning;
        playBeats = beats;
        repaint();
    }
}

void PianoRoll::updateGeometry()
{
    gridArea = getLocalBounds().withTrimmedLeft (keyW).withTrimmedTop (rulerH);
}

void PianoRoll::computeRange()
{
    const int low = 12 * (int) std::lround (proc.apvts.getRawParameterValue ("lowoct")->load());
    const int rng = (int) std::lround (proc.apvts.getRawParameterValue ("range")->load());
    int lo = low, hi = low + 12 * rng - 1;
    for (const auto& n : snap.melody) { lo = juce::jmin (lo, n.pitch); hi = juce::jmax (hi, n.pitch); }
    for (const auto& n : snap.chords) { lo = juce::jmin (lo, n.pitch); hi = juce::jmax (hi, n.pitch); }
    lowNote = juce::jlimit (0, 127, lo - 2);
    highNote = juce::jlimit (0, 127, hi + 2);
    if (highNote - lowNote < 23) highNote = juce::jmin (127, lowNote + 23);
    if (highNote - lowNote < 23) lowNote = juce::jmax (0, highNote - 23);
}

void PianoRoll::refresh()
{
    if (dragIdx >= 0) return;
    const int v = proc.getVersion();
    if (v == seenVersion) return;
    seenVersion = v;
    proc.getSnapshot (snap);
    scaleMask = proc.getScalePitchClassMask();
    computeRange();
    updateGeometry();
    repaint();
}

double PianoRoll::xToBeat (float x) const
{
    const double total = snap.bars * 4.0;
    return ((double) x - gridArea.getX()) / (double) gridArea.getWidth() * total;
}

float PianoRoll::beatToX (double beat) const
{
    const double total = snap.bars * 4.0;
    return (float) gridArea.getX() + (float) (beat / total * gridArea.getWidth());
}

float PianoRoll::pitchToY (int pitch) const
{
    const float rowH = (float) gridArea.getHeight() / (float) (highNote - lowNote + 1);
    return (float) gridArea.getY() + (float) (highNote - pitch) * rowH;
}

int PianoRoll::yToPitch (float y) const
{
    const float rowH = (float) gridArea.getHeight() / (float) (highNote - lowNote + 1);
    return highNote - (int) std::floor ((y - (float) gridArea.getY()) / rowH);
}

int PianoRoll::hitTest (juce::Point<float> p) const
{
    const float rowH = (float) gridArea.getHeight() / (float) (highNote - lowNote + 1);
    for (int i = (int) snap.melody.size() - 1; i >= 0; --i)
    {
        const auto& n = snap.melody[(size_t) i];
        const float x1 = beatToX (n.start);
        const float x2 = juce::jmax (x1 + 4.0f, beatToX (n.start + n.length));
        const float y = pitchToY (n.pitch);
        if (juce::Rectangle<float> (x1, y, x2 - x1, rowH).contains (p)) return i;
    }
    return -1;
}

void PianoRoll::push()
{
    proc.setMelody (snap.melody);
    seenVersion = proc.getVersion();
    repaint();
}

void PianoRoll::paint (juce::Graphics& g)
{
    updateGeometry();
    g.fillAll (bg.darker (0.4f));
    if (gridArea.isEmpty()) return;

    const int rows = highNote - lowNote + 1;
    const float rowH = (float) gridArea.getHeight() / (float) rows;
    const double total = snap.bars * 4.0;
    const float gx = (float) gridArea.getX(), gw = (float) gridArea.getWidth();

    // rows + piano keys
    for (int p = lowNote; p <= highNote; ++p)
    {
        const int pc = p % 12;
        const bool black = (pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10);
        const bool inScale = ((scaleMask >> pc) & 1) != 0;
        const float y = pitchToY (p);

        juce::Colour c = black ? juce::Colour (0xff0c0e13) : juce::Colour (0xff171b23);
        if (inScale) c = c.interpolatedWith (accent, 0.10f);
        g.setColour (c);
        g.fillRect (gx, y, gw, rowH);

        g.setColour (juce::Colours::white.withAlpha (0.04f));
        g.drawHorizontalLine ((int) y, gx, gx + gw);

        g.setColour (black ? juce::Colour (0xff202020) : juce::Colour (0xffe9e9e9));
        g.fillRect (0.0f, y, (float) keyW - 1.0f, rowH);
        if (pc == 0)
        {
            g.setColour (juce::Colours::black.withAlpha (0.7f));
            g.setFont (juce::FontOptions (juce::jmin (11.0f, rowH + 2.0f)));
            g.drawText ("C" + juce::String (p / 12), 2, (int) y, keyW - 6, (int) juce::jmax (rowH, 10.0f),
                        juce::Justification::centredRight);
        }
    }

    // vertical grid
    const int totalBeats = snap.bars * 4;
    for (int b = 0; b <= totalBeats * 4; ++b)
    {
        const float x = beatToX (b * 0.25);
        const bool bar = (b % 16) == 0, beat = (b % 4) == 0;
        g.setColour (juce::Colours::white.withAlpha (bar ? 0.28f : (beat ? 0.12f : 0.04f)));
        g.drawVerticalLine ((int) x, (float) gridArea.getY(), (float) gridArea.getBottom());
    }

    // ruler: bar numbers + chord names
    g.setColour (bg.brighter (0.05f));
    g.fillRect (gridArea.getX(), 0, gridArea.getWidth(), rulerH);
    g.setFont (juce::FontOptions (9.0f));
    for (int bar = 0; bar < snap.bars; ++bar)
    {
        g.setColour (juce::Colours::white.withAlpha (0.45f));
        g.drawText (juce::String (bar + 1), (int) beatToX (bar * 4.0) + 3, 1, 18, 10, juce::Justification::centredLeft);
    }
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    for (size_t i = 0; i < snap.activeSlots.size(); ++i)
    {
        const double b1 = (double) i * snap.activeBarsPerChord * 4.0;
        const double b2 = b1 + snap.activeBarsPerChord * 4.0;
        const int x1 = (int) beatToX (b1) + 18;
        const int x2 = (int) beatToX (b2) - 2;
        g.setColour (accent);
        g.drawText (MelodyRipperProcessor::chordName (snap.activeSlots[i].root, snap.activeSlots[i].type),
                    x1, 6, juce::jmax (10, x2 - x1), 16, juce::Justification::centredLeft);
    }

    // chord notes (ghosts)
    for (const auto& n : snap.chords)
    {
        const float x1 = beatToX (n.start), x2 = beatToX (n.start + n.length);
        const juce::Rectangle<float> r (x1, pitchToY (n.pitch) + 1.0f, juce::jmax (2.0f, x2 - x1), juce::jmax (2.0f, rowH - 2.0f));
        g.setColour (accent.withAlpha (0.14f));
        g.fillRect (r);
        g.setColour (accent.withAlpha (0.30f));
        g.drawRect (r, 1.0f);
    }

    // melody notes
    for (const auto& n : snap.melody)
    {
        const float x1 = beatToX (n.start);
        const float x2 = juce::jmax (x1 + 4.0f, beatToX (n.start + n.length));
        const juce::Rectangle<float> r (x1, pitchToY (n.pitch) + 1.0f, x2 - x1 - 1.0f, juce::jmax (2.0f, rowH - 2.0f));
        g.setColour (accent.withAlpha (0.55f + 0.45f * (float) n.velocity / 127.0f));
        g.fillRoundedRectangle (r, 2.0f);
        g.setColour (accent.brighter (0.5f));
        g.drawRoundedRectangle (r, 2.0f, 1.0f);
    }

    // playhead
    if (playing)
    {
        const float x = beatToX (playBeats);
        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.drawVerticalLine ((int) x, 0.0f, (float) getHeight());
    }
}

void PianoRoll::mouseDown (const juce::MouseEvent& e)
{
    updateGeometry();
    if (! gridArea.contains (e.getPosition())) return;

    const auto p = e.position;
    const int hit = hitTest (p);
    const double total = snap.bars * 4.0;

    if (e.mods.isPopupMenu() || e.mods.isCtrlDown())
    {
        if (hit >= 0)
        {
            snap.melody.erase (snap.melody.begin() + hit);
            push();
        }
        return;
    }

    if (hit >= 0)
    {
        dragIdx = hit;
        const auto& n = snap.melody[(size_t) hit];
        const float x2 = juce::jmax (beatToX (n.start) + 4.0f, beatToX (n.start + n.length));
        mode = (p.x > x2 - 6.0f) ? Mode::Resize : Mode::Move;
        grabOffset = xToBeat (p.x) - n.start;
        lastLength = n.length;
    }
    else if ((int) snap.melody.size() < 512)
    {
        Note n;
        n.pitch = juce::jlimit (lowNote, highNote, yToPitch (p.y));
        n.start = juce::jlimit (0.0, total - 0.25, std::floor (xToBeat (p.x) * 4.0) / 4.0);
        n.length = juce::jmin (lastLength, total - n.start);
        n.velocity = 96;
        snap.melody.push_back (n);
        dragIdx = (int) snap.melody.size() - 1;
        mode = Mode::Move;
        grabOffset = 0.0;
        push();
    }
}

void PianoRoll::mouseDrag (const juce::MouseEvent& e)
{
    if (dragIdx < 0 || dragIdx >= (int) snap.melody.size()) return;

    auto& n = snap.melody[(size_t) dragIdx];
    const double total = snap.bars * 4.0;
    const auto p = e.position;

    if (mode == Mode::Move)
    {
        const double s = std::round ((xToBeat (p.x) - grabOffset) * 4.0) / 4.0;
        n.start = juce::jlimit (0.0, juce::jmax (0.0, total - n.length), s);
        n.pitch = juce::jlimit (lowNote, highNote, yToPitch (p.y));
    }
    else if (mode == Mode::Resize)
    {
        const double end = std::round (xToBeat (p.x) * 4.0) / 4.0;
        n.length = juce::jlimit (0.25, total - n.start, end - n.start);
        lastLength = n.length;
    }
    push();
}

void PianoRoll::mouseUp (const juce::MouseEvent&)
{
    dragIdx = -1;
    mode = Mode::None;
}

// =========================================================== MidiDragHandle
void MidiDragHandle::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (panel);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (accent);
    g.drawRoundedRectangle (r, 6.0f, 1.5f);
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText (text, getLocalBounds(), juce::Justification::centred);
}

void MidiDragHandle::mouseDrag (const juce::MouseEvent& e)
{
    if (started || e.getDistanceFromDragStart() < 6 || ! makeFile) return;
    started = true;
    const auto f = makeFile();
    if (f.existsAsFile())
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
}

// ================================================================== Editor
MelodyRipperEditor::MelodyRipperEditor (MelodyRipperProcessor& p)
    : AudioProcessorEditor (&p), processor (p), roll (p)
{
    setSize (900, 640);
    setLookAndFeel (&laf);

    // tabs
    for (auto* b : { &melodyTabBtn, &chordsTabBtn })
    {
        b->setClickingTogglesState (true);
        b->setRadioGroupId (101);
        addAndMakeVisible (*b);
    }
    melodyTabBtn.setToggleState (true, juce::dontSendNotification);
    melodyTabBtn.onClick = [this] { setTab (false); };
    chordsTabBtn.onClick = [this] { setTab (true); };

    previewBtn.setClickingTogglesState (true);
    previewBtn.onClick = [this] { processor.previewOn = previewBtn.getToggleState(); };
    addAndMakeVisible (previewBtn);

    // combo boxes
    setupCombo (themeBox,  "theme",  "Color");
    setupCombo (genreBox,  "genre",  "Genre");
    setupCombo (keyBox,    "key",    "Key");
    setupCombo (scaleBox,  "scale",  "Scale");
    setupCombo (sourceBox, "source", "Chords from");
    setupCombo (outputBox, "output", "Play");
    setupCombo (chordsBox, "chords", "Chords");
    setupCombo (barsBox,   "barsper", "Bars per chord");

    genreBox.onChange = [this] { processor.applyGenrePreset (genreBox.getSelectedItemIndex()); };

    // knobs
    setupKnob (densitySl, "Density");
    setupKnob (leapSl,    "Leaps");
    setupKnob (gateSl,    "Note length");
    setupKnob (swingSl,   "Swing");
    setupKnob (lowOctSl,  "Low octave");
    setupKnob (rangeSl,   "Range (oct)");

    genreAtt   = std::make_unique<ComboAttachment> (processor.apvts, "genre",   genreBox);
    themeAtt   = std::make_unique<ComboAttachment> (processor.apvts, "theme",   themeBox);
    keyAtt     = std::make_unique<ComboAttachment> (processor.apvts, "key",     keyBox);
    scaleAtt   = std::make_unique<ComboAttachment> (processor.apvts, "scale",   scaleBox);
    sourceAtt  = std::make_unique<ComboAttachment> (processor.apvts, "source",  sourceBox);
    outputAtt  = std::make_unique<ComboAttachment> (processor.apvts, "output",  outputBox);
    chordsAtt  = std::make_unique<ComboAttachment> (processor.apvts, "chords",  chordsBox);
    barsAtt    = std::make_unique<ComboAttachment> (processor.apvts, "barsper", barsBox);
    densityAtt = std::make_unique<SliderAttachment> (processor.apvts, "density", densitySl);
    leapAtt    = std::make_unique<SliderAttachment> (processor.apvts, "leap",    leapSl);
    gateAtt    = std::make_unique<SliderAttachment> (processor.apvts, "gate",    gateSl);
    swingAtt   = std::make_unique<SliderAttachment> (processor.apvts, "swing",   swingSl);
    lowOctAtt  = std::make_unique<SliderAttachment> (processor.apvts, "lowoct",  lowOctSl);
    rangeAtt   = std::make_unique<SliderAttachment> (processor.apvts, "range",   rangeSl);

    // chord cards
    const auto names = MelodyRipperProcessor::getNoteNames();
    const auto types = MelodyRipperProcessor::getChordTypeLongNames();
    for (size_t i = 0; i < 8; ++i)
    {
        chordRoot[i].addItemList (names, 1);
        chordType[i].addItemList (types, 1);
        addChildComponent (chordRoot[i]);
        addChildComponent (chordType[i]);
        auto change = [this, i]
        {
            processor.setChord ((int) i, chordRoot[i].getSelectedItemIndex(), chordType[i].getSelectedItemIndex());
        };
        chordRoot[i].onChange = change;
        chordType[i].onChange = change;
        captions.push_back ({ &chordRoot[i], "Chord " + juce::String ((int) i + 1), false });
    }

    // buttons
    addAndMakeVisible (generateBtn);
    addAndMakeVisible (newProgBtn);
    addAndMakeVisible (saveMelodyBtn);
    addAndMakeVisible (saveChordsBtn);
    generateBtn.onClick = [this] { randomiseParam ("seed", 9999); };
    newProgBtn.onClick  = [this] { randomiseParam ("progseed", 9999); };
    saveMelodyBtn.onClick = [this] { saveMidi (false); };
    saveChordsBtn.onClick = [this] { saveMidi (true); };

    // piano roll + drag handles
    addAndMakeVisible (roll);
    dragMelody.text = "Drag melody MIDI";
    dragChords.text = "Drag chords MIDI";
    const auto tempFolder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("MelodyRipper");
    dragMelody.makeFile = [this, tempFolder] { return processor.writeMidiFile (false, tempFolder); };
    dragChords.makeFile = [this, tempFolder] { return processor.writeMidiFile (true, tempFolder); };
    addAndMakeVisible (dragMelody);
    addAndMakeVisible (dragChords);

    applyTheme (themeBox.getSelectedItemIndex() < 0 ? 0 : themeBox.getSelectedItemIndex());
    setTab (false);
    syncChordCards();
    roll.refresh();
    startTimerHz (30);
}

MelodyRipperEditor::~MelodyRipperEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void MelodyRipperEditor::setupCombo (juce::ComboBox& box, const juce::String& paramId, const juce::String& caption)
{
    if (auto* param = processor.apvts.getParameter (paramId))
        box.addItemList (param->getAllValueStrings(), 1);
    addAndMakeVisible (box);
    if (caption.isNotEmpty()) captions.push_back ({ &box, caption, false });
}

void MelodyRipperEditor::setupKnob (juce::Slider& s, const juce::String& caption)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 16);
    s.setNumDecimalPlacesToDisplay (0);
    addAndMakeVisible (s);
    captions.push_back ({ &s, caption, true });
}

void MelodyRipperEditor::randomiseParam (const char* id, int maxValue)
{
    if (auto* prm = processor.apvts.getParameter (id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 ((float) juce::Random::getSystemRandom().nextInt (maxValue + 1)));
        prm->endChangeGesture();
    }
}

void MelodyRipperEditor::saveMidi (bool chords)
{
    const auto folder = juce::File::getSpecialLocation (juce::File::userDesktopDirectory).getChildFile ("Melody Ripper MIDI");
    const auto f = processor.writeMidiFile (chords, folder);
    statusText = f.existsAsFile() ? "Saved to Desktop/Melody Ripper MIDI: " + f.getFileName()
                                  : "Nothing to save yet";
    statusTicks = 180;
    repaint();
}

void MelodyRipperEditor::setTab (bool chords)
{
    chordsTab = chords;
    melodyTabBtn.setToggleState (! chords, juce::dontSendNotification);
    chordsTabBtn.setToggleState (chords, juce::dontSendNotification);
    updateVisibility();
    resized();
    repaint();
}

void MelodyRipperEditor::updateVisibility()
{
    for (auto* s : { &densitySl, &leapSl, &gateSl, &swingSl, &lowOctSl, &rangeSl })
        s->setVisible (! chordsTab);
    generateBtn.setVisible (! chordsTab);

    chordsBox.setVisible (chordsTab);
    barsBox.setVisible (chordsTab);
    newProgBtn.setVisible (chordsTab);

    const int count = chordsBox.getSelectedItemIndex() + 1;
    for (int i = 0; i < 8; ++i)
    {
        chordRoot[(size_t) i].setVisible (chordsTab && i < count);
        chordType[(size_t) i].setVisible (chordsTab && i < count);
    }
}

void MelodyRipperEditor::syncChordCards()
{
    processor.getSnapshot (cardSnap);
    for (size_t i = 0; i < 8; ++i)
        if (i < cardSnap.slots.size())
        {
            chordRoot[i].setSelectedItemIndex (cardSnap.slots[i].root, juce::dontSendNotification);
            chordType[i].setSelectedItemIndex (cardSnap.slots[i].type, juce::dontSendNotification);
        }
}

void MelodyRipperEditor::applyTheme (int index)
{
    index = juce::jlimit (0, (int) getThemes().size() - 1, index);
    appliedTheme = index;
    theme = getThemes()[(size_t) index];

    laf.setColour (juce::ComboBox::backgroundColourId, theme.panel.brighter (0.08f));
    laf.setColour (juce::ComboBox::textColourId, juce::Colours::white);
    laf.setColour (juce::ComboBox::outlineColourId, theme.accent.withAlpha (0.5f));
    laf.setColour (juce::ComboBox::arrowColourId, theme.accent);
    laf.setColour (juce::ComboBox::buttonColourId, theme.panel);
    laf.setColour (juce::PopupMenu::backgroundColourId, theme.panel);
    laf.setColour (juce::PopupMenu::textColourId, juce::Colours::white);
    laf.setColour (juce::PopupMenu::highlightedBackgroundColourId, theme.accent);
    laf.setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::black);
    laf.setColour (juce::TextButton::buttonColourId, theme.panel.brighter (0.12f));
    laf.setColour (juce::TextButton::buttonOnColourId, theme.accent);
    laf.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    laf.setColour (juce::TextButton::textColourOnId, juce::Colours::black);
    laf.setColour (juce::Slider::rotarySliderFillColourId, theme.accent);
    laf.setColour (juce::Slider::rotarySliderOutlineColourId, theme.bg.brighter (0.2f));
    laf.setColour (juce::Slider::thumbColourId, juce::Colours::white);
    laf.setColour (juce::Slider::textBoxTextColourId, juce::Colours::white);
    laf.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    laf.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);

    roll.setColours (theme.accent, theme.bg);
    for (auto* h : { &dragMelody, &dragChords })
    {
        h->panel = theme.panel;
        h->accent = theme.accent;
        h->repaint();
    }
    sendLookAndFeelChange();
    repaint();
}

void MelodyRipperEditor::timerCallback()
{
    processor.regenerateIfNeeded();
    roll.refresh();
    roll.setPlayhead (processor.running.load(), processor.loopPosBeats.load());

    const int v = processor.getVersion();
    if (v != uiVersion)
    {
        uiVersion = v;
        syncChordCards();
        updateVisibility();
    }

    if (themeBox.getSelectedItemIndex() != appliedTheme && themeBox.getSelectedItemIndex() >= 0)
        applyTheme (themeBox.getSelectedItemIndex());

    const bool progMode = sourceBox.getSelectedItemIndex() == 1;
    outputBox.setEnabled (progMode);

    const int gi = genreBox.getSelectedItemIndex();
    auto chordNow = processor.getChordText();
    bool needRepaint = false;
    if (gi != shownGenre) { shownGenre = gi; needRepaint = true; }
    if (chordNow != shownChord) { shownChord = chordNow; needRepaint = true; }
    if (statusTicks > 0 && --statusTicks == 0) { statusText = {}; needRepaint = true; }
    if (needRepaint) repaint();
}

void MelodyRipperEditor::paint (juce::Graphics& g)
{
    g.fillAll (theme.bg);

    g.setColour (theme.panel);
    g.fillRect (0, 0, getWidth(), 48);
    g.fillRoundedRectangle (12.0f, 108.0f, (float) getWidth() - 24.0f, 124.0f, 8.0f);

    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("Melody Ripper", 20, 8, 170, 32, juce::Justification::centredLeft);

    if (sourceBox.getSelectedItemIndex() == 0)
    {
        g.setColour (theme.accent);
        g.setFont (juce::FontOptions (18.0f, juce::Font::bold));
        g.drawText (shownChord, 190, 8, 76, 32, juce::Justification::centredLeft);
    }

    g.setColour (juce::Colours::white.withAlpha (0.6f));
    g.setFont (juce::FontOptions (12.0f));
    for (const auto& c : captions)
        if (c.comp->isVisible())
        {
            const auto b = c.comp->getBounds();
            g.drawText (c.text, b.getX(), b.getY() - 16, b.getWidth(), 14,
                        c.centred ? juce::Justification::centred : juce::Justification::centredLeft);
        }

    g.setColour (theme.accent.withAlpha (0.85f));
    g.drawText ("Typical tempo: " + MelodyRipperProcessor::getGenreTempoText (juce::jmax (0, genreBox.getSelectedItemIndex())),
                getWidth() - 160, 76, 140, 26, juce::Justification::centredRight);

    if (! chordsTab)
    {
        const int seed = (int) std::lround (processor.apvts.getRawParameterValue ("seed")->load());
        g.setColour (juce::Colours::white.withAlpha (0.6f));
        g.drawText ("Seed " + juce::String (seed), generateBtn.getX(), generateBtn.getBottom() + 6,
                    generateBtn.getWidth(), 16, juce::Justification::centred);
    }
    else
    {
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.drawText ("Edit any chord. The melody rebuilds around it.", 400, 124, 470, 26, juce::Justification::centredLeft);
    }

    g.setColour (juce::Colours::white.withAlpha (0.75f));
    g.drawText (statusText, 665, 582, 220, 34, juce::Justification::centredLeft);

    g.setColour (juce::Colours::white.withAlpha (0.4f));
    g.setFont (juce::FontOptions (11.0f));
    g.drawText ("Click empty space = add note   |   drag = move   |   drag right edge = resize   |   right-click = delete",
                20, 618, 860, 16, juce::Justification::centredLeft);
}

void MelodyRipperEditor::resized()
{
    const int W = getWidth();

    melodyTabBtn.setBounds (270, 10, 90, 28);
    chordsTabBtn.setBounds (365, 10, 90, 28);
    previewBtn.setBounds (470, 10, 90, 28);
    themeBox.setBounds (W - 170, 14, 150, 26);

    genreBox.setBounds (20, 76, 150, 26);
    keyBox.setBounds (185, 76, 70, 26);
    scaleBox.setBounds (270, 76, 150, 26);
    sourceBox.setBounds (435, 76, 140, 26);
    outputBox.setBounds (590, 76, 140, 26);

    // melody tab: knobs
    int x = 30;
    for (auto* s : { &densitySl, &leapSl, &gateSl, &swingSl, &lowOctSl, &rangeSl })
    {
        s->setBounds (x, 130, 80, 94);
        x += 92;
    }
    generateBtn.setBounds (620, 134, 160, 34);

    // chords tab
    chordsBox.setBounds (30, 124, 70, 26);
    barsBox.setBounds (115, 124, 100, 26);
    newProgBtn.setBounds (235, 124, 150, 26);
    for (int i = 0; i < 8; ++i)
    {
        chordRoot[(size_t) i].setBounds (22 + i * 108, 172, 98, 24);
        chordType[(size_t) i].setBounds (22 + i * 108, 200, 98, 24);
    }

    roll.setBounds (20, 240, W - 40, 330);

    dragMelody.setBounds (20, 582, 175, 34);
    dragChords.setBounds (205, 582, 175, 34);
    saveMelodyBtn.setBounds (395, 582, 125, 34);
    saveChordsBtn.setBounds (528, 582, 125, 34);
}
