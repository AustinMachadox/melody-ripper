#include "PluginEditor.h"

MelodyRipperEditor::MelodyRipperEditor (MelodyRipperProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    setSize (400, 220);
    startTimerHz (15);
}

MelodyRipperEditor::~MelodyRipperEditor()
{
    stopTimer();
}

void MelodyRipperEditor::timerCallback()
{
    auto now = processor.getChordText();
    if (now != shownChord)
    {
        shownChord = now;
        repaint();
    }
}

void MelodyRipperEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff1b1d23));

    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("Melody Ripper", getLocalBounds().removeFromTop (50), juce::Justification::centred);

    g.setColour (juce::Colour (0xff7fd1ff));
    g.setFont (juce::FontOptions (64.0f, juce::Font::bold));
    g.drawText (shownChord, getLocalBounds().withTrimmedTop (50).withTrimmedBottom (50),
                juce::Justification::centred);

    g.setColour (juce::Colours::grey);
    g.setFont (juce::FontOptions (14.0f));
    g.drawText ("Hold a chord to hear the test arpeggio (step 1 build)",
                getLocalBounds().removeFromBottom (40), juce::Justification::centred);
}
