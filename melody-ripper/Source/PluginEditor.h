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
// A big "SPIN" button: shimmer sweep, tumbling dice, then calls onFinished
class SpinWheel : public juce::Component, private juce::Timer
{
public:
    std::function<void()> onFinished;
    void setColours (juce::Colour a, juce::Colour b) { c1 = a; c2 = b; repaint(); }
    void spin();
    bool isSpinning() const { return spinning; }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { spin(); }
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }

private:
    void timerCallback() override;
    bool spinning = false, hover = false;
    float phase = 0.0f;
    juce::uint32 startMs = 0;
    juce::Colour c1 { 0xff35c8ff }, c2 { 0xff7a7bff };
};

// A row of 2-4 choices drawn as one pill; the chosen one is lit.
class SegmentBar : public juce::Component
{
public:
    std::function<void (int)> onChange;
    void setLabels (const juce::StringArray& l) { labels = l; repaint(); }
    void setColours (juce::Colour a, juce::Colour b) { c1 = a; c2 = b; repaint(); }
    void setIndex (int i) { if (i != index) { index = i; repaint(); } }
    int getIndex() const { return index; }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (labels.isEmpty()) return;
        const int i = juce::jlimit (0, labels.size() - 1, (int) (e.position.x / ((float) getWidth() / (float) labels.size())));
        index = i; repaint();
        if (onChange) onChange (i);
    }
private:
    juce::StringArray labels;
    int index = 0;
    juce::Colour c1 { 0xff35c8ff }, c2 { 0xff7a7bff };
};

// Play / Stop button with a drawn icon
class PlayButton : public juce::Button
{
public:
    PlayButton() : juce::Button ("play") { setClickingTogglesState (true); }
    void setColours (juce::Colour a, juce::Colour b) { c1 = a; c2 = b; repaint(); }
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
private:
    juce::Colour c1 { 0xff35c8ff }, c2 { 0xff7a7bff };
};

// Full-window pop-up used for the Scales browser and the Songbook (progressions browser)
class BrowserOverlay : public juce::Component, private juce::TextEditor::Listener
{
public:
    enum class Kind { Scales, Songbook };
    explicit BrowserOverlay (MelodyRipperProcessor&);
    void open (Kind k);
    void setColours (juce::Colour accentColour, juce::Colour bgColour, juce::Colour panelColour);
    std::function<void()> onClose;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    void textEditorTextChanged (juce::TextEditor&) override { scroll = 0; rebuild(); repaint(); }
    void rebuild();
    juce::Rectangle<int> panelRect() const;
    juce::Rectangle<int> catRect() const;
    juce::Rectangle<int> listRect() const;
    juce::Rectangle<int> keysRect() const;
    void setParam (const char* id, float v);
    int readParam (const char* id) const;

    MelodyRipperProcessor& processor;
    Kind kind = Kind::Scales;
    juce::StringArray cats;
    int cat = 0;
    int scroll = 0;
    std::vector<int> shown;        // indices (scale or book) that pass the filters
    juce::TextEditor search;
    juce::TextButton doneBtn { "Done" };
    juce::Colour accent { 0xff35c8ff }, bg { 0xff090d14 }, panel { 0xff111a26 };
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
    void openBrowserForTest (int k) { overlay.open (k == 0 ? BrowserOverlay::Kind::Scales : BrowserOverlay::Kind::Songbook); }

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
    PlayButton playBtn;
    juce::TextButton scaleBtn { "Major" }, bookBtn { "Songbook" };
    juce::ComboBox lengthBox;
    SegmentBar spinTarget;
    BrowserOverlay overlay { processor };
    juce::TextButton generateBtn { "Generate melody" }, newProgBtn { "New progression" };
    juce::TextButton saveMelodyBtn { "Save melody .mid" }, saveChordsBtn { "Save chords .mid" };

    juce::ComboBox genreBox, keyBox, scaleBox, eraBox, sourceBox, outputBox, themeBox;
    juce::ComboBox levelBox, pickBox, chordsBox, barsBox, mlibBox, complexBox, strumDirBox, timingBox, instrumentBox, soundBox;
    juce::Slider volumeSl, spaceSl;
    SpinWheel wheel;
    std::array<juce::ComboBox, 8> chordRoot, chordType;
    juce::Slider densitySl, leapSl, gateSl, swingSl, lowOctSl, rangeSl, strumSl, humSl;

    PianoRoll rollMelody, rollChords;
    MidiDragHandle dragMelody, dragChords;

    struct Caption { juce::Component* comp; juce::String text; bool centred; };
    std::vector<Caption> captions;

    std::unique_ptr<ComboAttachment> lengthAtt, genreAtt, keyAtt, scaleAtt, eraAtt, sourceAtt, outputAtt, themeAtt, levelAtt, chordsAtt, barsAtt, complexAtt, strumDirAtt, timingAtt, instrumentAtt, soundAtt;
    std::unique_ptr<SliderAttachment> densityAtt, leapAtt, gateAtt, swingAtt, lowOctAtt, rangeAtt, strumAtt, humAtt, volumeAtt, spaceAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MelodyRipperEditor)
};
