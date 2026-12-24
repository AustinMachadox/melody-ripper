#pragma once
#include "../PluginProcessor.h"
#include "Reels.h"
#include "Roll.h"
#include "Sheet.h"
#include <map>

class MelodyRipperEditor : public juce::AudioProcessorEditor, public juce::DragAndDropContainer, private juce::Timer
{
public:
    explicit MelodyRipperEditor (MelodyRipperProcessor&);
    ~MelodyRipperEditor() override;
    void paint (juce::Graphics&) override {}
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;        // the space bar plays and stops the built-in preview

    // Used by the tests and the preview renderer to run the interface without a message loop.
    void step (float dt);
    Sheet& getSheet() { return stage.sheet; }
    void pressSpin() { stage.spin.onClick(); }
    void selectBarsForTest (int lane, int a, int b) { stage.roll.setSelectMode (true); stage.roll.selectBars (lane, a, b); stage.placeLanes(); }
    void spinFlash (float t) { stage.spin.burst = t; stage.spin.seed = 7; stage.spin.repaint(); }
    void showTweak (bool on) { stage.tweak.showing = on; stage.tweak.slide = on ? 1.0f : 0.0f; stage.tweak.setVisible (on); if (on) stage.tweak.toFront (false); }
    float mood() const { return moodNow; }
    void getRhythmForTest (bool open) { stage.tiles.setVisible (open); if (open) stage.tiles.toFront (false); }
    void showTab (int i) { stage.tweak.tab = i; stage.showTab(); stage.tweak.repaint(); }
    Roll& getRoll() { return stage.roll; }
    void refreshKnobs() { for (auto* m : { &stage.mk, &stage.tk }) for (auto& k : *m) k.second->refresh(); }
    void showView (int slot) { (void) slot; }

private:
    // The drawer with the finer controls. Closed until you ask for it.
    struct Tweak : juce::Component
    {
        void paint (juce::Graphics&) override;
        bool tick (float dt);
        bool showing = false; float slide = 0; int tab = 0;
        std::vector<std::pair<juce::String, juce::Rectangle<int>>> groups;       // the labelled boxes of knobs
    };
    struct Stage : juce::Component
    {
        explicit Stage (MelodyRipperEditor&);
        void showTab();
        void paint (juce::Graphics&) override;
        void paintOverChildren (juce::Graphics&) override;
        void resized() override;
        void placeLanes();

        MelodyRipperEditor& ed;
        MelodyRipperProcessor& proc;
        Reels reels; Roll roll; Tiles tiles; Tweak tweak; Sheet sheet;
        // the front of the plugin
        Field genre, key, scale, song, rich, chordSnd, melSound, bassSound, bassFeel, rhythm, mSource, mLength, mVoicing, melInstr, mood, cMood, cRate, bassOct, melRange, melNotes, flair, harmony, endings;
        // the drawer
        Field source, length, voicing, tChordSnd, tInstr, tMood, tFlair, tHarmony, tEndings, tGenreSounds, tMelSound, tBassSound, tBassFeel, colour, colourLevel, genreColour, rollColour;
        Segment speed, tabs; Rotary viewMode; Mixer hear; Fader fader;
        Dome barMinus, barPlus, expandMel, expandChord, expandBass, heart, vary, muteMel, muteChord, muteBass, spinBars, resetKnobs, resetPart, spinMel, spinChord, spinBass, spin, play, undo, redo, help, tweakBtn, done, plus, minus, newChords, newMelody, clear, zoomOut, zoomIn, zoomFit, copyBars, pasteBars;
        Lamp keep, bass, selectBars;
        std::map<juce::String, std::unique_ptr<Knob>> mk, tk;      // knobs on the front, and knobs in the drawer, by parameter
        struct Box { int part; juce::Rectangle<int> r; };
        std::vector<Box> boxes;                                    // the three panels under the rolls
        void placeDock();
        void placeSimple();
        int dockTop() const;
        void placeTweak();
        Knob* knobAt (std::map<juce::String, std::unique_ptr<Knob>>&, const juce::String& id, juce::Rectangle<int> r, bool show);
        Ticket ticket, audio;
        LaneVol volMel, volChord, volBass;
        juce::String toast;
    };

    void timerCallback() override;
    void menuFor (Field&, const char* param, std::vector<int> order = {});
    void sync();
    void say (const juce::String&, float seconds);
    void followMood (float dt);

    MelodyRipperProcessor& proc;
    look::LookAndFeel laf;
    look::Finish colours;
    View view;
    Stage stage;
    WelcomeTip welcome;
    std::unique_ptr<juce::TooltipWindow> tips;
    float toastHold = 0, moodNow = 0, moodShown = -9, sinceTint = 1; int slice = -1;
    int uiSeen = -1, openedAt = 0, seen = -1, themeNow = -1, paramSig = 0; int genreSeen = -1, barsSeen = -1;
    bool spinChords = false, spinMelody = false;
    double lastTime = 0; float late = 0.016f; bool easy = false; double easyUntil = 0;
    juce::ComponentPeer* lastPeer = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MelodyRipperEditor)
};
