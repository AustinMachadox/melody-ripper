#pragma once
#include "PluginProcessor.h"

class MelodyRipperEditor : public juce::AudioProcessorEditor,
                           private juce::Timer
{
public:
    explicit MelodyRipperEditor (MelodyRipperProcessor&);
    ~MelodyRipperEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override {}

private:
    void timerCallback() override;

    MelodyRipperProcessor& processor;
    juce::String shownChord;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MelodyRipperEditor)
};
