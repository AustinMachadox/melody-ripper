#include "PluginEditor.h"
#include <cmath>
using namespace look;
using J = juce::Justification;
using Parts = MelodyRipperProcessor::Parts;

static const juce::Rectangle<float> well { 24, 72, 1152, 456 };
static constexpr int rollX = 30, rollW = 1140;

static juce::Colour quietMetal() { return finish().lo.interpolatedWith (finish().hi, 0.6f); }

// ====================================================================== stage
MelodyRipperEditor::Stage::Stage (MelodyRipperEditor& e)
    : ed (e), proc (e.proc), reels (e.proc), roll (e.proc), tiles (e.proc), sheet (e.proc), hear (e.proc), fader (e.proc)
{
    setComponentID ("stage");
    auto name = [this] (const char* id) { return [this, id] { return proc.apvts.getParameter (id)->getCurrentValueAsText(); }; };
    auto stepper = [this] (const char* id) { return [this, id] (int d)
    {
        auto* p = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id));
        const int n = p->choices.size();
        if (juce::String (id) == "bassfeel") { proc.choose (id, (p->getIndex() + d + n) % n); return; }
        proc.pushUndo();
        proc.setParam (id, (float) ((p->getIndex() + d + n) % n));
        proc.regenerateIfNeeded();
    }; };

    // ---- what kind of music
    genre.value = name ("genre"); genre.size = 27; genre.big = true;
    genre.onOpen = [this] { sheet.open (Sheet::Page::Genres); };
    genre.onStep = [this] (int d) { ed.spinChords = ed.spinMelody = true; const int n = (int) genres().size(); proc.setGenre ((proc.param ("genre") + d + n) % n); };
    genre.help = "Choose the style";
    key.caption = "Key"; key.value = [this] { return theory::keyName (ed.view.key, ed.view.minorKey); };
    key.onOpen = [this]
    {
        const juce::Component::SafePointer<juce::Component> safe (this);
        juce::PopupMenu m;
        for (int i = 0; i < 12; ++i) m.addItem (i + 1, theory::keyName (i, ed.view.minorKey), true, i == proc.param ("key"));
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&key).withParentComponent (&ed), [this, safe] (int r) { if (safe != nullptr && r > 0) proc.setKey (r - 1); });
    };
    key.onStep = [this] (int d) { proc.setKey ((proc.param ("key") - d + 12) % 12); };
    key.help = "The key. Everything moves together";
    scale.caption = "Scale"; scale.value = name ("scale");
    scale.onOpen = [this] { sheet.open (Sheet::Page::Scales); };
    scale.onStep = [this] (int d) { const int n = (int) theory::scales().size(); proc.setScale ((proc.param ("scale") + d + n) % n); };
    scale.help = "Every named scale, or build your own";

    auto tiny = [] (Dome& d, Dome::Icon i, const char* h) { d.icon = i; d.radius = 17; d.help = h; d.colour = quietMetal; };
    tiny (undo, Dome::Icon::Undo, "Undo"); undo.onClick = [this] { proc.undo(); };
    tiny (redo, Dome::Icon::Redo, "Redo"); redo.onClick = [this] { proc.redo(); };
    tiny (help, Dome::Icon::Help, "How this works"); help.onClick = [this] { sheet.open (Sheet::Page::Help); };
    tweakBtn.label = "Tweak"; tweakBtn.radius = 6; tweakBtn.fontSize = 21; tweakBtn.colour = quietMetal; tweakBtn.help = "Shape the sound and the melody in more detail";
    tweakBtn.onClick = [this] { ed.showTweak (! tweak.showing); };

    // ---- lane controls
    auto lane = [] (Dome& d, const char* label, const char* h) { d.quiet = true; d.margin = 4; d.label = label; d.help = h; };
    lane (newMelody, "New", "A new melody over these chords"); newMelody.onClick = [this] { ed.spinMelody = true; proc.newMelody(); };
    lane (clear, "Clear", "Wipe the whole melody. Undo brings it back"); clear.onClick = [this] { ed.spinMelody = true; proc.clearMelody(); };
    lane (newChords, "New", "New chords. Locked ones stay"); newChords.onClick = [this] { ed.spinChords = true; proc.newChords(); };
    lane (minus, "-", "Remove the last chord"); minus.onClick = [this] { proc.removeSlot ((int) ed.view.slots.size() - 1); };
    lane (plus, "+", "Add a chord that fits"); plus.onClick = [this] { proc.addSlot(); };
    rhythm.caption = "Chord rhythm"; rhythm.size = 16;
    rhythm.value = [this] { return proc.apvts.getParameter (proc.hears (Parts::Chords) ? "chordstyle" : "bassfeel")->getCurrentValueAsText() + (tiles.isVisible() ? "   (close)" : "   (change)"); };
    rhythm.help = "How the chords are played: held, strummed, picked and so on. Click to open the choices";
    rhythm.onOpen = [this] { tiles.setVisible (! tiles.isVisible()); if (tiles.isVisible()) tiles.toFront (false); rhythm.repaint(); };
    tiles.popup = true; tiles.setVisible (false); tiles.onPicked = [this] { tiles.setVisible (false); rhythm.repaint(); };
    auto spinLane = [this] (Dome& d, const char* label, int part, const char* h)
    { d.label = label; d.help = h; d.fun = true; d.onClick = [this, part] { if (part == Parts::Melody) ed.spinMelody = true; else ed.spinChords = true; proc.spinPart (part); if (! proc.hostPlaying.load()) proc.previewOn = true; }; };
    spinLane (spinMel, "Spin melody", Parts::Melody, "A new melody only. The chords and bass stay");
    spinLane (spinChord, "Spin chords", Parts::Chords, "New chords only. Locked ones stay");
    spinLane (spinBass, "Spin bass", Parts::Bass, "A new bass line only");
    lane (zoomOut, "-", "Zoom out. Ctrl and the mouse wheel does the same"); zoomOut.onClick = [this] { roll.zoomBy (1.0 / 1.6); };
    lane (zoomIn, "+", "Zoom in on the notes. Ctrl and the mouse wheel does the same. The wheel then slides along"); zoomIn.onClick = [this] { roll.zoomBy (1.6); };
    lane (zoomFit, "Fit", "Show the whole clip"); zoomFit.onClick = [this] { roll.zoomFit(); };
    lane (copyBars, "Copy", "Copy the selected bars into the bars that follow. Press again to keep filling"); copyBars.onClick = [this] { roll.copyForward(); };
    selectBars.label = "Select"; selectBars.help = "Drag across bars to pick them, then press Copy"; selectBars.state = [this] { return roll.selectMode(); }; selectBars.onClick = [this] { roll.setSelectMode (! roll.selectMode()); placeLanes(); };
    roll.onSelection = [this] { placeLanes(); repaint(); };
    roll.onSay = [this] (const juce::String& s) { ed.say (s, 2.5f); };
    keep.label = "Keep"; keep.help = "Hold on to this melody when you spin"; keep.state = [this] { return ed.view.keepMelody; }; keep.onClick = [this] { proc.setKeepMelody (! ed.view.keepMelody); };
    song.value = [this] { return ed.view.progName; }; song.size = 15;
    song.onOpen = [this] { sheet.open (Sheet::Page::Songbook); };
    song.help = "Browse 240 progressions";
    melSound.caption = "Sound"; melSound.size = 15; melSound.value = name ("melsound"); melSound.help = "Give the melody its own sound";
    melSound.onOpen = [this] { ed.menuFor (melSound, "melsound", { 0, 6, 13, 2, 7, 8, 3, 4, 5, 10, 11, 9, 12, 1 }); };
    bassSound.caption = "Sound"; bassSound.size = 15; bassSound.value = [this] { const int i = proc.param ("basssound"); return i <= 1 ? juce::String ("Fits the genre") : proc.apvts.getParameter ("basssound")->getCurrentValueAsText(); };
    bassSound.help = "Which bass plays the line"; bassSound.onOpen = [this] { ed.menuFor (bassSound, "basssound", { 1, 2, 3, 4, 5 }); };
    bassFeel.caption = "Plays"; bassFeel.size = 15; bassFeel.value = name ("bassfeel"); bassFeel.onStep = stepper ("bassfeel");
    bassFeel.help = "How the bass is played"; bassFeel.onOpen = [this] { ed.menuFor (bassFeel, "bassfeel"); };

    // ---- how it sounds
    speed.options = { "1/4", "1/8", "1/8 T", "1/16" }; speed.size = 15; speed.help = "Speed of the pattern. For strums, how fast the hand moves";
    speed.current = [this] { return proc.param ("rate"); };
    speed.onPick = [this] (int i) { proc.choose ("rate", i); tiles.repaint(); };
    rich.caption = "Chords"; rich.value = name ("richness"); rich.onStep = stepper ("richness"); rich.onOpen = [this] { ed.menuFor (rich, "richness"); };
    rich.help = "How many notes are stacked in each chord";
    sound.caption = "Sound"; // it belongs to the leading part: chords if they are on, then bass, then melody
    sound.value = [this] { return proc.hears (Parts::Chords) ? proc.apvts.getParameter ("sound")->getCurrentValueAsText() : proc.hears (Parts::Bass) ? bassSound.value() : melSound.value(); };
    sound.onOpen = [this] { if (proc.hears (Parts::Chords)) ed.menuFor (sound, "sound", { 5, 12, 1, 6, 7, 2, 3, 4, 0 }); else if (proc.hears (Parts::Bass)) ed.menuFor (sound, "basssound", { 1, 2, 3, 4, 5 }); else melSound.onOpen(); };
    sound.help = "The built-in sound. Turn it off when the MIDI is playing another plugin";

    play.icon = Dome::Icon::Play; play.radius = 60; play.colour = quietMetal; play.help = "Play the loop. It also follows your DAW";
    play.onClick = [this] { proc.previewOn = ! proc.previewOn.load(); };
    hear.onPick = [this] (int mix) { proc.setParam ("parts", (float) mix); ed.seen = -1; };
    hear.onFade = [this]
    {
        const int i = hear.fading();
        fader.setVisible (i >= 0);
        if (i < 0) return;
        fader.part = i;
        const auto at = hear.getPosition() + hear.speaker (i).getCentre().toInt();
        fader.setBounds (at.x - 44, at.y - 226, 88, 204);
        fader.repaint();
    };
    spin.label = "Spin"; spin.radius = 8; spin.fontSize = 50; spin.fun = true;
    spin.onClick = [this] { ed.spinChords = proc.spinsChords(); ed.spinMelody = proc.hearsMelody() && ! (ed.view.keepMelody && proc.spinsChords()); proc.spin(); if (! proc.hostPlaying.load()) proc.previewOn = true; };

    const auto temp = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("MelodyRipper");
    ticket.label = "Rip it"; ticket.view = &ed.view;
    ticket.help = "Drag into your playlist or piano roll. You get whatever is switched on. Click to save a .mid on your desktop";
    ticket.makeFile = [this, temp] { return proc.writeMidiFile (proc.parts(), temp); };
    ticket.onSave = [this]
    {
        const auto f = proc.writeMidiFile (proc.parts(), juce::File::getSpecialLocation (juce::File::userDesktopDirectory).getChildFile ("Melody Ripper MIDI"));
        ed.say (f.existsAsFile() ? "Saved to your desktop, in Melody Ripper MIDI" : "There are no notes to save yet", 4);
    };

    // ---- the drawer
    source.caption = "Chords from"; source.value = [this] { return juce::String (proc.param ("source") == 0 ? "My keyboard" : "The reels"); };
    source.onOpen = [this] { proc.pushUndo(); proc.setParam ("source", proc.param ("source") == 0 ? 1.0f : 0.0f); ed.seen = -1; };
    source.help = "Use the chords on the reels, or whatever chord you hold down";
    length.caption = "Each chord lasts"; length.value = name ("barsper"); length.onStep = stepper ("barsper"); length.onOpen = [this] { ed.menuFor (length, "barsper"); };
    length.help = "Right-click a single chord to change just that one";
    colour.caption = "Colour"; colour.value = name ("theme"); colour.onOpen = [this] { ed.menuFor (colour, "theme", { 9, 0, 1, 2, 3, 4, 5, 6, 7, 8 }); };
    colour.help = "Let the colour follow the music, or fix it";
    resetKnobs.label = "Reset knobs"; resetKnobs.quiet = true; resetKnobs.margin = 4;
    resetKnobs.help = "Put every knob back to where it started. Double-click a single knob to reset just that one";
    resetKnobs.onClick = [this] { proc.pushUndo(); for (auto& k : knobs) if (k != nullptr) k->reset(); proc.regenerateIfNeeded(); ed.seen = -1; };
    colourLevel.caption = "How much colour"; colourLevel.value = name ("colourlevel"); colourLevel.onStep = stepper ("colourlevel"); colourLevel.onOpen = [this] { ed.menuFor (colourLevel, "colourlevel"); };
    colourLevel.help = "Full colour paints the whole window. Balanced keeps the colour for the notes and buttons. Minimal and None go greyer";
    auto gcId = [this] { static std::string s; s = ("gc" + juce::String (proc.param ("genre"))).toStdString(); return s.c_str(); };
    genreColour.caption = "This genre's colour"; genreColour.value = [this, gcId] { return proc.apvts.getParameter (gcId())->getCurrentValueAsText(); };
    genreColour.onStep = [this, gcId] (int d) { const char* id = gcId(); auto* p = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id)); proc.setParam (id, (float) ((p->getIndex() + d + p->choices.size()) % p->choices.size())); genreColour.repaint(); };
    genreColour.onOpen = [this, gcId] { ed.menuFor (genreColour, gcId()); };
    genreColour.help = "Pick the colour this genre always wears, for example hip hop red or country orange. Needs Colour set to Follow the music";
    instrument.caption = "Melody plays like"; instrument.value = name ("instrument"); instrument.onStep = stepper ("instrument"); instrument.onOpen = [this] { ed.menuFor (instrument, "instrument"); };
    instrument.help = "Write the melody the way a guitarist, flautist and so on would play it. Anything leaves it open";
    voicing.caption = "Chord voicing"; voicing.value = name ("voicing"); voicing.onStep = stepper ("voicing"); voicing.onOpen = [this] { ed.menuFor (voicing, "voicing"); };
    voicing.help = "Guitar shapes: chords a hand can really hold on six strings, open chords low down and barres higher up";
    bass.label = "Root note under the chords"; bass.help = "Adds the root an octave below. The bass takes over when it is on"; bass.state = [this] { return proc.param ("bass") != 0; };
    bass.onClick = [this] { proc.pushUndo(); proc.setParam ("bass", proc.param ("bass") ? 0.0f : 1.0f); proc.regenerateIfNeeded(); };
    done.label = "Done"; done.radius = 6; done.fontSize = 20; done.colour = [] { return finish().accent; }; done.onClick = [this] { ed.showTweak (false); };

    auto percent = [] (int v) { return juce::String (v) + "%"; };
    struct K { const char* id; const char* name; const char* help; std::function<juce::String (int)> f; };
    const K ks[] = { { "density", "Notes", "Fewer notes, or more", percent }, { "leap", "Jumps", "Smooth steps, or big leaps", percent },
                     { "gate", "Length", "Short and plucky, or long and held", percent }, { "swing", "Swing", "Push the off-beats late", percent },
                     { "repeat", "Repeat", "How often the hook comes back", percent }, { "human", "Feel", "Loosen the timing and loudness", percent },
                     { "lowoct", "Octave", "How high the melody sits", [] (int v) { return "C" + juce::String (v); } },
                     { "range", "Range", "How far up it can climb", [] (int v) { return juce::String (v) + (v == 1 ? " octave" : " octaves"); } },
                     { "tone", "Tone", "Dark and soft, or open and bright", percent }, { "bloom", "Bloom", "From a quick strike to a slow swell", percent },
                     { "space", "Space", "From close and dry to a big room", percent }, { "soundvol", "Level", "Loudness of the built-in sound", percent } };
    for (size_t i = 0; i < knobs.size(); ++i)
    {
        knobs[i] = std::make_unique<Knob> (proc, ks[i].id, ks[i].name, ks[i].f);
        knobs[i]->help = ks[i].help; knobs[i]->setTitle (ks[i].name);
        tweak.addAndMakeVisible (*knobs[i]);
    }

    for (auto* c : std::initializer_list<juce::Component*> { &genre, &key, &scale, &undo, &redo, &help, &tweakBtn, &reels, &roll, &speed, &rich, &sound, &play, &hear, &spin, &ticket,
                                                             &newMelody, &clear, &keep, &zoomOut, &zoomIn, &zoomFit, &copyBars, &selectBars, &rhythm, &spinMel, &spinChord, &spinBass, &tiles, &melSound, &newChords, &song, &minus, &plus, &bassSound, &bassFeel }) addAndMakeVisible (*c);
    for (auto* c : std::initializer_list<juce::Component*> { &source, &length, &colour, &colourLevel, &genreColour, &resetKnobs, &instrument, &voicing, &bass, &done }) tweak.addAndMakeVisible (*c);
    addChildComponent (tweak);
    addChildComponent (fader);
    addChildComponent (sheet);
    roll.onLayout = [this] { placeLanes(); };
    sheet.willChange = [this] (bool r, bool d) { ed.spinChords |= r; ed.spinMelody |= d; };
    struct T { juce::Component* c; const char* t; };
    for (const auto& t : { T { &genre, "Genre" }, T { &key, "Key" }, T { &scale, "Scale" }, T { &song, "Songbook" }, T { &spin, "Spin" }, T { &play, "Play" }, T { &hear, "Chords, melody, bass or all" },
                           T { &clear, "Clear melody" }, T { &tiles, "How the chords are played" }, T { &speed, "Speed" }, T { &sound, "Sound" } }) t.c->setTitle (t.t);
}

void MelodyRipperEditor::Stage::resized()
{
    genre.setBounds (262, 12, 214, 54); key.setBounds (480, 14, 106, 50); scale.setBounds (586, 14, 264, 50);
    undo.setBounds (900, 12, 54, 54); redo.setBounds (940, 12, 54, 54); help.setBounds (980, 12, 54, 54); tweakBtn.setBounds (1040, 10, 144, 58);
    reels.setBounds (rollX + Roll::gutter, 78, rollW - Roll::gutter, 52);
    roll.setBounds (rollX, 134, rollW, 388);
    placeLanes();

    tiles.setBounds (20, 436, 744, 92);
    rhythm.setBounds (20, 534, 744, 40);
    spinMel.setBounds (20, 580, 242, 48); spinChord.setBounds (269, 580, 242, 48); spinBass.setBounds (518, 580, 246, 48);
    speed.setBounds (778, 534, 400, 46); rich.setBounds (778, 582, 178, 44); sound.setBounds (956, 582, 222, 44);
    play.setBounds (20, 636, 100, 100); hear.setBounds (122, 652, 424, 68); spin.setBounds (540, 636, 412, 100); ticket.setBounds (944, 636, 240, 100);

    tweak.setBounds (24, 404, 1152, 344);
    source.setBounds (22, 58, 330, 42); length.setBounds (22, 104, 330, 42); colour.setBounds (22, 150, 330, 42); colourLevel.setBounds (22, 196, 330, 42); genreColour.setBounds (22, 242, 330, 42);
    for (size_t i = 8; i < 12; ++i) knobs[i]->setBounds (412 + (int) ((i - 8) % 2) * 92, 66 + (int) ((i - 8) / 2) * 108, 92, 96);
    for (size_t i = 0; i < 8; ++i) knobs[i]->setBounds (690 + (int) (i % 4) * 106, 66 + (int) (i / 4) * 108, 106, 96);
    instrument.setBounds (690, 286, 424, 46); voicing.setBounds (22, 288, 330, 42); bass.setBounds (420, 298, 250, 28);
    done.setBounds (1030, 4, 118, 56); resetKnobs.setBounds (880, 10, 136, 44);
    sheet.setBounds (24, 308, 1152, 440);
}

void MelodyRipperEditor::Stage::placeLanes()
{
    const bool m = roll.open (0), c = roll.open (1), b = roll.open (2), chordsOn = proc.hears (Parts::Chords);
    auto y = [this] (int i) { return roll.getY() + juce::roundToInt (roll.laneTop (i)); };
    for (auto* k : std::initializer_list<juce::Component*> { &newMelody, &clear, &keep }) k->setVisible (m);
    melSound.setVisible (m && proc.parts() != Parts::Melody);
    rhythm.setVisible (chordsOn || proc.hears (Parts::Bass));
    if (! rhythm.isVisible()) tiles.setVisible (false);
    spinMel.setVisible (proc.hears (Parts::Melody)); spinChord.setVisible (chordsOn); spinBass.setVisible (proc.hears (Parts::Bass));
    newMelody.setBounds (rollX + 112, y (0) + 1, 70, 34); clear.setBounds (rollX + 180, y (0) + 1, 74, 34); keep.setBounds (rollX + 262, y (0) + 3, 90, 30);
    melSound.setBounds (rollX + rollW - 274, y (0), 272, 36);
    // zoom and bar copy live in the header of the first lane that is showing
    const int top = m ? y (0) : c ? y (1) : y (2);
    const bool any = m || c || b;
    for (auto* k : std::initializer_list<juce::Component*> { &zoomOut, &zoomIn, &zoomFit, &selectBars }) k->setVisible (any);
    copyBars.setVisible (any && roll.hasSelection());
    const int x0 = rollX + (m ? 366 : 270);
    selectBars.setBounds (x0, top + 3, 84, 30); copyBars.setBounds (x0 + 90, top + 1, 66, 34);
    zoomOut.setBounds (x0 + 170, top + 1, 38, 34); zoomIn.setBounds (x0 + 210, top + 1, 38, 34); zoomFit.setBounds (x0 + 250, top + 1, 46, 34);

    const int home = y (c || ! b ? 1 : 2);                  // with the chords off, their buttons move in with the bass
    newChords.setBounds (rollX + 112, home + 1, 70, 34); minus.setBounds (rollX + 180, home + 1, 42, 34); plus.setBounds (rollX + 218, home + 1, 42, 34);
    song.setBounds (rollX + rollW - 400, home, 398, 36);
    bassSound.setVisible (b && chordsOn); bassFeel.setVisible (b && chordsOn);
    bassSound.setBounds (rollX + rollW - 274, y (2), 272, 36); bassFeel.setBounds (rollX + rollW - 520, y (2), 244, 36);
}

bool MelodyRipperEditor::Tweak::tick (float dt)
{
    const float want = showing ? 1.0f : 0.0f;
    if (std::abs (slide - want) < 0.001f) { if (juce::approximatelyEqual (slide, want)) return false; slide = want; if (! showing) setVisible (false); return true; }
    slide += (want - slide) * juce::jmin (1.0f, dt * 15.0f);
    return true;
}

void MelodyRipperEditor::Tweak::paint (juce::Graphics& g)
{
    begin (*this);
    plate (g, { 3.0f, 8.0f, (float) getWidth() - 6, (float) getHeight() + 30 }, 10, 1.2f);
    struct T { const char* t; int x; };
    for (const auto& t : { T { "Chords", 30 }, T { "Sound", 420 }, T { "Melody", 706 } }) { g.setFont (display (25)); g.setColour (finish().pale); g.drawText (t.t, t.x, 18, 200, 36, J::centredLeft); }
}

void MelodyRipperEditor::Stage::paint (juce::Graphics& g)
{
    begin (*this);
    setFinish (ed.colours);
    g.saveState();
    g.excludeClipRegion (roll.getBounds().reduced (3));          // the notes cover this part completely
    chassis (g, well);
    g.restoreState();
    if (g.getClipBounds().getY() < 70)
    {
        g.setColour (finish().pale); g.setFont (display (33));
        g.drawText ("Melody Ripper", juce::Rectangle<float> (30, 12, 230, 54), J::centredLeft);
    }
}

void MelodyRipperEditor::Stage::paintOverChildren (juce::Graphics& g)
{
    begin (*this);
    if (toast.isEmpty()) return;
    const auto f = bold (17);
    const auto r = juce::Rectangle<float> (musicWidth (f, toast) + 48, 44).withCentre ({ W / 2.0f, 500 });
    plate (g, r, 6, 1.0f);
    g.setColour (finish().pale); g.setFont (f); g.drawText (toast, r, J::centred);
}

// ===================================================================== editor
// The size you last left the window at, shared by every new copy of the plugin
static juce::File sizeFile() { return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Melody Ripper").getChildFile ("window.txt"); }
static constexpr int openingWidth = 1500;

MelodyRipperEditor::MelodyRipperEditor (MelodyRipperProcessor& p) : AudioProcessorEditor (&p), proc (p), colours (finishes()[0]), stage (*this)
{
    setLookAndFeel (&laf);
    proc.getView (view);
    moodNow = moodOf (view.clip, view.scaleMask, view.key, proc.hearsMelody());
    followMood (0);
    addAndMakeVisible (stage);
    stage.setBounds (0, 0, W, H);
    int w = proc.editorWidth.load();                 // read it first: setting the limits below already resizes the window
    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio ((double) W / H);
    setResizeLimits (780, 780 * H / W, 2000, 2000 * H / W);
    if (w < 800)               // never set, or stuck at the minimum by versions before 0.6
    {
        const int last = sizeFile().loadFileAsString().getIntValue();
        w = last >= 780 ? juce::jmin (2000, last) : openingWidth;
        if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
            w = juce::jlimit (780, w, juce::jmin (d->userArea.getWidth() - 80, (d->userArea.getHeight() - 140) * W / H));
    }
    setSize (w, w * H / W);
    openedAt = getWidth();
    tips = std::make_unique<juce::TooltipWindow> (this, 900);
    sync();
    stage.placeLanes();
    startTimerHz (60);
}
MelodyRipperEditor::~MelodyRipperEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
    if (getWidth() != openedAt) { sizeFile().getParentDirectory().createDirectory(); sizeFile().replaceWithText (juce::String (getWidth())); }
}

void MelodyRipperEditor::resized()
{
    stage.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) W));
    proc.editorWidth = getWidth();
}

void MelodyRipperEditor::menuFor (Field& f, const char* id, std::vector<int> order)
{
    auto* p = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id));
    if (order.empty()) for (int i = 0; i < p->choices.size(); ++i) order.push_back (i);
    juce::PopupMenu m;
    for (int i : order) m.addItem (i + 1, p->choices[i], true, i == p->getIndex());
    const juce::Component::SafePointer<juce::Component> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&f).withParentComponent (this),
        [this, &f, id, safe] (int r)
        {
            if (safe == nullptr || r == 0) return;
            if (juce::String (id) == "bassfeel") { proc.choose (id, r - 1); f.repaint(); return; }
            proc.pushUndo();
            proc.setParam (id, (float) (r - 1));
            proc.regenerateIfNeeded();
            f.repaint();
        });
}

void MelodyRipperEditor::say (const juce::String& s, float seconds) { stage.toast = s; toastHold = seconds; stage.repaint(); }

void MelodyRipperEditor::sync()
{
    seen = proc.getVersion();
    proc.getView (view);
    stage.reels.update (view, spinChords);
    stage.roll.update (view, spinChords, spinMelody);
    stage.sheet.refresh (view);
    spinChords = spinMelody = false;
    const int on = proc.parts();
    const bool chordsOn = proc.hears (Parts::Chords);
    stage.speed.setDim (! chordsOn); stage.rich.setDim (! chordsOn);
    stage.hear.repaint();
    stage.placeLanes();
    const bool tune = proc.hearsMelody() && ! view.keepMelody;
    stage.spin.sub = on == Parts::Melody ? "New melody" : tune ? "New chords and melody" : proc.hearsMelody() && view.clip.numMelody > 0 ? "New chords, same melody" : "New chords";
    static const char* rips[] = { "", "Rip the chords", "Rip the melody", "Rip both", "Rip the bass", "Rip both", "Rip both", "Rip all three" };
    stage.ticket.label = rips[on & 7];
    for (auto* c : std::initializer_list<juce::Component*> { &stage.genre, &stage.key, &stage.scale, &stage.song, &stage.keep, &stage.rich, &stage.sound, &stage.melSound, &stage.bassSound, &stage.bassFeel, &stage.spin, &stage.ticket,
                                                             &stage.tiles, &stage.source, &stage.length, &stage.colour, &stage.bass }) c->repaint();
}

void MelodyRipperEditor::timerCallback()
{
   #if JUCE_WINDOWS
    if (auto* peer = getPeer(); peer != lastPeer)          // the whole look is pre-rendered, which suits the software engine best
    {
        lastPeer = peer;
        if (peer != nullptr) peer->setCurrentRenderingEngine (0);
    }
   #endif
    const double now = juce::Time::getMillisecondCounterHiRes();
    const float dt = lastTime > 0 ? (float) juce::jlimit (0.0, 0.1, (now - lastTime) / 1000.0) : 0.016f;
    lastTime = now;
    // When the computer is busy, with a game open say, draw half as often instead of fighting it for time.
    late += (dt - late) * 0.03f;
    if (! easy && late > 0.026f)           { easy = true; easyUntil = now + 20000.0; startTimerHz (30); }
    else if (easy && now > easyUntil)      { easy = false; late = 0.016f; startTimerHz (60); }
    step (dt);
}

// The colour drifts towards how the music feels right now. It takes a few seconds to get there, so it never flashes.
void MelodyRipperEditor::followMood (float dt)
{
    // A new shade goes on one strip of the window per frame. Neighbouring shades look the same to the eye, and no frame has to do all the work.
    if (slice >= 0)
    {
        static const juce::Rectangle<int> strips[] = { { 0, 0, W, 72 }, { 0, 72, W, 62 }, { 0, 134, W, 396 }, { 0, 530, W, 104 }, { 0, 634, W, 114 } };
        if (slice == 2) stage.roll.recolour();
        stage.repaint (strips[slice]);
        slice = slice == 4 ? -1 : slice + 1;
        return;
    }
    int theme = proc.param ("theme");
    const int level = proc.param ("colourlevel");
    if (theme == 9) { const int g = proc.param (("gc" + juce::String (proc.param ("genre"))).toRawUTF8()); if (g > 0) theme = g - 1; }
    const int key = theme + 100 * level;
    if (theme < 9)
    {
        if (key == themeNow) return;
        colours = tinted (finishes()[(size_t) theme], level);
    }
    else
    {
        const float want = moodOf (view.clip, view.scaleMask, view.key, proc.hearsMelody(), proc.running.load() ? proc.loopPosBeats.load() : -1.0);
        moodNow += (want - moodNow) * (1.0f - std::exp (-dt / 2.4f));
        sinceTint += dt;
        const float shade = std::round (moodNow * 110.0f) / 110.0f;
        if (key == themeNow && (sinceTint < (easy ? 0.3f : 0.16f) || std::abs (shade - moodShown) < 0.004f)) return;
        moodShown = shade; sinceTint = 0;
        colours = tinted (moodFinish (shade), level);
    }
    themeNow = key;
    setFinish (colours);
    slice = 0;
}

void MelodyRipperEditor::step (float dt)
{
    setFinish (colours);
    proc.regenerateIfNeeded();
    if (proc.getVersion() != seen) sync();
    followMood (dt);

    const bool run = proc.running.load();
    const double pos = proc.loopPosBeats.load();
    stage.reels.tick (dt);
    stage.roll.tick (dt);
    stage.roll.setPlayhead (run, pos);
    stage.reels.setPlayhead (run, pos);
    if (run != stage.play.on) { stage.play.on = run; stage.play.repaint(); }

    for (auto& k : stage.knobs) k->refresh();
    stage.ticket.tick (dt);
    stage.speed.tick (dt);
    stage.hear.tick (dt);
    stage.spin.tick (dt); stage.spinMel.tick (dt); stage.spinChord.tick (dt); stage.spinBass.tick (dt);
    if (stage.undo.isEnabled() != proc.canUndo()) stage.undo.setEnabled (proc.canUndo());
    if (stage.redo.isEnabled() != proc.canRedo()) stage.redo.setEnabled (proc.canRedo());
    const bool notes = view.clip.numMelody > 0;
    if (stage.clear.isEnabled() != notes) stage.clear.setEnabled (notes);

    if (stage.sheet.tick (dt)) stage.sheet.setTransform (juce::AffineTransform::translation (0, (1.0f - stage.sheet.slide) * 480.0f));
    if (stage.tweak.tick (dt)) stage.tweak.setTransform (juce::AffineTransform::translation (0, (1.0f - stage.tweak.slide) * 380.0f));
    if (toastHold > 0 && (toastHold -= dt) <= 0) { stage.toast.clear(); stage.repaint(); }

    static const char* watch[] = { "richness", "chordstyle", "rate", "barsper", "source", "sound", "melsound", "parts", "bass", "basssound", "bassfeel", "theme", "colourlevel" };
    int sig = 0; for (auto* w : watch) sig = sig * 31 + proc.param (w);
    if (sig != paramSig) { paramSig = sig; seen = -1; }
}
