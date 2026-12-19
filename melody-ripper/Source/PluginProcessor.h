#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <set>

class MelodyRipperProcessor : public juce::AudioProcessor
{
public:
    MelodyRipperProcessor();
    ~MelodyRipperProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}

    // Read by the editor (message thread)
    juce::String getChordText() const;

private:
    void detectChord();

    std::set<int> held;                 // currently held input notes
    std::atomic<int> chordRoot { -1 };  // 0-11, or -1 for none
    std::atomic<int> chordType { -1 };  // index into chord type table, or -1

    double sampleRate = 44100.0;
    double freeRunPpq = 0.0;            // clock used when the host transport is stopped
    int lastNote = -1;                  // last melody note we sent, so we can end it

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MelodyRipperProcessor)
};
