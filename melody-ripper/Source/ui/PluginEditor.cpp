#include "PluginEditor.h"
#include <cmath>
#include <set>
using namespace look;
using J = juce::Justification;
using Parts = MelodyRipperProcessor::Parts;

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
    { Dome* ex[] = { &expandMel, &expandChord, &expandBass }; const int bits[] = { (int) Parts::Melody, (int) Parts::Chords, (int) Parts::Bass };
      for (int i = 0; i < 3; ++i)
      {
          ex[i]->icon = Dome::Icon::Expand; ex[i]->colour = [this, i] { return roll.laneColour (i); }; ex[i]->radius = 6; ex[i]->margin = 3;
          ex[i]->help = "Make this lane big and hide the other lanes. They keep playing. Press again to bring them back";
          ex[i]->onClick = [this, bit = bits[i]] { proc.focusPart = proc.focusPart.load() == bit ? 0 : bit; roll.focusChanged(); };
      } }
    tiny (heart, Dome::Icon::Heart, "Save this melody so you can come back to it. Click again to take it out. Right-click to see the ones you saved");
    heart.onClick = [this] { proc.toggleSavedMelody(); heart.on = proc.melodyIsSaved(); heart.repaint(); };
    heart.onRightClick = [this]
    {
        juce::PopupMenu m;
        if (proc.numSavedMelodies() == 0) m.addItem (1000, "Nothing saved yet. Click the heart to save this melody", false);
        for (int i = 0; i < proc.numSavedMelodies(); ++i) m.addItem (i + 1, proc.savedMelodyName (i));
        if (proc.numSavedMelodies() > 0) { m.addSeparator(); m.addItem (999, "Clear all saved melodies"); }
        const juce::Component::SafePointer<juce::Component> safe (&ed);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&heart), [this, safe] (int r)
        {
            if (safe == nullptr || r == 0 || r == 1000) return;
            if (r == 999) proc.clearSavedMelodies(); else { ed.spinMelody = true; proc.loadSavedMelody (r - 1); }
            heart.on = proc.melodyIsSaved(); heart.repaint();
        });
    };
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
    lane (barMinus, "-", "Take the last chord off, so the loop gets shorter"); barMinus.onClick = [this] { proc.removeSlot ((int) ed.view.slots.size() - 1); };
    lane (barPlus, "+", "Add a chord on the end, so the loop gets longer"); barPlus.onClick = [this] { proc.addSlot(); };
    for (auto* d : { &barMinus, &barPlus }) { d->quiet = true; d->fontSize = 26; d->margin = 2; d->radius = 5; }      // the same quiet, see-through look as the other lane buttons
    rhythm.caption = "Chord rhythm"; rhythm.size = 16;
    rhythm.value = [this] { return proc.apvts.getParameter (proc.hears (Parts::Chords) ? "chordstyle" : "bassfeel")->getCurrentValueAsText() + (tiles.isVisible() ? "   (close)" : "   (change)"); };
    rhythm.help = "How the chords are played: held, strummed, picked and so on. Click to open the choices";
    rhythm.onOpen = [this] { tiles.setVisible (! tiles.isVisible()); if (tiles.isVisible()) tiles.toFront (false); rhythm.repaint(); };
    tiles.popup = true; tiles.setVisible (false); tiles.onPicked = [this] { tiles.setVisible (false); rhythm.repaint(); };
    auto spinLane = [this] (Dome& d, const char* label, int part, const char* h)
    { d.label = label; d.help = h; d.fontSize = 14; d.radius = 6; d.margin = 4; d.onClick = [this, part] { if (part == Parts::Melody) ed.spinMelody = true; else ed.spinChords = true; proc.spinPart (part); if (! proc.hostPlaying.load()) proc.previewOn = true; }; };
    spinBars.help = "Spin just the selected bars. Every other bar stays exactly as it is"; spinBars.diceOnly = true; spinBars.fun = true; spinBars.radius = 6; spinBars.margin = 3;
    spinBars.onClick = [this]
    {
        const int lane = roll.selectedLane(), a = roll.selectedFirst(), b = roll.selectedLast();
        if (lane == 0) { roll.animateMelodyBars (a, b); ed.spinMelody = true; proc.respinBars (a, b); }
        else proc.respinPartBars (lane == 1 ? Parts::Chords : Parts::Bass, a, b);
        if (! proc.hostPlaying.load()) proc.previewOn = true;
    };
    {
        static const char* ids[3] = { "mutemelody", "mutechords", "mutebass" };
        Dome* ds[3] = { &muteMel, &muteChord, &muteBass };
        for (int i = 0; i < 3; ++i)
        {
            auto* d = ds[i]; const char* id = ids[i];
            d->icon = Dome::Icon::Headphones; d->radius = 6; d->margin = 3; d->help = "Mute: silence this part without taking it out. The line across the headphones means it is muted. Click again to bring it back";
            d->onClick = [this, id] { proc.setParam (id, proc.param (id) ? 0.0f : 1.0f); };
        }
    }
    volMel.init (proc, "melvol"); volChord.init (proc, "chordvol"); volBass.init (proc, "bassvol");
    for (auto* v : { &volMel, &volChord, &volBass }) v->help = "How loud this part is. Double-click to put it back";
    spinLane (spinMel, "Spin melody", Parts::Melody, "Spin a new melody. The chords and bass stay as they are");
    spinLane (spinChord, "Spin chords", Parts::Chords, "Spin new chords. The melody and bass stay as they are. Locked chords stay too");
    spinLane (spinBass, "Spin bass", Parts::Bass, "Spin a new bass line. The chords and melody stay as they are");
    tabs.options = { "Chords", "Melody", "Bass", "Settings" }; tabs.size = 18;
    tabs.current = [this] { return tweak.tab; };
    tabs.onPick = [this] (int i) { tweak.tab = i; showTab(); tweak.repaint(); };
    rollColour.caption = "Piano roll colour"; rollColour.value = name ("rollcolour"); rollColour.onStep = stepper ("rollcolour"); rollColour.onOpen = [this] { ed.menuFor (rollColour, "rollcolour"); };
    rollColour.help = "The notes can wear a different colour from the rest of the window. Partner picks one that goes with it";
    lane (zoomOut, "-", "Zoom out. Ctrl and the mouse wheel does the same"); zoomOut.onClick = [this] { roll.zoomBy (1.0 / 1.6); };
    lane (zoomIn, "+", "Zoom in on the notes. Ctrl and the mouse wheel does the same. The wheel then slides along"); zoomIn.onClick = [this] { roll.zoomBy (1.6); };
    lane (zoomFit, "Fit", "Show the whole clip"); zoomFit.onClick = [this] { roll.zoomFit(); };
    lane (copyBars, "Copy", "Copy the selected bars. Ctrl+C does the same"); copyBars.onClick = [this] { roll.copyBars(); placeLanes(); };
    lane (pasteBars, "Paste", "Put the copied bars down at the selected bar. Ctrl+V does the same. Pasting again carries on"); pasteBars.onClick = [this] { roll.pasteBars(); placeLanes(); };
    selectBars.label = "Select"; selectBars.help = "Drag across bars in one lane to pick them, then Copy. Then pick a bar and Paste. Holding Shift while you drag does it without this button"; selectBars.state = [this] { return roll.selectMode(); }; selectBars.onClick = [this] { roll.setSelectMode (! roll.selectMode()); placeLanes(); };
    roll.onSelection = [this] { placeLanes(); repaint(); };
    roll.onSay = [this] (const juce::String& s) { ed.say (s, 2.5f); };
    keep.label = "Keep"; keep.padlock = true; keep.tintOf = [this] { return roll.laneColour (0); }; keep.help = "Lock this melody. While it is locked, spinning leaves it as it is"; keep.state = [this] { return ed.view.keepMelody; }; keep.onClick = [this] { proc.setKeepMelody (! ed.view.keepMelody); };
    song.caption = "Songbook"; song.value = [this] { return ed.view.progName; }; song.size = 15;
    song.onOpen = [this] { sheet.open (Sheet::Page::Songbook); };
    song.help = "Browse 240 progressions";
    melSound.caption = "Sound"; melSound.size = 15; melSound.value = name ("melsound"); melSound.help = "Give the melody its own sound";
    melSound.onOpen = [this] { ed.menuFor (melSound, "melsound", { 0, 6, 14, 15, 13, 2, 7, 8, 3, 4, 5, 10, 11, 9, 12, 1 }); };
    bassSound.caption = "Sound"; bassSound.size = 15; bassSound.value = [this] { const int i = proc.param ("basssound"); return i <= 1 ? juce::String ("Fits the genre") : proc.apvts.getParameter ("basssound")->getCurrentValueAsText(); };
    bassSound.help = "Which bass plays the line"; bassSound.onOpen = [this] { ed.menuFor (bassSound, "basssound", { 1, 2, 3, 4, 5 }); };
    bassFeel.caption = "Plays"; bassFeel.size = 15; bassFeel.value = name ("bassfeel"); bassFeel.onStep = stepper ("bassfeel");
    bassFeel.help = "How the bass is played"; bassFeel.onOpen = [this] { ed.menuFor (bassFeel, "bassfeel"); };

    // ---- how it sounds
    speed.options = { "1/4", "1/8", "1/8 T", "1/16" }; speed.size = 15; speed.help = "Speed of the pattern. For strums, how fast the hand moves";
    speed.current = [this] { return proc.param ("rate"); };
    speed.onPick = [this] (int i) { proc.choose ("rate", i); tiles.repaint(); };
    viewMode.left = "ESSENTIALS"; viewMode.right = "STUDIO"; viewMode.help = "Essentials keeps the front clean and simple. Studio shows every knob for every part. Click to flip";
    viewMode.state = [this] { return proc.param ("uimode"); };
    viewMode.onPick = [this] (int i) { proc.setParam ("uimode", (float) i); placeLanes(); repaint(); };
    auto numPick = [this] (Field& f, const char* cap, const char* id, std::vector<juce::String> labels, int base, const char* help)
    {
        f.caption = cap; f.size = 15; f.help = help;
        f.value = [this, id, labels, base] { return labels[(size_t) juce::jlimit (0, (int) labels.size() - 1, proc.param (id) - base)]; };
        f.onOpen = [this, &f, id, labels, base]
        {
            juce::PopupMenu m;
            for (int i = 0; i < (int) labels.size(); ++i) m.addItem (i + 1, labels[(size_t) i], true, i == proc.param (id) - base);
            const juce::Component::SafePointer<juce::Component> safe (&ed);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&f).withParentComponent (&ed), [this, &f, id, base, safe] (int r)
            { if (safe == nullptr || r == 0) return; proc.pushUndo(); proc.setParam (id, (float) (r - 1 + base)); proc.regenerateIfNeeded(); tiles.repaint(); f.repaint(); });
        };
    };
    cMood.caption = "Mood"; cMood.size = 15; cMood.value = name ("chordmood"); cMood.onStep = stepper ("chordmood"); cMood.onOpen = [this] { ed.menuFor (cMood, "chordmood"); };
    cMood.help = "The feel of the chords: how loose, strummed and lazy the hand plays them";
    numPick (cRate, "Speed", "rate", { "1/4", "1/8", "1/8 triplets", "1/16" }, 0, "Speed of the pattern. For strums, how fast the hand moves");
    numPick (bassOct, "Octave", "bassoct", { "Lower", "Normal", "Higher" }, 0, "Move the bass down or up an octave");
    numPick (flair, "Runs", "flair", { "Off", "Auto", "Some", "Lots" }, 0, "Little runs and flourishes, like a pianist or guitarist going off a little. Off keeps the tune plain, apart from the odd wild-card spin. Auto lets each genre decide, Lots is for the wild ones");
    numPick (tFlair, "Runs and flourishes", "flair", { "Off", "Auto (by genre)", "Some", "Lots" }, 0, "Little runs and flourishes, like a pianist or guitarist going off a little. Off keeps the tune plain, apart from the odd wild-card spin. Auto lets each genre decide, Lots is for the wild ones");
    numPick (harmony, "Harmony", "harmony", { "Off", "3rd above", "6th below", "Octave" }, 0, "A second voice that follows the melody through the scale. It plays and exports with the melody and shows in a lighter colour");
    numPick (tHarmony, "Harmony", "harmony", { "Off", "3rd above", "6th below", "Octave" }, 0, "A second voice that follows the melody through the scale. It plays and exports with the melody and shows in a lighter colour");
    numPick (endings, "Endings", "endings", { "Off", "Sometimes", "Often" }, 0, "Gives the end of a phrase a little fill of its own, so a loop does not sound the same all the way round. Off keeps your melodies as they were");
    numPick (tEndings, "Endings", "endings", { "Off", "Sometimes", "Often" }, 0, "Gives the end of a phrase a little fill of its own, so a loop does not sound the same all the way round. Off keeps your melodies as they were");
    numPick (tGenreSounds, "Genre sounds", "genresounds", { "Pick for me", "Keep mine" }, 0, "Pick for me: choosing a genre also picks chord and melody sounds that suit it. Keep mine: your sounds stay as they are when you change genre");
    vary.label = "Vary"; vary.fontSize = 13; vary.radius = 6; vary.margin = 3; vary.help = "Keep this melody but change a few of its notes. Undo brings the old one back";
    vary.onClick = [this] { ed.spinMelody = true; proc.varyMelody(); if (! proc.hostPlaying.load()) proc.previewOn = true; };
    numPick (melRange, "Range", "range", { "1 octave", "2 octaves", "3 octaves" }, 1, "How many octaves the melody wanders over");
    {   // how many notes the melody plays, as words: the density knob, in five steps
        static const char* words[] = { "Very few", "A few", "Balanced", "Busy", "Packed" }; static const int at[] = { 15, 32, 50, 68, 88 };
        auto nearest = [this] { const int d = proc.param ("density"); int b = 0; for (int i = 1; i < 5; ++i) if (std::abs (at[i] - d) < std::abs (at[b] - d)) b = i; return b; };
        melNotes.caption = "Notes"; melNotes.size = 15; melNotes.help = "How many notes the melody plays. Few leaves room to breathe, Packed fills every gap";
        melNotes.value = [nearest] { return juce::String (words[nearest()]); };
        melNotes.onOpen = [this, nearest]
        {
            juce::PopupMenu m; for (int i = 0; i < 5; ++i) m.addItem (i + 1, words[i], true, i == nearest());
            const juce::Component::SafePointer<juce::Component> safe (&ed);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&melNotes).withParentComponent (&ed), [this, safe] (int r)
            { if (safe == nullptr || r == 0) return; proc.pushUndo(); proc.setParam ("density", (float) at[r - 1]); proc.regenerateIfNeeded(); melNotes.repaint(); });
        };
    }
    rich.caption = "Chords"; rich.value = name ("richness"); rich.onStep = stepper ("richness"); rich.onOpen = [this] { ed.menuFor (rich, "richness"); };
    rich.help = "How many notes are stacked in each chord";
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
    spin.label = "Spin"; spin.radius = 8; spin.fontSize = 22; spin.fun = true;
    spin.onClick = [this] { ed.spinChords = proc.spinsChords(); ed.spinMelody = proc.hearsMelody() && ! (ed.view.melodyHeld && proc.spinsChords()); proc.spin(); if (! proc.hostPlaying.load()) proc.previewOn = true; };

    const auto temp = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("MelodyRipper");
    ticket.label = "Rip it"; ticket.sub = "Drag out as MIDI"; ticket.view = &ed.view;
    ticket.help = "Drag the MIDI notes into your playlist or piano roll. You get whatever is switched on. Click to save a .mid on your desktop";
    ticket.makeFile = [this, temp] { return proc.writeMidiFile (proc.parts(), temp); };
    ticket.onSave = [this]
    {
        const auto f = proc.writeMidiFile (proc.parts(), juce::File::getSpecialLocation (juce::File::userDesktopDirectory).getChildFile ("Melody Ripper MIDI"));
        ed.say (f.existsAsFile() ? "Saved to your desktop, in Melody Ripper MIDI" : "There are no notes to save yet", 4);
    };

    audio.label = "Audio"; audio.sub = "WAV"; audio.labelSize = 19.0f; audio.subSize = 12.5f; audio.view = &ed.view;
    audio.help = "Drag a WAV of how it sounds right now into your song. It is one loop of the built-in sounds, so turn the parts you want on first. Click to save it on your desktop";
    audio.makeFile = [this, temp] { ed.say ("Making the audio...", 2); return proc.writeAudioFile (proc.parts() & ~proc.mutedMask() ? proc.parts() & ~proc.mutedMask() : proc.parts(), temp); };
    audio.onSave = [this]
    {
        const auto f = proc.writeAudioFile (proc.parts() & ~proc.mutedMask() ? proc.parts() & ~proc.mutedMask() : proc.parts(), juce::File::getSpecialLocation (juce::File::userDesktopDirectory).getChildFile ("Melody Ripper Audio"));
        ed.say (f.existsAsFile() ? "Saved to your desktop, in Melody Ripper Audio" : "There are no notes to save yet", 4);
    };

    // ---- one way to make a dropdown
    auto pick = [this, name, stepper] (Field& f, const char* caption, const char* id, const char* help, std::vector<int> order = {})
    {
        f.caption = caption; f.size = 15; f.value = name (id); f.onStep = stepper (id); f.help = help;
        f.onOpen = [this, &f, id, order] { ed.menuFor (f, id, order); };
    };
    const std::vector<int> chordSounds { 5, 13, 14, 12, 1, 6, 7, 2, 3, 4, 0 }, melSounds { 0, 6, 14, 15, 13, 2, 7, 8, 3, 4, 5, 10, 11, 9, 12, 1 };
    pick (rich, "Chords", "richness", "How many notes are stacked in each chord");
    pick (chordSnd, "Sound", "sound", "The built-in sound for the chords. Turn it off when the MIDI is playing another plugin", chordSounds);
    pick (tChordSnd, "Chord sound", "sound", "The built-in sound for the chords. Turn it off when the MIDI is playing another plugin", chordSounds);
    pick (mSource, "Chords from", "source", "Use the chords on the reels, or whatever chord you hold down");
    pick (source, "Chords from", "source", "Use the chords on the reels, or whatever chord you hold down");
    pick (mLength, "Each chord lasts", "barsper", "Right-click a single chord to change just that one");
    pick (length, "Each chord lasts", "barsper", "Right-click a single chord to change just that one");
    pick (mVoicing, "Voicing", "voicing", "Guitar shapes: chords a hand can really hold on six strings, open chords low down and barres higher up");
    pick (voicing, "Chord voicing", "voicing", "Guitar shapes: chords a hand can really hold on six strings, open chords low down and barres higher up");
    pick (melInstr, "Plays like", "instrument", "Write the melody the way a guitarist, flautist and so on would play it. Anything leaves it open");
    pick (tInstr, "Melody plays like", "instrument", "Write the melody the way a guitarist, flautist and so on would play it. Anything leaves it open");
    pick (mood, "Mood", "mood", "The feeling of the tune: happy, soulful, dramatic and so on");
    pick (tMood, "Mood", "mood", "The feeling of the tune: happy, soulful, dramatic and so on");
    pick (tMelSound, "Melody sound", "melsound", "Give the melody its own sound", melSounds);
    pick (tBassSound, "Bass sound", "basssound", "Which bass plays the line", { 1, 2, 3, 4, 5 });
    pick (tBassFeel, "Bass style", "bassfeel", "How the bass is played");
    tBassFeel.onStep = stepper ("bassfeel"); tBassFeel.onOpen = [this] { ed.menuFor (tBassFeel, "bassfeel"); };
    bassFeel.caption = "Style";
    tBassSound.value = [this] { const int i = proc.param ("basssound"); return i <= 1 ? juce::String ("Fits the genre") : proc.apvts.getParameter ("basssound")->getCurrentValueAsText(); };

    colour.caption = "Window colour"; colour.value = name ("theme"); colour.onOpen = [this] { ed.menuFor (colour, "theme", { 9, 0, 1, 2, 3, 4, 5, 6, 7, 8 }); };
    colour.help = "Let the colour follow the music, or fix it";
    resetKnobs.label = "Reset knobs"; resetKnobs.quiet = true; resetKnobs.margin = 4;
    resetKnobs.help = "Put every knob back to where it started. Double-click a single knob to reset just that one";
    resetPart.label = "Reset to default"; resetPart.quiet = true; resetPart.margin = 4;
    resetPart.help = "Put this part's knobs and sound choices back to how they started. The other parts are left alone";
    resetPart.onClick = [this]
    {
        proc.pushUndo();
        for (auto& k : tk) if (k.second->isVisible()) k.second->reset();
        static const std::vector<const char*> ids[3] = { { "sound", "chordmood", "strum", "chuman", "chordvol" }, { "melsound", "mood", "instrument", "melvol", "flair" }, { "basssound", "bassdrive", "basstreble", "bassoct", "bassvol" } };
        for (auto* id : ids[juce::jlimit (0, 2, tweak.tab)])
            if (auto* p = proc.apvts.getParameter (id)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->getDefaultValue()); p->endChangeGesture(); }
        proc.regenerateIfNeeded(); ed.seen = -1; repaint();
    };
    resetKnobs.onClick = [this] { proc.pushUndo(); for (auto* m : { &mk, &tk }) for (auto& k : *m) k.second->reset(); proc.regenerateIfNeeded(); ed.seen = -1; };
    colourLevel.caption = "How much colour"; colourLevel.value = name ("colourlevel"); colourLevel.onStep = stepper ("colourlevel"); colourLevel.onOpen = [this] { ed.menuFor (colourLevel, "colourlevel"); };
    colourLevel.help = "Full colour paints the whole window. Balanced keeps the colour for the notes and buttons. Minimal and None go greyer";
    auto gcId = [this] { static std::string s; s = ("gc" + juce::String (proc.param ("genre"))).toStdString(); return s.c_str(); };
    genreColour.caption = "This genre's colour"; genreColour.value = [this, gcId] { return proc.apvts.getParameter (gcId())->getCurrentValueAsText(); };
    genreColour.onStep = [this, gcId] (int d) { const char* id = gcId(); auto* p = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id)); proc.setParam (id, (float) ((p->getIndex() + d + p->choices.size()) % p->choices.size())); genreColour.repaint(); };
    genreColour.onOpen = [this, gcId] { ed.menuFor (genreColour, gcId()); };
    genreColour.help = "Pick the colour this genre always wears, for example hip hop red or country orange. Needs Window colour set to Follow the music";
    bass.label = "Root note under the chords"; bass.help = "Adds the root an octave below. The bass takes over when it is on"; bass.state = [this] { return proc.param ("bass") != 0; };
    bass.onClick = [this] { proc.pushUndo(); proc.setParam ("bass", proc.param ("bass") ? 0.0f : 1.0f); proc.regenerateIfNeeded(); };
    done.label = "Done"; done.radius = 6; done.fontSize = 20; done.colour = [] { return finish().accent; }; done.onClick = [this] { ed.showTweak (false); };

    for (auto* c : std::initializer_list<juce::Component*> { &genre, &key, &scale, &heart, &undo, &redo, &help, &tweakBtn, &reels, &roll, &speed, &rich, &chordSnd, &play, &hear, &spin, &ticket, &audio,
                                                             &newMelody, &clear, &keep, &spinBars, &muteMel, &muteChord, &muteBass, &volMel, &volChord, &volBass, &zoomOut, &zoomIn, &zoomFit, &copyBars, &pasteBars, &selectBars, &rhythm, &spinMel, &spinChord, &spinBass, &tiles, &viewMode, &melSound, &newChords, &song, &minus, &plus, &barMinus, &barPlus,
                                                             &bassSound, &bassFeel, &mSource, &mLength, &mVoicing, &melInstr, &mood, &cMood, &cRate, &bassOct, &melRange, &melNotes, &flair, &harmony, &endings, &vary, &expandMel, &expandChord, &expandBass }) addAndMakeVisible (*c);
    for (auto* c : std::initializer_list<juce::Component*> { &tabs, &source, &length, &voicing, &tChordSnd, &tInstr, &tMood, &tFlair, &tHarmony, &tEndings, &tGenreSounds, &tMelSound, &tBassSound, &tBassFeel, &colour, &colourLevel, &genreColour, &rollColour, &resetKnobs, &resetPart, &bass, &done }) tweak.addAndMakeVisible (*c);
    tiles.setVisible (false);
    addChildComponent (tweak);
    addChildComponent (fader);
    addChildComponent (sheet);
    roll.onLayout = [this] { placeLanes(); };
    sheet.willChange = [this] (bool r, bool d) { ed.spinChords |= r; ed.spinMelody |= d; };
    struct T { juce::Component* c; const char* t; };
    for (const auto& t : { T { &genre, "Genre" }, T { &key, "Key" }, T { &scale, "Scale" }, T { &song, "Songbook" }, T { &spin, "Spin" }, T { &play, "Play" }, T { &hear, "Chords, melody, bass or all" },
                           T { &clear, "Clear melody" }, T { &tiles, "How the chords are played" }, T { &speed, "Speed" }, T { &chordSnd, "Sound" } }) t.c->setTitle (t.t);
}

// One knob for a parameter: made the first time it is asked for, then moved and shown or hidden
Knob* MelodyRipperEditor::Stage::knobAt (std::map<juce::String, std::unique_ptr<Knob>>& m, const juce::String& id, juce::Rectangle<int> r, bool show)
{
    auto it = m.find (id);
    if (it == m.end())
    {
        auto percent = [] (int v) { return juce::String (v) + "%"; };
        struct K { const char* id; const char* name; const char* help; std::function<juce::String (int)> f; };
        static const std::vector<K> specs = [percent]
        {
            std::vector<K> k {
                { "density", "Notes", "Fewer notes, or more", percent }, { "leap", "Jumps", "Smooth steps, or big leaps", percent },
                { "gate", "Length", "Short and plucky, or long and held", percent }, { "swing", "Swing", "Push the off-beats late", percent },
                { "repeat", "Repeat", "How often the hook comes back", percent },
                { "lowoct", "Octave", "How high the melody sits", [] (int v) { return "C" + juce::String (v); } },
                { "range", "Range", "How many octaves it can climb. More octaves give a busier, more wandering tune", [] (int v) { return juce::String (v) + (v == 1 ? " octave" : " octaves"); } },
                { "tone", "Tone", "Dark and soft, or open and bright", percent }, { "bloom", "Bloom", "From a quick strike to a slow swell", percent },
                { "space", "Space", "From close and dry to a big room", percent }, { "soundvol", "Volume", "Loudness of the built-in sound", percent },
                { "strum", "Strum", "Spread the notes of each chord in time, like a hand sweeping across strings", percent },
                { "chuman", "Humanize", "Loosen the timing and loudness of the chords so they play less like a machine", percent },
                { "chordvol", "Level", "How loud the chords are", percent }, { "melvol", "Level", "How loud the melody is", percent }, { "bassvol", "Level", "How loud the bass is", percent },
                { "bassdrive", "Drive", "Push the bass harder so it hits and bites", percent }, { "basstreble", "Treble", "Let the bite of the string through", percent },
                { "bassoct", "Octave", "Play the bass an octave down or up", [] (int v) { return v == 0 ? juce::String ("Down") : v == 1 ? juce::String ("Normal") : juce::String ("Up"); } } };
            return k;
        }();
        const std::function<juce::String (int)> hz = [] (int v) { return juce::String (v) + "%"; };
        std::unique_ptr<Knob> k;
        for (const auto& sp : specs) if (id == sp.id) { k = std::make_unique<Knob> (proc, sp.id, sp.name, sp.f); k->help = sp.help; k->setTitle (sp.name); }
        if (k == nullptr)                                              // each part's sound shaping: fxcatk, fxmdlt, fxbrvb ...
        {
            static const std::map<juce::String, juce::String> tips {
                { "atk", "How slowly each note fades in" }, { "dec", "How fast the note falls toward the Sustain level" }, { "sus", "The level a held note settles to. Full means no change" },
                { "rel", "How long notes ring after you let go. Lower is shorter" }, { "hpf", "Cut the low end" }, { "lpf", "Cut the high end. Lower is darker" },
                { "res", "A peak at the low-pass cutoff for a sharper, more vocal sound" }, { "pan", "Move this part left or right" }, { "dlt", "How far apart the echoes are" },
                { "dlm", "How much echo you hear" }, { "rvb", "How much of this part goes into the room. Half is the normal amount" }, { "amr", "Speed of the volume wobble" },
                { "amd", "Depth of the volume wobble, like a tremolo" }, { "wid", "Narrow to wide stereo" }, { "vel", "How hard the notes are played. It changes the MIDI too" } };
            const juce::String code = id.substring (3);
            for (const auto& d : fxDefs()) if (code == d.id) { k = std::make_unique<Knob> (proc, id.toRawUTF8(), d.name, percent); k->help = tips.at (code); k->setTitle (d.name); }
        }
        jassert (k != nullptr);
        if (&m == &mk) addChildComponent (*k); else tweak.addChildComponent (*k);
        it = m.emplace (id, std::move (k)).first;
    }
    auto* k = it->second.get();
    k->setBounds (r); k->setVisible (show && ! r.isEmpty());
    return k;
}

void MelodyRipperEditor::Stage::resized()
{
    genre.setBounds (262, 12, 214, 54); key.setBounds (480, 14, 106, 50); scale.setBounds (586, 14, 264, 50);
    heart.setBounds (852, 12, 54, 54); undo.setBounds (900, 12, 54, 54); redo.setBounds (940, 12, 54, 54); help.setBounds (980, 12, 54, 54); tweakBtn.setBounds (1040, 10, 144, 58);
    reels.setBounds (rollX + Roll::gutter, 78, rollW - Roll::gutter, 52);
    barMinus.setBounds (27, 77, 22, 19); barPlus.setBounds (51, 77, 22, 19);      // beside the bar count
    play.setBounds (20, 644, 92, 92); hear.setBounds (122, 652, 424, 68);
    spin.setBounds (770, 644, 104, 92); viewMode.setBounds (876, 650, 94, 84); audio.setBounds (974, 650, 62, 82); ticket.setBounds (1040, 650, 136, 82);
    tweak.setBounds (24, 136, 1152, 604);
    done.setBounds (1030, 4, 118, 56);
    sheet.setBounds (24, 308, 1152, 440);
    placeLanes();
    placeTweak();
}

void MelodyRipperEditor::Stage::showTab() { placeTweak(); }

// The drawer: each part has its own tab with its own knobs for the built-in sound
void MelodyRipperEditor::Stage::placeTweak()
{
    const int t = tweak.tab;
    tweak.groups.clear();
    tabs.setBounds (28, 8, 560, 46);
    std::set<Knob*> used;
    std::vector<Field*> fields { &source, &length, &voicing, &tChordSnd, &tInstr, &tMood, &tFlair, &tHarmony, &tEndings, &tGenreSounds, &tMelSound, &tBassSound, &tBassFeel, &colour, &colourLevel, &genreColour, &rollColour };
    std::vector<juce::Component*> others { &bass, &resetKnobs, &resetPart };
    for (auto* f : fields) f->setVisible (false);
    for (auto* o : others) o->setVisible (false);

    const int cw = 80, ch = 100;
    auto group = [this, &used, cw, ch] (const char* title, int x, int y, std::vector<const char*> ids)
    {
        const int w = (int) ids.size() * cw + 24;
        tweak.groups.push_back ({ title, { x, y, w, ch + 44 } });
        int i = 0;
        for (auto* id : ids) used.insert (knobAt (tk, id, { x + 12 + i++ * cw, y + 38, cw, ch }, true));
        return w + 12;
    };
    auto place = [] (Field& f, int x, int y, int w) { f.setBounds (x, y, w, 46); f.setVisible (true); };
    const int top = 68, row1 = 134, row2 = 304;
    if (t == 0)
    {
        place (source, 28, top, 270); place (length, 310, top, 270); place (voicing, 592, top, 270); place (tChordSnd, 874, top, 250);
        bass.setBounds (30, 600 - 50, 300, 28); bass.setVisible (true);
        int x = 28;
        x += group ("Feel", x, row1, { "strum", "chuman", "fxcvel", "chordvol" });
        x += group ("Envelope", x, row1, { "fxcatk", "fxcdec", "fxcsus", "fxcrel" });
        group ("Filter", x, row1, { "fxchpf", "fxclpf", "fxcres" });
        x = 28;
        x += group ("Space", x, row2, { "fxcdlt", "fxcdlm", "fxcrvb", "fxcpan" });
        group ("Movement", x, row2, { "fxcamr", "fxcamd", "fxcwid" });
    }
    else if (t == 1)
    {
        { Field* row[] = { &tInstr, &tMood, &tFlair, &tHarmony, &tEndings, &tMelSound }; for (int k = 0; k < 6; ++k) place (*row[k], 28 + k * 184, top, 176); }
        int x = 28;
        x += group ("Shape the tune", x, row1, { "density", "leap", "gate", "swing", "repeat" });
        x += group ("Envelope", x, row1, { "fxmatk", "fxmdec", "fxmsus", "fxmrel" });
        group ("Filter", x, row1, { "fxmhpf", "fxmlpf", "fxmres" });
        x = 28;
        x += group ("Feel and position", x, row2, { "lowoct", "range", "fxmvel", "melvol", "fxmpan" });
        x += group ("Space", x, row2, { "fxmdlt", "fxmdlm", "fxmrvb" });
        group ("Movement", x, row2, { "fxmamr", "fxmamd", "fxmwid" });
    }
    else if (t == 2)
    {
        place (tBassSound, 28, top, 360); place (tBassFeel, 400, top, 360);
        int x = 28;
        x += group ("Punch", x, row1, { "bassdrive", "basstreble", "bassvol", "bassoct" });
        x += group ("Envelope", x, row1, { "fxbatk", "fxbdec", "fxbsus", "fxbrel" });
        group ("Filter", x, row1, { "fxbhpf", "fxblpf", "fxbres" });
        x = 28;
        x += group ("Feel and position", x, row2, { "fxbvel", "fxbpan", "fxbwid" });
        x += group ("Space", x, row2, { "fxbdlt", "fxbdlm", "fxbrvb" });
        group ("Movement", x, row2, { "fxbamr", "fxbamd" });
    }
    else
    {
        place (colour, 28, top, 420); place (colourLevel, 28, top + 54, 420); place (genreColour, 28, top + 108, 420); place (rollColour, 28, top + 162, 420); place (tGenreSounds, 28, top + 216, 420);
        tweak.groups.push_back ({ "Built-in sound, for everything together", { 480, top, 4 * cw + 24, ch + 44 } });
        int i = 0; for (auto* id : { "tone", "bloom", "space", "soundvol" }) used.insert (knobAt (tk, id, { 492 + i++ * cw, top + 38, cw, ch }, true));
        resetKnobs.setBounds (480, top + ch + 62, 180, 44); resetKnobs.setVisible (true);
    }
    for (auto& k : tk) if (used.count (k.second.get()) == 0) k.second->setVisible (false);
    if (t < 3) { resetPart.setBounds (944, 548, 180, 44); resetPart.setVisible (true); }
}

// The front: three panels under the rolls, one for each part that is on
int MelodyRipperEditor::Stage::dockTop() const
{
    if (proc.param ("uimode") == 0) return 528;
    const int on = proc.shownParts();
    return (((on & 1) != 0) + ((on & 2) != 0) + ((on & 4) != 0)) == 1 ? 410 : 398;
}

void MelodyRipperEditor::Stage::placeDock()
{
    if (proc.param ("uimode") == 0) { placeSimple(); return; }
    song.setBounds (566, 646, 204, 40); speed.setBounds (566, 692, 204, 40);
    for (auto* d : { &spinMel, &spinChord, &spinBass }) { d->fontSize = 14; d->radius = 6; d->margin = 4; }
    spinMel.label = "Spin melody"; spinChord.label = "Spin chords"; spinBass.label = "Spin bass";
    const int on = proc.shownParts();
    const bool M = (on & Parts::Melody) != 0, C = (on & Parts::Chords) != 0, B = (on & Parts::Bass) != 0;
    const int count = (int) M + (int) C + (int) B;
    const bool solo = count == 1;
    const bool simple = false;
    const int dockY = dockTop(), dockH = solo ? 220 : 232;
    boxes.clear();
    std::set<Knob*> used;
    for (auto* d : { &spinMel, &spinChord, &spinBass }) { d->diceOnly = false; d->fun = false; }
    rhythm.caption = "Chord rhythm";
    for (auto* f : std::initializer_list<juce::Component*> { &cMood, &cRate, &bassOct, &melRange, &melNotes, &flair, &harmony, &endings, &vary }) f->setVisible (false);
    std::vector<juce::Component*> every { &melInstr, &mood, &melSound, &rhythm, &rich, &chordSnd, &mSource, &mLength, &mVoicing, &bassSound, &bassFeel, &spinMel, &spinChord, &spinBass };
    for (auto* c : every) c->setVisible (false);

    const int gap = 8, avail = 1152 - (count - 1) * gap;
    const int wM = solo ? avail : 520, wC = solo ? avail : 300, wB = solo ? avail : 316;
    const int tot = (M ? wM : 0) + (C ? wC : 0) + (B ? wB : 0);
    int x = 24;
    auto place = [&] (juce::Component& c, int px, int py, int w, int h) { c.setBounds (px, py, w, h); c.setVisible (true); };
    auto knobs = [&] (std::vector<const char*> ids, int bx, int by, int bw, int kh)
    {
        const int kw = juce::jmin (118, (bw - 16) / (int) ids.size()), start = bx + (bw - kw * (int) ids.size()) / 2;
        int i = 0; for (auto* id : ids) used.insert (knobAt (mk, id, { start + kw * i++, by, kw, kh }, true));
    };
    auto spinAt = [&] (Dome& d, juce::Rectangle<int> r) { place (d, r.getRight() - 112, r.getY() + 5, 104, 28); };
    if (M)
    {
        const int w = tot > 0 ? avail * wM / tot : avail; const juce::Rectangle<int> r (x, dockY, w, dockH); boxes.push_back ({ Parts::Melody, r }); x += w + gap;
        spinAt (spinMel, r);
        if (simple)
        {
            const int fw = r.getWidth() >= 400 ? (r.getWidth() - 36) / 2 : r.getWidth() - 24;
            place (mood, r.getX() + 12, r.getY() + 34, fw, 38); if (r.getWidth() >= 400) place (melInstr, r.getX() + 24 + fw, r.getY() + 34, fw, 38);
        }
        else if (solo)
        {
            knobs ({ "density", "leap", "gate", "swing", "repeat", "lowoct", "range", "melvol", "fxmvel" }, r.getX(), r.getY() + 38, r.getWidth(), 110);
            const int fw = (r.getWidth() - 48) / 3, fy = r.getY() + 158;
            { const int w5 = (r.getWidth() - 72) / 5; place (melInstr, r.getX() + 16, fy, w5, 44); place (mood, r.getX() + 24 + w5, fy, w5, 44); place (flair, r.getX() + 32 + 2 * w5, fy, w5, 44); place (harmony, r.getX() + 40 + 3 * w5, fy, w5, 44); place (endings, r.getX() + 48 + 4 * w5, fy, w5, 44); }
            place (vary, r.getRight() - 92, r.getY() + 6, 76, 28);
        }
        else
        {
            knobs ({ "density", "leap", "gate", "swing", "range" }, r.getX(), r.getY() + 34, r.getWidth(), 98);
            const int fw = (r.getWidth() - 36) / 2;
            place (melInstr, r.getX() + 12, r.getY() + 136, fw, 40); place (mood, r.getX() + 24 + fw, r.getY() + 136, fw, 40);
            { const int w3 = (r.getWidth() - 36) / 3; place (flair, r.getX() + 12, r.getY() + 182, w3, 40); place (harmony, r.getX() + 18 + w3, r.getY() + 182, w3, 40); place (endings, r.getX() + 24 + 2 * w3, r.getY() + 182, w3, 40); }
            place (vary, r.getRight() - 92, r.getY() + 6, 76, 28);
        }
    }
    if (C)
    {
        const int w = tot > 0 ? avail * wC / tot : avail; const juce::Rectangle<int> r (x, dockY, w, dockH); boxes.push_back ({ Parts::Chords, r }); x += w + gap;
        spinAt (spinChord, r);
        if (simple)
        {
            const int fw = r.getWidth() >= 400 ? (r.getWidth() - 36) / 2 : r.getWidth() - 24;
            place (rhythm, r.getX() + 12, r.getY() + 34, fw, 38); if (r.getWidth() >= 400) place (rich, r.getX() + 24 + fw, r.getY() + 34, fw, 38);
        }
        else if (solo)
        {
            place (rhythm, r.getX() + 16, r.getY() + 42, 340, 40); place (rich, r.getX() + 16, r.getY() + 86, 340, 40); place (mVoicing, r.getX() + 16, r.getY() + 130, 340, 40);
            place (mSource, r.getX() + 372, r.getY() + 42, 340, 40); place (mLength, r.getX() + 372, r.getY() + 86, 340, 40);
            knobs ({ "strum", "chuman", "fxcvel", "chordvol" }, r.getX() + 728, r.getY() + 44, r.getWidth() - 744, 110);
        }
        else
        {
            place (rhythm, r.getX() + 12, r.getY() + 34, r.getWidth() - 24, 32); place (rich, r.getX() + 12, r.getY() + 69, r.getWidth() - 24, 32);
            knobs ({ "strum", "chuman" }, r.getX(), r.getY() + 120, r.getWidth(), 100);
        }
    }
    if (B)
    {
        const int w = tot > 0 ? avail * wB / tot : avail; const juce::Rectangle<int> r (x, dockY, w, dockH); boxes.push_back ({ Parts::Bass, r }); x += w + gap;
        spinAt (spinBass, r);
        if (simple)
        {
            const int fw = r.getWidth() >= 400 ? (r.getWidth() - 36) / 2 : r.getWidth() - 24;
            place (bassSound, r.getX() + 12, r.getY() + 34, fw, 38); if (r.getWidth() >= 400) place (bassFeel, r.getX() + 24 + fw, r.getY() + 34, fw, 38);
        }
        else if (solo)
        {
            knobs ({ "bassdrive", "basstreble", "bassvol", "bassoct" }, r.getX() + 20, r.getY() + 42, 560, 110);
            place (bassFeel, r.getX() + 620, r.getY() + 50, r.getWidth() - 640, 44);
        }
        else
        {
            knobs ({ "bassdrive", "basstreble", "bassvol" }, r.getX(), r.getY() + 34, r.getWidth(), 98);
            place (bassFeel, r.getX() + 12, r.getY() + 140, r.getWidth() - 24, 40); place (bassOct, r.getX() + 12, r.getY() + 184, r.getWidth() - 24, 40);
        }
    }
    for (auto& k : mk) if (used.count (k.second.get()) == 0) k.second->setVisible (false);
    if (C) { tiles.setBounds (juce::jlimit (20, W - 24 - 744, rhythm.getX()), rhythm.getY() - 196, 744, 190); }
    else tiles.setVisible (false);
    repaint();
}

// The simple screen: the way the plugin looked before the panels
void MelodyRipperEditor::Stage::placeSimple()
{
    const int on = proc.shownParts();
    const bool page = on == Parts::Melody, chords = proc.hears (Parts::Chords), mel = proc.hears (Parts::Melody), bassOn = proc.hears (Parts::Bass);
    boxes.clear();
    for (auto* c : std::initializer_list<juce::Component*> { &melInstr, &mood, &melSound, &rhythm, &rich, &chordSnd, &mSource, &mLength, &mVoicing, &bassSound, &bassFeel, &spinMel, &spinChord, &spinBass }) c->setVisible (false);
    auto place = [] (juce::Component& c, int x, int y, int w, int h) { c.setBounds (x, y, w, h); c.setVisible (true); };
    song.setBounds (566, 660, 204, 40);
    for (auto* f : std::initializer_list<juce::Component*> { &cMood, &cRate, &bassOct, &melRange, &melNotes, &flair, &harmony, &endings, &vary }) f->setVisible (false);
    rhythm.caption = "Style";
    // a box for each part that is on, with its dropdowns inside: 3 for the melody, 4 for the chords, 2 for the bass
    struct G { int part; std::vector<juce::Component*> items; };
    std::vector<G> gs;
    if (mel)   gs.push_back ({ Parts::Melody, { &melInstr, &mood, &melNotes, &melRange } });
    if (chords) gs.push_back ({ Parts::Chords, { &cMood, &cRate, &rich, &rhythm } });
    if (bassOn) gs.push_back ({ Parts::Bass, { &bassFeel, &bassOct } });
    int sum = 0; for (auto& q : gs) sum += (int) q.items.size();
    const int gap = 12, avail = 1152 - gap * ((int) gs.size() - 1), top = 528, boxH = 112;
    int x = 24, used = 0;
    for (size_t gi = 0; gi < gs.size(); ++gi)
    {
        auto& q = gs[gi]; const int n = (int) q.items.size();
        used += n;
        const int w = gi + 1 == gs.size() ? 24 + 1152 - x : juce::roundToInt ((float) avail * (float) n / (float) sum);
        boxes.push_back ({ q.part, { x, top, w, boxH } });
        const int inner = w - 24, cols = (inner - (n - 1) * 8) / n >= 170 ? n : (n + 1) / 2, rows = (n + cols - 1) / cols, cw = (inner - (cols - 1) * 8) / cols;
        for (int i = 0; i < n; ++i)
        {
            const int col = i % cols, row = i / cols;
            const int fy = rows == 1 ? top + 50 : top + 34 + row * 40, fh = rows == 1 ? 44 : 36;
            q.items[(size_t) i]->setBounds (x + 12 + col * (cw + 8), fy, cw, fh); q.items[(size_t) i]->setVisible (true);
        }
        x += w + gap;
    }
    (void) used;
    for (auto& k : mk) k.second->setVisible (false);
    if (chords) tiles.setBounds (20, 336, 744, 190); else tiles.setVisible (false);
    if (! chords) speed.setVisible (false);
    repaint();
}

void MelodyRipperEditor::Stage::placeLanes()
{
    const int on = proc.shownParts();
    const bool page = on == Parts::Melody;                          // the melody on its own gets a page of its own
    placeDock();
    reels.setVisible (! page);
    const int dockY = dockTop(), rollTop = page ? 78 : 134;
    { const juce::Rectangle<int> want (rollX, rollTop, rollW, dockY - 8 - rollTop); if (roll.getBounds() != want) roll.setBounds (want); }
    speed.setVisible (proc.hears (Parts::Chords) && proc.param ("uimode") != 0);
    const bool m = roll.open (0), c = roll.open (1), b = roll.open (2), chordsOn = proc.hears (Parts::Chords);
    auto y = [this] (int i) { return roll.getY() + juce::roundToInt (roll.laneTop (i)); };
    for (auto* k : std::initializer_list<juce::Component*> { &clear, &keep }) k->setVisible (m);
    newMelody.setVisible (false); newChords.setVisible (false);
    for (auto* k : std::initializer_list<juce::Component*> { &minus, &plus }) k->setVisible (! page && (c || b) && chordsOn);
    for (auto* k : std::initializer_list<juce::Component*> { &barMinus, &barPlus }) k->setVisible (! page);
    const bool ess = proc.param ("uimode") == 0;
    for (auto* d : { &spinMel, &spinChord, &spinBass }) { d->diceOnly = true; d->fun = true; d->radius = 6; d->margin = 3; }
    {                                     // each lane carries its own sound, volume and dice in its header, in both views
        spinMel.label = "Spin melody"; spinChord.label = "Spin chords"; spinBass.label = "Spin bass";
        spinMel.setVisible (m); spinChord.setVisible (c && chordsOn); spinBass.setVisible (b);
        melSound.setVisible (m); chordSnd.setVisible (c && chordsOn); bassSound.setVisible (b);
        volMel.setVisible (m); volChord.setVisible (c && chordsOn); volBass.setVisible (b);
        const int dx = rollX + rollW - 64;
        const std::tuple<Dome*, Field*, LaneVol*> ls[] = { { &spinMel, &melSound, &volMel }, { &spinChord, &chordSnd, &volChord }, { &spinBass, &bassSound, &volBass } };
        for (int i = 0; i < 3; ++i) { std::get<0> (ls[i])->setBounds (dx, y (i) + 3, 56, 30); std::get<1> (ls[i])->setBounds (dx - 208, y (i) + 3, 204, 30); std::get<2> (ls[i])->setBounds (dx - 208 - 88, y (i) + 3, 84, 30); }
        const std::pair<Dome*, int> mt[] = { { &muteMel, 0 }, { &muteChord, 1 }, { &muteBass, 2 } };
        for (auto& q : mt) { q.first->setBounds (dx - 208 - 88 - 50, y (q.second) + 3, 46, 30); }
        muteMel.setVisible (m); muteChord.setVisible (c && chordsOn); muteBass.setVisible (b);
        expandMel.setVisible (m); expandChord.setVisible (c); expandBass.setVisible (b);
        expandMel.setBounds (rollX + 66, y (0) + 3, 36, 30); expandChord.setBounds (rollX + 66, y (1) + 3, 36, 30); expandBass.setBounds (rollX + 66, y (2) + 3, 36, 30);
    }
    clear.setBounds (rollX + 112, y (0) + 1, 74, 34); keep.setBounds (rollX + 194, y (0) + 3, 90, 30);
    // zoom and bar copy live in the header of the first lane that is showing
    const int top = m ? y (0) : c ? y (1) : y (2);
    const bool any = m || c || b;
    for (auto* k : std::initializer_list<juce::Component*> { &zoomOut, &zoomIn, &zoomFit, &selectBars }) k->setVisible (any);
    copyBars.setVisible (any && roll.hasSelection());
    pasteBars.setVisible (any && roll.hasCopy());
    const int x0 = rollX + (m ? 296 : 214);
    selectBars.setBounds (x0, top + 3, 84, 30); copyBars.setBounds (x0 + 90, top + 1, 62, 34); pasteBars.setBounds (x0 + 156, top + 1, 62, 34);
    const int sl = roll.selectedLane();
    const bool dice = any && roll.hasSelection() && ! ed.view.live && ((sl == 0 && m) || (sl == 1 && c && chordsOn) || (sl == 2 && b));       // pick bars of the melody, then spin only those
    spinBars.setVisible (dice); spinBars.setBounds (x0 + 224, top + 3, 56, 30);
    const int zx = x0 + 232 + (dice ? 66 : 0);
    zoomOut.setBounds (zx, top + 1, 38, 34); zoomIn.setBounds (zx + 40, top + 1, 38, 34); zoomFit.setBounds (zx + 80, top + 1, 46, 34);
    const int home = y (c || ! b ? 1 : 2);                  // with the chords off, their buttons move in with the bass
    minus.setBounds (rollX + 112, home + 1, 42, 34); plus.setBounds (rollX + 150, home + 1, 42, 34);
    if (! rhythm.isVisible()) tiles.setVisible (false);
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
    for (const auto& gr : groups)
    {
        const auto r = gr.second.toFloat();
        g.setColour (finish().deep.withAlpha (0.45f)); g.fillRoundedRectangle (r, 9.0f);
        g.setColour (finish().pale.withAlpha (0.35f)); g.drawRoundedRectangle (r.reduced (0.5f), 9.0f, 1.0f);
        g.setColour (finish().pale); g.setFont (bold (14.0f));
        g.fillRect (r.getX() + 12, r.getY() + 11, 3.0f, 15.0f);
        g.drawText (gr.first, juce::Rectangle<float> (r.getX() + 20, r.getY() + 8, r.getWidth() - 24, 22), J::centredLeft);
    }
}

void MelodyRipperEditor::Stage::paint (juce::Graphics& g)
{
    begin (*this);
    setFinish (ed.colours);
    g.saveState();
    g.excludeClipRegion (roll.getBounds().reduced (3));          // the notes cover this part completely
    chassis (g, juce::Rectangle<float> (24, 72, 1152, (float) roll.getBottom() + 6 - 72));
    g.restoreState();
    for (const auto& b : boxes)
    {
        const auto r = b.r.toFloat();
        plate (g, r, 10, 1.0f);
        g.setColour (finish().pale); g.setFont (bold (14.0f));
        g.fillRect (r.getX() + 12, r.getY() + 11, 3.0f, 15.0f);
        g.drawText (b.part == Parts::Melody ? "MELODY" : b.part == Parts::Chords ? "CHORDS" : "BASS", juce::Rectangle<float> (r.getX() + 20, r.getY() + 8, 200, 22), J::centredLeft);
    }
    if (g.getClipBounds().intersects (juce::Rectangle<int> (28, 76, 50, 56)))             // how many bars the loop has, in the quiet corner beside the chords
    {
        g.setColour (finish().pale.withAlpha (0.78f)); g.setFont (bold (20));
        g.drawText (juce::String (juce::roundToInt (ed.view.clip.beats / 4.0)), juce::Rectangle<float> (30, 98, 46, 20), J::centred);
        g.setColour (finish().pale.withAlpha (0.5f)); g.setFont (text (10.5f));
        g.drawText (juce::roundToInt (ed.view.clip.beats / 4.0) == 1 ? "BAR" : "BARS", juce::Rectangle<float> (30, 116, 46, 13), J::centred);
    }
    if (g.getClipBounds().getY() < 70)
    {
        g.setColour (finish().pale); g.setFont (display (33));
        g.drawText ("Melody Ripper", juce::Rectangle<float> (30, 12, 230, 54), J::centredLeft);
        // a quiet note beside the genre: the tempo that suits it
        const auto& gs = genres();
        auto tempo = juce::String (gs[(size_t) juce::jlimit (0, (int) gs.size() - 1, proc.param ("genre"))].tempo);
        const bool any = ! tempo.containsAnyOf ("0123456789");
        tempo = tempo.replace (" BPM", "").replace ("-", juce::String::fromUTF8 ("\xe2\x80\x93"));
        g.setColour (finish().pale.withAlpha (0.62f));
        g.setFont (bold (15.5f)); g.drawText (any ? "Any" : tempo, juce::Rectangle<float> (186, 18, 72, 24), J::centredRight);
        g.setFont (text (12.5f)); g.drawText (any ? "tempo" : "BPM", juce::Rectangle<float> (186, 38, 72, 18), J::centredRight);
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
    setWantsKeyboardFocus (true);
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
    {   // the first time it is ever opened on this computer: how to start, then never again
        const auto seenFile = sizeFile().getSiblingFile ("welcome-seen");
        if (! seenFile.existsAsFile())
        {
            welcome.onDone = [seenFile] { seenFile.getParentDirectory().createDirectory(); seenFile.replaceWithText ("1"); };
            stage.addAndMakeVisible (welcome); welcome.setBounds (350, 230, 500, 190); welcome.toFront (false);
        }
    }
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
    const juce::String pid (id);
    if (pid == "sound" || pid == "melsound")                      // the sounds, sorted into families
    {
        const int shift = pid == "melsound" ? 1 : 0;              // the melody list starts with "Same as chords"
        struct Family { const char* name; std::vector<int> sounds; };
        static const Family families[] = { { "Pianos and keys", { 1, 5, 17 } }, { "Synths", { 6, 7, 15, 20, 2, 4, 16, 19 } }, { "Bells", { 3 } },
                                           { "Guitars", { 12, 13, 14 } }, { "Strings", { 18 } }, { "Bass", { 8, 9, 10, 11 } } };
        if (shift) m.addItem (1, p->choices[0], true, p->getIndex() == 0);
        for (const auto& f : families)
        {
            m.addSectionHeader (f.name);
            for (int s : f.sounds) if (s + shift < p->choices.size()) m.addItem (s + shift + 1, p->choices[s + shift], true, s + shift == p->getIndex());
        }
        m.addSeparator();
        m.addItem (shift + 1, p->choices[shift], true, p->getIndex() == shift);            // Off
    }
    else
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
    const int on = proc.shownParts();
    const bool chordsOn = proc.hears (Parts::Chords);
    stage.speed.setDim (! chordsOn); stage.rich.setDim (! chordsOn);
    stage.hear.repaint();
    stage.placeLanes();
    const bool tune = proc.hearsMelody() && ! view.melodyHeld;
    stage.spin.sub = on == Parts::Melody ? "New melody" : tune ? "Chords + melody" : proc.hearsMelody() && view.clip.numMelody > 0 ? "Chords, same tune" : "New chords";
    static const char* rips[] = { "", "Rip chords", "Rip melody", "Rip both", "Rip bass", "Rip both", "Rip both", "Rip all" };
    stage.ticket.label = rips[on & 7];
    for (auto* c : std::initializer_list<juce::Component*> { &stage.genre, &stage.key, &stage.scale, &stage.song, &stage.keep, &stage.rich, &stage.chordSnd, &stage.melSound, &stage.bassSound, &stage.bassFeel, &stage.cMood, &stage.cRate, &stage.bassOct, &stage.melRange, &stage.melNotes, &stage.flair, &stage.spin, &stage.ticket,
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
    const int rc = proc.param ("rollcolour");
    const int key = theme + 100 * level + 1000 * (rc + 1);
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
    if (rc == 1) stage.roll.setOwnColours (false, colours);
    else if (rc == 0)                                    // a partner that sits well with the window: warm gets blue, blue gets copper, purple gets teal
    {
        float hh, ss, bb; colours.hi.getHSB (hh, ss, bb);
        int pi = ss < 0.12f ? 0 : (hh < 0.11f || hh >= 0.93f) ? 0 : hh < 0.45f ? 1 : hh < 0.62f ? 4 : 7;
        if (theme == 9) pi = 7;                          // when the window drifts with the music, the notes keep one steady partner instead of jumping about
        stage.roll.setOwnColours (true, tinted (finishes()[(size_t) pi], level));
    }
    else stage.roll.setOwnColours (true, tinted (finishes()[(size_t) juce::jlimit (0, 8, rc - 2)], level));
    slice = 0;
}

bool MelodyRipperEditor::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::spaceKey) { stage.play.onClick(); return true; }
    return false;
}

void MelodyRipperEditor::step (float dt)
{
    setFinish (colours);
    if (const int gn = proc.param ("genre"); gn != genreSeen) { genreSeen = gn; stage.repaint (186, 10, 76, 58); }
    if (const int ui = proc.param ("uimode"); ui != uiSeen) { uiSeen = ui; stage.placeLanes(); stage.repaint(); }          // Essentials or Studio, also when the host sets it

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

    refreshKnobs();
    stage.ticket.tick (dt); stage.audio.tick (dt);
    stage.speed.tick (dt);
    stage.hear.tick (dt);
    { const bool sv = proc.numSavedMelodies() > 0 && proc.melodyIsSaved(); if (stage.heart.on != sv) { stage.heart.on = sv; stage.heart.repaint(); } }
    for (auto* d : { &stage.expandMel, &stage.expandChord, &stage.expandBass }) { const int bit = d == &stage.expandMel ? (int) Parts::Melody : d == &stage.expandChord ? (int) Parts::Chords : (int) Parts::Bass; const bool o = proc.focusPart.load() == bit; if (d->on != o) { d->on = o; d->repaint(); } }
    { const int nb = juce::roundToInt (view.clip.beats / 4.0); if (nb != barsSeen) { barsSeen = nb; stage.repaint (28, 76, 50, 56); } }
    stage.spinBars.tick (dt); for (auto* d : { &stage.muteMel, &stage.muteChord, &stage.muteBass }) { const char* id = d == &stage.muteMel ? "mutemelody" : d == &stage.muteChord ? "mutechords" : "mutebass"; const bool m = proc.param (id) != 0; if (d->on != m) { d->on = m; d->repaint(); } } stage.volMel.refresh(); stage.volChord.refresh(); stage.volBass.refresh(); stage.spin.tick (dt); stage.spinMel.tick (dt); stage.spinChord.tick (dt); stage.spinBass.tick (dt);
    if (stage.undo.isEnabled() != proc.canUndo()) stage.undo.setEnabled (proc.canUndo());
    if (stage.redo.isEnabled() != proc.canRedo()) stage.redo.setEnabled (proc.canRedo());
    const bool notes = view.clip.numMelody > 0;
    if (stage.clear.isEnabled() != notes) stage.clear.setEnabled (notes);

    if (stage.sheet.tick (dt)) stage.sheet.setTransform (juce::AffineTransform::translation (0, (1.0f - stage.sheet.slide) * 480.0f));
    if (toastHold > 0 && (toastHold -= dt) <= 0) { stage.toast.clear(); stage.repaint(); }

    static const char* watch[] = { "richness", "chordstyle", "rate", "barsper", "source", "sound", "melsound", "parts", "bass", "basssound", "bassfeel", "theme", "colourlevel" };
    int sig = 0; for (auto* w : watch) sig = sig * 31 + proc.param (w);
    if (sig != paramSig) { paramSig = sig; seen = -1; }
}
