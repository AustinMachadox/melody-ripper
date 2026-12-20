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

// ---------------------------------------------------------------------------
// Dark "futuristic" look, with DM-1100 style knobs (black fluted body, skirt,
// spun-silver top and a white indicator line).
class FuturisticLookAndFeel : public juce::LookAndFeel_V4
{
public:
    FuturisticLookAndFeel();
    void setTheme (const Theme& t);

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                       int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float minSliderPos, float maxSliderPos, juce::Slider::SliderStyle, juce::Slider&) override;

    juce::Colour accent { 0xff35c8ff }, accent2 { 0xff7a7bff }, panel { 0xff111a26 }, bg { 0xff090d14 };
};

// ---------------------------------------------------------------------------
// Sliding two-way switch (Melody | Chords)
class ModeSwitch : public juce::Component, private juce::Timer
{
public:
    ModeSwitch();
    std::function<void (int)> onChange;
    void setIndex (int index, bool animate);
    int getIndex() const { return index; }
    void setColours (juce::Colour accentColour, juce::Colour panelColour);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    int index = 0;
    float pos = 0.0f;
    juce::Colour accent { 0xff35c8ff }, panel { 0xff111a26 };
};

// ---------------------------------------------------------------------------
// A fun spinning wheel: spins and slows down, then calls onFinished (used by "Generate melody")
class SpinWheel : public juce::Component, private juce::Timer
{
public:
    std::function<void()> onFinished;
    void setColours (juce::Colour a, juce::Colour b) { c1 = a; c2 = b; repaint(); }
    void spin();
    bool isSpinning() const { return spinning; }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { spin(); }

private:
    void timerCallback() override;
    bool spinning = false;
    float angle = 0.0f, startAngle = 0.0f, totalTurn = 0.0f;
    juce::uint32 startMs = 0;
    juce::Colour c1 { 0xff35c8ff }, c2 { 0xff7a7bff };
};

// ---------------------------------------------------------------------------
// Piano roll with scrolling and zoom. Edits either the melody or the chord notes.
class PianoRoll : public juce::Component, private juce::ScrollBar::Listener, private juce::Timer
{
public:
    enum class Target { Melody, Chords };

    PianoRoll (MelodyRipperProcessor& p, Target t);

    void setColours (juce::Colour accentColour, juce::Colour bgColour);
    void refresh();
    void setPlayhead (bool isRunning, double beats);
    std::function<void (int)> onBarRegen;   // melody roll only: re-roll one bar
    std::function<juce::File()> makeFile;   // for the "drag MIDI out" chip in the toolbar

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    void scrollBarMoved (juce::ScrollBar*, double newRangeStart) override;
    void timerCallback() override;
    juce::Rectangle<float> barButtonRect (int bar) const;
    int barButtonAt (juce::Point<float> p) const;
    int flashBar = -1, hoverBar = -1;
    juce::Rectangle<int> dragChip;
    bool chipDown = false, chipStarted = false;
    float flashAlpha = 0.0f;

    std::vector<Note>& editNotes() { return target == Target::Melody ? snap.melody : snap.chords; }
    const std::vector<Note>& ghostNotes() const { return target == Target::Melody ? snap.chords : snap.melody; }

    void applyZoom();
    void clampScroll();
    void updateScrollBars();
    void zoomXBy (double factor, float anchorX);
    void zoomYBy (float factor, float anchorY);
    void fitView();
    void centreOnNotes();

    double xToBeat (float x) const;
    float beatToX (double beat) const;
    int yToPitch (float y) const;
    float pitchToY (int pitch) const;
    int hitTest (juce::Point<float> p) const;
    void push();

    MelodyRipperProcessor& proc;
    const Target target;
    ClipSnapshot snap;
    int seenVersion = -1;
    int scaleMask = 0;
    bool needsCentre = true;

    juce::Rectangle<int> gridArea, rulerArea, toolbarArea;
    static constexpr int keyW = 44;
    static constexpr int rulerH = 24;
    static constexpr int toolbarH = 26;
    static constexpr int barSize = 12;

    double zoomX = 1.0, pxPerBeat = 40.0, scrollX = 0.0;
    float rowH = 13.0f;
    double scrollY = 0.0;

    juce::TextButton hMinus { "-" }, hPlus { "+" }, vMinus { "-" }, vPlus { "+" }, fitBtn { "Fit" };
    juce::ScrollBar hBar { false }, vBar { true };

    juce::Colour accent { 0xff35c8ff }, accent2 { 0xff7a7bff }, bg { 0xff090d14 };
    bool playing = false;
    double playBeats = 0.0;
    int hoverIdx = -1;

    enum class Mode { None, Move, Resize };
    Mode mode = Mode::None;
    int dragIdx = -1;
    double grabOffset = 0.0;
    double lastLength = 0.5;
};

// ---------------------------------------------------------------------------
class MidiDragHandle : public juce::Component
{
public:
    std::function<juce::File()> makeFile;
    juce::String text;
    juce::Colour panel { 0xff111a26 }, accent { 0xff35c8ff };

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { started = false; }
    void mouseDrag (const juce::MouseEvent&) override;

private:
    bool started = false;
};

// ---------------------------------------------------------------------------
class MelodyRipperEditor : public juce::AudioProcessorEditor,
                           private juce::Timer
{
public:
    explicit MelodyRipperEditor (MelodyRipperProcessor&);
    ~MelodyRipperEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    // used by the headless screenshot tool
    void showChordsTab (bool chords) { setTab (chords); modeSwitch.setIndex (chords ? 1 : 0, false); }

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    void timerCallback() override;
    void setTab (bool chordsTab);
    void updateVisibility();
    void applyTheme (int index);
    void syncChordCards();
    void refreshLibraryBoxes (bool force);
    void setupCombo (juce::ComboBox&, const juce::String& paramId, const juce::String& caption);
    void setupKnob (juce::Slider&, const juce::String& caption);
    void randomiseParam (const char* id, int maxValue);
    void saveMidi (bool chords);

    MelodyRipperProcessor& processor;
    ClipSnapshot cardSnap;

    FuturisticLookAndFeel laf;
    int appliedTheme = -1;
    Theme theme { "", juce::Colour (0xff090d14), juce::Colour (0xff111a26), juce::Colour (0xff35c8ff) };

    bool chordsTab = false;
    int uiVersion = -1;
    int shownGenre = -1;
    int librarySig = -1;
    juce::String shownChord;
    juce::String statusText;
    int statusTicks = 0;

    ModeSwitch modeSwitch;
    juce::TextButton previewBtn { "Preview" };
    juce::TextButton generateBtn { "Generate melody" }, newProgBtn { "New progression" };
    juce::TextButton saveMelodyBtn { "Save melody .mid" }, saveChordsBtn { "Save chords .mid" };

    juce::ComboBox genreBox, keyBox, scaleBox, eraBox, sourceBox, outputBox, themeBox;
    juce::ComboBox levelBox, pickBox, chordsBox, barsBox, mlibBox, complexBox, strumDirBox, timingBox, instrumentBox, soundBox;
    juce::Slider volumeSl;
    SpinWheel wheel;
    std::array<juce::ComboBox, 8> chordRoot, chordType;
    juce::Slider densitySl, leapSl, gateSl, swingSl, lowOctSl, rangeSl, strumSl, humSl;

    PianoRoll rollMelody, rollChords;
    MidiDragHandle dragMelody, dragChords;

    struct Caption { juce::Component* comp; juce::String text; bool centred; };
    std::vector<Caption> captions;

    std::unique_ptr<ComboAttachment> genreAtt, keyAtt, scaleAtt, eraAtt, sourceAtt, outputAtt, themeAtt, levelAtt, chordsAtt, barsAtt, complexAtt, strumDirAtt, timingAtt, instrumentAtt, soundAtt;
    std::unique_ptr<SliderAttachment> densityAtt, leapAtt, gateAtt, swingAtt, lowOctAtt, rangeAtt, strumAtt, humAtt, volumeAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MelodyRipperEditor)
};
