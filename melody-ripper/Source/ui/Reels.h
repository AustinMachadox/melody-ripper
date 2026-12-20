#pragma once
#include "Controls.h"

// The chords. Each one is a painted reel: turn it to try another chord, spin them all for a new progression.
class Reels : public Control
{
public:
    explicit Reels (MelodyRipperProcessor& p) : proc (p) {}
    void update (const View&, bool spin);
    bool tick (float dt);
    void setPlayhead (bool on, double beat);
    juce::String hint() const override;

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool spinning() const;

private:
    struct Reel
    {
        std::vector<theory::ProgChord> ring;        // [index] is what faces you
        float pos = 0, target = 0;                  // in ring steps
        float t = 1, dur = 1, from = 0;             // spin animation
        int   shown = 0;                            // ring step last sent to the engine
        double start = 0, beats = 4;
        bool locked = false;
        float glow = 0;
    };
    juce::Rectangle<float> boundsOf (int) const;
    int  at (float x) const;
    void drawReel (juce::Graphics&, int);
    void turnTo (int reel, int step);
    void menu (int reel);
    void beginTurn (int reel);

    MelodyRipperProcessor& proc;
    View view;
    std::vector<Reel> reels;
    int hot = -1, dragging = -1;
    float dragFrom = 0, wheel = 0;
    bool moved = false, playing = false, turning = false;
    double beat = 0;
    juce::uint32 lastWheel = 0;
};
