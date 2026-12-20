#pragma once
#include "../PluginProcessor.h"
#include "Reels.h"
#include "Roll.h"
#include "Sheet.h"

class MelodyRipperEditor : public juce::AudioProcessorEditor, public juce::DragAndDropContainer, private juce::Timer
{
public:
    explicit MelodyRipperEditor (MelodyRipperProcessor&);
    ~MelodyRipperEditor() override;
    void paint (juce::Graphics&) override {}
    void resized() override;

    // Used by the tests and the preview renderer to run the interface without a message loop.
    void step (float dt);
    Sheet& getSheet() { return stage.sheet; }
    void pressSpin() { stage.spin.onClick(); }
    void spinFlash (float t) { stage.spin.burst = t; stage.spin.seed = 7; stage.spin.repaint(); }
    void showTweak (bool on) { stage.tweak.showing = on; if (on) { stage.tweak.setVisible (true); stage.tweak.toFront (false); } }
    float mood() const { return moodNow; }
    void getRhythmForTest (bool open) { stage.tiles.setVisible (open); if (open) stage.tiles.toFront (false); }
    void showTab (int i) { stage.tweak.tab = i; stage.showTab(); stage.tweak.repaint(); }
    Roll& getRoll() { return stage.roll; }
    void showView (int slot) { (void) slot; }

private:
    // The drawer with the finer controls. Closed until you ask for it.
    struct Tweak : juce::Component
    {
        void paint (juce::Graphics&) override;
        bool tick (float dt);
        bool showing = false; float slide = 0; int tab = 0;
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
        Field pageInstrument, genre, key, scale, song, rich, sound, melSound, bassSound, bassFeel, rhythm, length, source, colour, instrument, voicing, colourLevel, genreColour, rollColour;
        Segment speed, tabs; Mixer hear; Fader fader;
        Dome resetKnobs, spinMel, spinChord, spinBass, spin, play, undo, redo, help, tweakBtn, done, plus, minus, newChords, newMelody, clear, zoomOut, zoomIn, zoomFit, copyBars, pasteBars;
        Lamp keep, bass, selectBars;
        std::array<std::unique_ptr<Knob>, 18> knobs;
        std::array<std::unique_ptr<Knob>, 8> pageKnobs;           // the melody's own page carries its knobs on the front
        Ticket ticket;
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
    std::unique_ptr<juce::TooltipWindow> tips;
    float toastHold = 0, moodNow = 0, moodShown = -9, sinceTint = 1; int slice = -1;
    int openedAt = 0, seen = -1, themeNow = -1, paramSig = 0;
    bool spinChords = false, spinMelody = false;
    double lastTime = 0; float late = 0.016f; bool easy = false; double easyUntil = 0;
    juce::ComponentPeer* lastPeer = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MelodyRipperEditor)
};
