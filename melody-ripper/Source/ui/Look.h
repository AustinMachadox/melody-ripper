#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <functional>
#include <map>

// The look: one block of anodised metal, in one colour, lit from above. Every shade on screen comes from that colour.
namespace look
{
    using juce::Colour; using juce::Graphics; using juce::Rectangle; using juce::Image;

    constexpr int W = 1200, H = 748;          // design size, scaled to the window

    struct Finish { const char* name; Colour hi, lo, deep, pale, accent, melody; };
    const std::array<Finish, 9>& finishes();

    const Finish& finish();
    void setFinish (const Finish&);
    Finish rotated (const Finish&, float hueShift, float saturation);     // a partner colour for the piano roll
    Finish tinted (const Finish&, int level);   // 0 full, 1 balanced, 2 minimal, 3 none: how much of the colour reaches the panels
    Finish moodFinish (float mood);          // -1 dusk and dust, +1 full gold

    const Colour ink { 0xff10131a };
    Colour inkOn (Colour background);

    juce::Font display (float size);       // Bodoni Moda: the engraver's face, as on sheet music
    juce::Font text (float size);
    juce::Font bold (float size);

    // Text with real flat signs: "Bbm7b5" is drawn as B♭m7♭5.
    float musicWidth (const juce::Font&, const juce::String&);
    void  music (Graphics&, const juce::Font&, const juce::String&, float x, float baseline);
    void  musicIn (Graphics&, const juce::Font&, const juce::String&, Rectangle<float>, juce::Justification);

    // ---- materials: shaded once, then recoloured cheaply whenever the mood moves
    float scaleOf (Graphics&);
    void  begin (const juce::Component&);                                   // call first in paint(): lets pictures land exactly on the pixel grid, which is many times faster
    void  blit (Graphics&, const Image&, Rectangle<float>);

    void  chassis (Graphics&, const Rectangle<float>& well);
    void  dome (Graphics&, Rectangle<float> r, float radius, Colour, float press, float lit = 0.0f, float bevel = 0.0f);
    void  knob (Graphics&, juce::Point<float> centre, float radius);
    void  cylinder (Graphics&, Rectangle<float>, float strength = 1.0f);     // light and shade for a horizontal drum
    void  metal (Graphics&, Rectangle<float>);                              // a turned steel collar on the same axle
    void  slotField (Graphics&, Rectangle<float>, float radius, bool hot);  // recessed glass field for text
    void  engrave (Graphics&, const juce::String&, Rectangle<float>, const juce::Font&, juce::Justification, float alpha = 1.0f);
    void  plate (Graphics&, Rectangle<float>, float radius, float shadow);
    void  clearCache();

    struct LookAndFeel : juce::LookAndFeel_V4
    {
        LookAndFeel();
        void drawPopupMenuBackgroundWithOptions (Graphics&, int, int, const juce::PopupMenu::Options&) override;
        void drawPopupMenuItem (Graphics&, const Rectangle<int>&, bool, bool, bool, bool, bool, const juce::String&, const juce::String&, const juce::Drawable*, const Colour*) override;
        void drawPopupMenuSectionHeader (Graphics&, const Rectangle<int>&, const juce::String&) override;
        juce::Font getPopupMenuFont() override { return text (15.0f); }
        int getPopupMenuBorderSize() override { return 8; }
        void getIdealPopupMenuItemSize (const juce::String&, bool, int, int&, int&) override;
        void drawScrollbar (Graphics&, juce::ScrollBar&, int, int, int, int, bool, int, int, bool, bool) override;
        void fillTextEditorBackground (Graphics&, int, int, juce::TextEditor&) override {}
        void drawTextEditorOutline (Graphics&, int, int, juce::TextEditor&) override {}
    };
}
