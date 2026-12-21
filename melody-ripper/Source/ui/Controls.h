#pragma once
#include "Look.h"
#include "../PluginProcessor.h"

// Anything that wants to explain itself in the line at the foot of the window.
struct Hinted { virtual ~Hinted() = default; virtual juce::String hint() const = 0; };

struct Control : juce::Component, Hinted, juce::TooltipClient
{
    juce::String getTooltip() override { return hint(); }
    juce::String help;
    juce::String hint() const override { return help; }
    void mouseEnter (const juce::MouseEvent&) override { hover = true;  repaint(); }
    void mouseExit  (const juce::MouseEvent&) override { hover = false; repaint(); }
    bool hover = false;
    bool dim = false;                     // not in use right now
    void setDim (bool d) { if (dim != d) { dim = d; repaint(); } }
};

// A lacquered push button.
struct Dome : Control
{
    juce::String sub;                     // a quiet second line
    enum class Icon { None, Play, Undo, Redo, Plus, Minus, Help, Tweak, Drop, Headphones, Heart, Expand };
    juce::String label;
    Icon icon = Icon::None;
    float radius = 20.0f, fontSize = 24.0f, margin = 10.0f;
    bool quiet = false;                   // plain text buttons inside a lane
    bool diceOnly = false;                // just the tumbling dice, no words
    std::function<juce::Colour()> colour;
    std::function<void()> onClick, onRightClick;        // the right one is optional
    bool on = false;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent& e) override { if (e.mods.isPopupMenu() && onRightClick) { onRightClick(); return; } down = true; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override { down = false; if (fun && isEnabled() && contains (e.getPosition())) { burst = 0.0f; seed = (int) (juce::Time::getMillisecondCounter() & 0x7fffffff); } repaint(); if (isEnabled() && contains (e.getPosition()) && onClick) onClick(); }
    void enablementChanged() override { repaint(); }
    bool down = false;

    // The Spin button: tumbling dice, a flash of light and a burst of sparks when pressed. Draws only while it is moving.
    bool fun = false;
    float burst = 1.0f;                   // 0 just pressed, 1 at rest
    int seed = 1;
    bool tick (float dt) { if (burst >= 1.0f) return false; burst = juce::jmin (1.0f, burst + dt / 1.15f); repaint(); return true; }
};

// A two-position selector like an old amplifier: one side the simple screen, the other the full one.
struct Rotary : Control
{
    juce::String left, right;
    std::function<int()> state;           // 0 = left, 1 = right
    std::function<void (int)> onPick;
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent& e) override { if (contains (e.getPosition()) && onPick) onPick (state && state() == 0 ? 1 : 0); repaint(); }
};

// Small lamp with a label: on or off.
struct Lamp : Control
{
    juce::String label;
    std::function<bool()> state;
    std::function<void()> onClick;
    std::function<juce::Colour()> tintOf;  // the colour of the padlock, if it should not be the usual one
    bool padlock = false;                 // draw a padlock, shut when on, instead of the light
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent& e) override { if (contains (e.getPosition()) && onClick) onClick(); repaint(); }
};

// A recessed window showing a value. Click to choose, scroll to step.
struct Field : Control
{
    juce::String caption;
    std::function<juce::String()> value;
    std::function<void()> onOpen;
    std::function<void (int)> onStep;
    float size = 16.0f;
    bool open = false, big = false;       // big: one painted word, centred
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { if (onOpen) onOpen(); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
private:
    juce::uint32 lastStep = 0;
};

struct Knob : Control
{
    Knob (MelodyRipperProcessor& p, const char* paramId, juce::String name, std::function<juce::String (int)> fmt);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void refresh();
    void reset() { prm->setValueNotifyingHost (prm->getDefaultValue()); refresh(); }
private:
    MelodyRipperProcessor& proc;
    juce::RangedAudioParameter* prm;
    juce::String name;
    std::function<juce::String (int)> format;
    float shown = -1, startValue = 0, wheelAcc = 0;
    bool dragging = false;
    juce::uint32 lastWheel = 0;
};

// The first time the plugin is ever opened, a short note on how to start. A click closes it for good.
struct WelcomeTip : juce::Component
{
    std::function<void()> onDone;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { setVisible (false); if (onDone) onDone(); }
};

// A small volume slider that lives in a lane's header.
struct LaneVol : Control
{
    void init (MelodyRipperProcessor& p, const char* paramId) { proc = &p; prm = p.apvts.getParameter (paramId); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent& e) override { if (proc) proc->pushUndo(); if (prm) prm->beginChangeGesture(); setFrom (e.x); }
    void mouseDrag (const juce::MouseEvent& e) override { setFrom (e.x); }
    void mouseUp (const juce::MouseEvent&) override { if (prm) prm->endChangeGesture(); }
    void mouseDoubleClick (const juce::MouseEvent&) override { if (prm) { prm->setValueNotifyingHost (prm->getDefaultValue()); repaint(); } }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { if (prm) { prm->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, prm->getValue() + w.deltaY * 0.1f)); repaint(); } }
    void refresh() { if (prm && ! juce::approximatelyEqual (prm->getValue(), shown)) { shown = prm->getValue(); repaint(); } }
private:
    void setFrom (int x) { if (! prm) return; prm->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, (float) (x - 12) / juce::jmax (1.0f, (float) getWidth() - 24.0f))); repaint(); }
    MelodyRipperProcessor* proc = nullptr;
    juce::RangedAudioParameter* prm = nullptr;
    float shown = -1.0f;
};

// A few choices side by side, with a plate that slides to the one in use.
struct Segment : Control
{
    juce::StringArray options;
    std::function<int()> current;
    std::function<void (int)> onPick;
    float size = 17.0f;
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent& e) override { if (onPick) onPick (juce::jlimit (0, options.size() - 1, e.x * options.size() / juce::jmax (1, getWidth()))); repaint(); }
    void tick (float dt);
private:
    float at = -1;
};

// Chords, melody and bass. Click a name to hear only that part. Its little speaker adds it to the mix or takes it out.
struct Mixer : Control
{
    explicit Mixer (MelodyRipperProcessor& p) : proc (p) {}
    std::function<void (int)> onPick;
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent& e) override { const int i = at (e.position); if (i != hot) { hot = i; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { hot = -1; repaint(); }
    void mouseUp (const juce::MouseEvent&) override;
    juce::String hint() const override;
    juce::Rectangle<float> cell (int i) const, speaker (int i) const;       // 0 chords, 1 melody, 2 bass, 3 all
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void tick (float dt);                                                   // notices a hold, and levels moved by the DAW
    int fading() const { return fade; }                                     // the part whose fader is up, or -1
    std::function<void()> onFade;
private:
    void setLevel (int part, float v);
    juce::RangedAudioParameter* param (int part) const;
    int pressed = -1, fade = -1; float held = 0, from = 100, downY = 0, wheelUp = 0; int shownLevels = -1;
    int at (juce::Point<float>) const;                                      // which cell, plus 10 when over its speaker
    MelodyRipperProcessor& proc;
    int hot = -1;
};

// The fader that rises over a speaker while you hold it
struct Fader : juce::Component
{
    explicit Fader (MelodyRipperProcessor& p) : proc (p) { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics&) override;
    int part = 0;
    MelodyRipperProcessor& proc;
};

// How the chords are played: each tile is a tiny picture of the real pattern.
struct Tiles : Control
{
    explicit Tiles (MelodyRipperProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent& e) override { const int i = at (e.x, e.y); if (i != hot) { hot = i; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { hot = -1; repaint(); }
    void mouseUp (const juce::MouseEvent&) override;
    juce::String hint() const override;
    static const int order[16];
    bool popup = false;                         // drawn as a card that opens over the roll
    std::function<void()> onPicked;
private:
    bool bass() const { return ! proc.hears (MelodyRipperProcessor::Chords) && proc.hears (MelodyRipperProcessor::Bass); }        // a bass has its own ways of playing
    int count() const { return bass() ? bassFeels().size() : 16; }
    int rows() const { return bass() ? 1 : 2; }
    int cols() const { return (count() + rows() - 1) / rows(); }
    int at (int x, int y) const { const int c = juce::jlimit (0, cols() - 1, x * cols() / juce::jmax (1, getWidth())), r = juce::jlimit (0, rows() - 1, y * rows() / juce::jmax (1, getHeight())); return juce::jlimit (0, count() - 1, r * cols() + c); }
    MelodyRipperProcessor& proc;
    int hot = -1;
};

// The way out: a plate you pull off the panel and drop into the DAW, or click to save.
struct Ticket : Control
{
    juce::String label, sub { "Drag into your song" };
    float labelSize = 27.0f, subSize = 14.5f;
    std::function<juce::File()> makeFile;
    std::function<void()> onSave, onMenu;
    const View* view = nullptr;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent& e) override { started = e.mods.isPopupMenu(); if (started && onMenu) onMenu(); }
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent& e) override { if (! started && contains (e.getPosition()) && onSave) { onSave(); feed = 0.0f; } }
    bool tick (float dt);
    float feed = 1.0f;       // 0 = just torn, 1 = fully printed
private:
    bool started = false;
    float lift = 0.0f;
};
