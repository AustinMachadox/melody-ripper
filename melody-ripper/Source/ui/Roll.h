#pragma once
#include "Controls.h"

// The notes. Chords are always in view with their names on them. The melody has its own lane above,
// with the notes of each chord lit behind it, so you can write on top of what is playing.
class Roll : public Control
{
public:
    static constexpr int gutter = 44, header = 36;
    explicit Roll (MelodyRipperProcessor& p) : proc (p) { setWantsKeyboardFocus (true); setMouseClickGrabsKeyboardFocus (false); }
    void update (const View&, bool spinChords, bool spinMelody);
    bool tick (float dt);
    void setPlayhead (bool on, double beat);
    void recolour() { bedDirty = dirty = true; }        // the window decides when to redraw
    juce::String hint() const override;

    // Zoom and bar selection. All three lanes share one time axis.
    void zoomBy (double factor);
    void zoomFit();
    bool zoomed() const { return vSpan > 0.0; }
    void setSelectMode (bool on) { selMode = on; if (! on) { selA = selB = -1; if (onSelection) onSelection(); } ghost = {}; repaint(); }
    void selectBars (int lane, int a, int b) { selLane = lane; selA = a; selB = b; repaint(); }
    bool selectMode() const { return selMode; }
    bool hasSelection() const { return selA >= 0; }
    void animateMelodyBars (int a, int b) { animA = juce::jmin (a, b); animB = juce::jmax (a, b); barsOnly = true; }
    int selectedLane() const { return selLane; }
    int selectedFirst() const { return juce::jmin (selA, selB); }
    int selectedLast() const { return juce::jmax (selA, selB); }
    bool copyBars();                                        // remember the selected bars, in the lane they were picked in
    bool pasteBars();                                       // put them down starting at the selected bar
    bool hasCopy() const { return board.lane >= 0; }
    bool keyPressed (const juce::KeyPress&) override;
    std::function<void()> onSelection;
    std::function<void (const juce::String&)> onSay;

    // Three lanes from the top: 0 melody, 1 chords, 2 bass. Each has a header.
    float laneTop (int i) const { float t = 0; for (int k = 0; k < i; ++k) t += share[(size_t) k]; return t * (float) getHeight(); }
    float laneHeight (int i) const { return share[(size_t) i] * (float) getHeight(); }
    bool open (int i) const { return laneHeight (i) > (float) header; }
    std::function<void()> onLayout;
    juce::Rectangle<float> noteArea (bool bass, int i) const { return i < (int) (bass ? low : chords).size() ? blockBounds (i, bass) : juce::Rectangle<float>(); }
    float rowHeight (bool bass) const { return (bass ? bassLane() : chordLane()).row(); }

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hotHeader = -1; hotBar = false; hotNote = hotChord = hotLow = -1; ghost = {}; hover = false; repaint(); }
    using Parts = MelodyRipperProcessor::Parts;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    int headerAt (juce::Point<float>) const;
    void focusChanged() { customFor = -1; divider = -1; computeRange (false); bedDirty = dirty = true; if (onLayout) onLayout(); repaint(); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    struct Lane
    {
        juce::Rectangle<float> r; int low = 60, high = 72;
        float row() const { return r.getHeight() / (float) (high - low + 1); }
        float y (int pitch) const { return r.getY() + (float) (high - pitch) * row(); }
        int pitch (float yy) const { return juce::jlimit (low, high, high - (int) std::floor ((yy - r.getY()) / row())); }
    };
    Lane lane (int i) const;
    Lane melodyLane() const { return lane (0); }
    Lane chordLane() const { return lane (1); }
    Lane bassLane() const { return lane (2); }
    std::array<float, 3> wantShare() const;
    juce::Rectangle<float> bassBounds (const Note&, const Lane&) const;
    juce::Rectangle<float> marked() const;                   // the area of whatever is lit up under the mouse
    double span() const { return vSpan > 0.0 ? vSpan : view.clip.beats; }
    float xAt (double beat) const { return (float) gutter + (float) ((beat - vStart) / span()) * (float) (getWidth() - gutter); }
    double beatAt (float x) const { return vStart + (x - (float) gutter) / (float) (getWidth() - gutter) * span(); }
    int barAt (float x) const { return juce::jlimit (0, juce::jmax (0, (int) std::ceil (view.clip.beats / 4.0 - 1e-6) - 1), (int) std::floor (beatAt (x) / 4.0)); }
    void clampView();
    juce::Rectangle<float> noteBounds (const Note&, const Lane&) const;
    int hit (juce::Point<float>) const;
    int chordHit (juce::Point<float>) const;
    juce::Rectangle<float> chordBounds (const Note&, const Lane&, int gap) const;
    void computeRange (bool keepView = false);
    bool strip() const { return proc.param ("bass") != 0 && ! proc.hears (Parts::Bass); }      // the held root has a row under the chords
    static constexpr float rootH = 20;
    int slotAt (double beat) const;
    int snapped (int pitch, bool any) const;
    void litRows (juce::Graphics&, const Lane&, float strength);
    void keyboard (juce::Graphics&, const Lane&);
    void blockDown (const juce::MouseEvent&, bool bass);
    int bassHit (juce::Point<float>) const;
    bool byHand (int slot, bool bass) const;
    void takeHand (const Note& grabbedNote);                 // from here on this chord is timed by hand
    void pushHand();
    juce::Rectangle<float> blockBounds (int i, bool bass) const;
    void drawBed (juce::Graphics&);
    void drawNotes (juce::Graphics&);
    void drawBlock (juce::Graphics&, juce::Rectangle<float>, int pitch, juce::Colour, bool name);
    void drawChords (juce::Graphics&, const std::vector<Note>&, float roll, bool names);
    void drawBass (juce::Graphics&, const std::vector<Note>&, float roll);
    void drawMelody (juce::Graphics&, const std::vector<Note>&, float roll);
    void drawNote (juce::Graphics&, const Note&, juce::Rectangle<float>, float glow, bool hot);
    float columnRoll (double start, float t) const;
    void push();
    void eraseAt (juce::Point<float>);

    MelodyRipperProcessor& proc;
    View view;
    std::vector<Note> notes, oldNotes, chords, oldChords, low, oldLow;
    int mLow = 60, mHigh = 78, cLow = 48, cHigh = 72, bLow = 28, bHigh = 44;
    std::vector<int> gaps;                         // semitones to the nearest note sounding with each chord note
    std::array<float, 3> share { 0, 1, 0 }, custom { 0, 1, 0 };
    int customFor = -1, divider = -1, hotHeader = -1; bool hotBar = false;                         // lanes sized by hand for this mix of parts
    int dividerAt (float y) const;
    float rollM = 1, rollC = 1;
    int animA = -1, animB = -1; bool barsOnly = false;          // when only some bars of the melody were spun, only those roll
    bool playing = false, dirty = true, bedDirty = true, started = false;
    double beat = 0;
    juce::uint64 bedKey = 0;
    juce::Image bed, still;                                   // rows and keys; the same with the notes on

    enum class Mode { None, Move, Stretch, Erase, Chord, HandMove, HandStretch } mode = Mode::None;
    int grabbed = -1, hotNote = -1, lastPitch = -1;
    double grabBeat = 0, startBeat = 0, lastLength = 0.5;
    juce::uint32 lastWheel = 0;
    double tStart = 0, tSpan = 0; bool animView = false, barDrag = false; double barGrab = 0;     // where the view is heading, so zooming glides
    bool single() const { return (open (0) ? 1 : 0) + (open (1) ? 1 : 0) + (open (2) ? 1 : 0) == 1; }           // one lane filling the roll
    juce::Rectangle<float> barRect() const { return { (float) gutter + 6.0f, (float) getHeight() - 15.0f, (float) getWidth() - (float) gutter - 14.0f, 9.0f }; }
    bool barShown() const { return (single() || zoomed()) && getHeight() > 120; }
    void glideTo (double start, double span);
    void drawScrollbar (juce::Graphics&);
    double vStart = 0, vSpan = 0;                  // the part of the clip in view; a span of 0 shows all of it
    int selA = -1, selB = -1, selLane = 0; bool selMode = false, selDrag = false;     // selected bars, first to last, in one lane
    struct Board { int lane = -1, bars = 0; std::vector<Note> notes; struct Chord { int semi = 0, type = 0; bool ok = false; std::vector<int> voicing; std::vector<Note> hand; }; std::vector<Chord> chords; std::vector<int> roots; } board;
    int laneAt (float y) const { for (int i = 0; i < 3; ++i) if (open (i) && y >= laneTop (i) && y < laneTop (i) + laneHeight (i)) return i; return -1; }
    look::Finish own; bool useOwn = false;
public:
    juce::Colour laneColour (int lane) const { const auto& f = useOwn ? own : look::finish(); return lane == 0 ? f.melody : f.accent; }       // the colour of a lane's name, so buttons can match it
private:
public:
    void setOwnColours (bool on, const look::Finish& f) { useOwn = on; own = f; bedDirty = dirty = true; repaint(); }
private:
    int hotLow = -1; bool hotEnd = false;
    bool handBass = false, atEnd = false;                    // which lane is being edited, and whether by the end of a note
    std::vector<Note> hand; int handAt = -1;
    Note pressed; juce::Point<float> pressAt; double blockLength = 1.0;
    int hotChord = -1, slot = -1, voice = -1, lift = 0;      // the chord note being moved
    bool undoSaved = false;
    std::vector<int> voicing;
    juce::Rectangle<float> ghost; int ghostPitch = 0;        // where a click would add a note
};
