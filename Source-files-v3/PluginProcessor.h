#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <vector>

struct Note
{
    int pitch = 60;
    double start = 0.0;     // in beats from the start of the clip
    double length = 0.25;   // in beats
    int velocity = 100;
};

struct ChordSlot
{
    int root = 0;           // 0-11
    int type = 0;           // index into the chord type table, -1 = unnamed
    int mask = 0;           // pitch classes (bit 0 = C)
};

struct ClipSnapshot
{
    std::vector<Note> melody;          // editable melody notes
    std::vector<Note> chords;          // chord notes (shown as ghost notes)
    std::vector<ChordSlot> slots;      // the progression (for the chord cards)
    std::vector<ChordSlot> activeSlots;// chords the clip is currently built on
    int bars = 4;
    int activeBarsPerChord = 1;
};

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

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- Used by the editor (message thread) ----
    juce::String getChordText() const;
    void getSnapshot (ClipSnapshot&) const;
    void setMelody (const std::vector<Note>&);
    void setChord (int slot, int root, int type);
    void regenerateIfNeeded();
    void applyGenrePreset (int genreIndex);
    juce::File writeMidiFile (bool chords, const juce::File& folder);
    int getVersion() const { return version.load(); }
    int getScalePitchClassMask() const;

    static juce::String chordName (int root, int type);
    static juce::StringArray getChordTypeLongNames();
    static juce::StringArray getNoteNames();
    static juce::String getGenreTempoText (int genreIndex);

    std::atomic<bool> previewOn { false };
    std::atomic<bool> running { false };
    std::atomic<double> loopPosBeats { 0.0 };

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    void detectChord();
    int effectiveBarsPerChord() const;
    void regenerateProgressionLocked();
    void regenerateMelodyLocked();
    void rebuildChordNotesLocked();
    void setParamValue (const char* id, float value);
    std::array<int, 6> currentProgSig() const;
    std::array<int, 8> currentMelSig() const;

    // ---- chord input (audio thread) ----
    std::array<bool, 128> heldNotes {};
    int heldCount = 0;
    int heldMask = 0;
    int bassPc = 0;
    std::atomic<int> chordRoot { -1 };
    std::atomic<int> chordType { -1 };
    std::atomic<int> heldCountShown { 0 };

    // ---- clip data, guarded by clipLock ----
    mutable juce::SpinLock clipLock;
    std::array<Note, 512> melody {};
    int melodyCount = 0;
    std::array<Note, 128> chordNotes {};
    int chordNoteCount = 0;
    std::array<ChordSlot, 8> slots {};
    int slotCount = 4;
    ChordSlot liveSlot;
    bool liveValid = false;
    int clipBars = 4;
    std::array<int, 6> lastProgSig {};
    std::array<int, 8> lastMelSig {};
    std::atomic<int> version { 0 };

    // ---- parameters ----
    std::atomic<float>* genreP = nullptr;
    std::atomic<float>* sourceP = nullptr;
    std::atomic<float>* outputP = nullptr;
    std::atomic<float>* keyP = nullptr;
    std::atomic<float>* scaleP = nullptr;
    std::atomic<float>* densityP = nullptr;
    std::atomic<float>* leapP = nullptr;
    std::atomic<float>* gateP = nullptr;
    std::atomic<float>* swingP = nullptr;
    std::atomic<float>* lowOctP = nullptr;
    std::atomic<float>* rangeP = nullptr;
    std::atomic<float>* seedP = nullptr;
    std::atomic<float>* chordsP = nullptr;
    std::atomic<float>* barsP = nullptr;
    std::atomic<float>* progSeedP = nullptr;

    // ---- playback ----
    struct ActiveNote { bool used = false; int pitch = 0; double offPpq = 0.0; };
    std::array<ActiveNote, 64> active {};
    double sampleRate = 44100.0;
    double freeRunPpq = 0.0;
    bool prevPreview = false;
    std::atomic<double> hostBpm { 120.0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MelodyRipperProcessor)
};
