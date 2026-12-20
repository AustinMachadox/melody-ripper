#pragma once
#include "Controls.h"

// The paper sheet that slides up over the drum: genres, the progression songbook, every scale, and help.
// The chord reels stay in view above it, so each choice can be seen and heard straight away.
class Sheet : public juce::Component
{
public:
    enum class Page { Genres, Songbook, Scales, Help };
    explicit Sheet (MelodyRipperProcessor&);
    void open (Page);
    void close();
    bool isOpen() const { return showing; }
    Page page() const { return current; }
    bool tick (float dt);
    void refresh (const View&);

    std::function<void (bool reels, bool drum)> willChange;      // tells the editor what should spin
    std::function<void()> onClose;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hotTab = -1; hotKey = -1; hotTile = -1; repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    void chooseTab (int);

    float slide = 0.0f;

private:
    struct List : juce::Component, Hinted
    {
        explicit List (Sheet& s) : sheet (s) {}
        void paint (juce::Graphics&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override { hot = -1; repaint(); }
        void mouseUp (const juce::MouseEvent&) override;
        juce::String hint() const override;
        int indexAt (juce::Point<int>) const;
        juce::Rectangle<float> addButton (int row) const { return { (float) getWidth() - 108, (float) (row * rowH) + 10, 92, 28 }; }
        Sheet& sheet;
        std::vector<int> items;
        int hot = -1; bool hotAdd = false;
        static constexpr int rowH = 49, cellH = 34, cols = 4;
    };
    void rebuildList();
    juce::Rectangle<float> panel() const { return getLocalBounds().toFloat().withTrimmedBottom (-30); }
    juce::Rectangle<float> closeArea() const { return { (float) getWidth() - 112, 16, 92, 34 }; }
    juce::Rectangle<float> tabArea (int i) const;
    juce::Rectangle<float> keyArea (int semi) const;
    juce::Rectangle<float> tileArea (int i) const;
    juce::StringArray tabs() const;

    MelodyRipperProcessor& proc;
    View view;
    Page current = Page::Songbook;
    bool showing = false;
    int songTab = 0, scaleTab = 0, hotTab = -1, hotKey = -1, hotTile = -1, loaded = -1;
    juce::Viewport viewport;
    List list { *this };
    juce::TextEditor search;
};
