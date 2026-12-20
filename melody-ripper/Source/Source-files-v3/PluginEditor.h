#pragma once
#include "PluginProcessor.h"
#include <functional>
#include <memory>
#include <vector>

struct Theme
{
    const char* name;
    juce::Colour bg, panel, accent;
};

const std::array<Theme, 9>& getThemes();

// ------------------------------------------------------------------------
class PianoRoll : public juce::Component
{
public:
    explicit PianoRoll (MelodyRipperProcessor& p) : proc (p) {}

    void setColours (juce::Colour accentColour, juce::Colour bgColour);
    void refresh();
    void setPlayhead (bool isRunning, double beats);

    void paint (juce::Graphics&) override;
    void resized() override { updateGeometry(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    void updateGeometry();
    void computeRange();
    double xToBeat (float x) const;
    float beatToX (double beat) const;
    int yToPitch (float y) const;
    float pitchToY (int pitch) const;
    int hitTest (juce::Point<float> p) const;
    void push();

    MelodyRipperProcessor& proc;
    ClipSnapshot snap;
    int seenVersion = -1;
    int scaleMask = 0;
    int lowNote = 48, highNote = 84;

    juce::Rectangle<int> gridArea;
    static constexpr int keyW = 40;
    static constexpr int rulerH = 22;

    juce::Colour accent { 0xff4aa8ff }, bg { 0xff12161f };
    bool playing = false;
    double playBeats = 0.0;

    enum class Mode { None, Move, Resize };
    Mode mode = Mode::None;
    int dragIdx = -1;
    double grabOffset = 0.0;
    double lastLength = 0.5;
};

// ------------------------------------------------------------------------
class MidiDragHandle : public juce::Component
{
public:
    std::function<juce::File()> makeFile;
    juce::String text;
    juce::Colour panel { 0xff1e2633 }, accent { 0xff4aa8ff };

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { started = false; }
    void mouseDrag (const juce::MouseEvent&) override;

private:
    bool started = false;
};

// ------------------------------------------------------------------------
class MelodyRipperEditor : public juce::AudioProcessorEditor,
                           private juce::Timer
{
public:
    explicit MelodyRipperEditor (MelodyRipperProcessor&);
    ~MelodyRipperEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    void timerCallback() override;
    void setTab (bool chordsTab);
    void updateVisibility();
    void applyTheme (int index);
    void syncChordCards();
    void setupCombo (juce::ComboBox&, const juce::String& paramId, const juce::String& caption);
    void setupKnob (juce::Slider&, const juce::String& caption);
    void randomiseParam (const char* id, int maxValue);
    void saveMidi (bool chords);

    MelodyRipperProcessor& processor;
    ClipSnapshot cardSnap;

    juce::LookAndFeel_V4 laf;
    int appliedTheme = -1;
    Theme theme { "", juce::Colour (0xff12161f), juce::Colour (0xff1e2633), juce::Colour (0xff4aa8ff) };

    bool chordsTab = false;
    int uiVersion = -1;
    int shownGenre = -1;
    juce::String shownChord;
    juce::String statusText;
    int statusTicks = 0;

    juce::TextButton melodyTabBtn { "Melody" }, chordsTabBtn { "Chords" }, previewBtn { "Preview" };
    juce::TextButton generateBtn { "Generate melody" }, newProgBtn { "New progression" };
    juce::TextButton saveMelodyBtn { "Save melody .mid" }, saveChordsBtn { "Save chords .mid" };

    juce::ComboBox genreBox, keyBox, scaleBox, sourceBox, outputBox, themeBox, chordsBox, barsBox;
    std::array<juce::ComboBox, 8> chordRoot, chordType;
    juce::Slider densitySl, leapSl, gateSl, swingSl, lowOctSl, rangeSl;

    PianoRoll roll;
    MidiDragHandle dragMelody, dragChords;

    struct Caption { juce::Component* comp; juce::String text; bool centred; };
    std::vector<Caption> captions;

    std::unique_ptr<ComboAttachment> genreAtt, keyAtt, scaleAtt, sourceAtt, outputAtt, themeAtt, chordsAtt, barsAtt;
    std::unique_ptr<SliderAttachment> densityAtt, leapAtt, gateAtt, swingAtt, lowOctAtt, rangeAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MelodyRipperEditor)
};
