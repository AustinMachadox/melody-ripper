#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <vector>

struct Note
{
    int pitch = 60;
    double start = 0.0;     // beats from the start of the clip
    double length = 0.25;   // beats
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
    std::vector<Note> melody;
    std::vector<Note> chords;
    std::vector<ChordSlot> slots;        // the progression (chord cards)
    std::vector<ChordSlot> activeSlots;  // chords the clip is built on right now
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
    static juce::StringArray getInstrumentNames();

    // ---- scales (the Scales browser) and Songbook (progressions browser)
    int scaleRel() const;                 // scale as a bit mask relative to the tonic (bit 0 = tonic)
    bool scaleIsMinor() const;
    static int getScaleCount();
    static juce::String getScaleName (int i);
    static int getScaleCategoryMask (int i);
    static int getScaleIntervals (int i);          // relative bit mask
    static juce::StringArray getScaleCategories();
    static int getCustomScaleIndex();
    struct BookInfo { juce::String name, sub; int cats = 0; bool minor = false; std::vector<std::pair<int, int>> chords; };
    static int getBookCount();
    static BookInfo getBookInfo (int i);
    static juce::StringArray getBookCategories();
    void loadBookProgression (int index);
    int totalBarsSetting() const;
    static juce::StringArray getSoundNames();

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

    // ---- used by the editor (message thread) ----
    juce::String getChordText() const;
    void getSnapshot (ClipSnapshot&) const;
    void setMelody (const std::vector<Note>&);
    void setChordNotes (const std::vector<Note>&);
    void setChord (int slot, int root, int type);
    void regenerateIfNeeded();
    void applyGenrePreset (int genreIndex);
    void resetPicks (bool progression, bool melody);
    void setPick (bool melody, int value);
    void regenerateBar (int bar);        // new variation for one bar only
    void resetBarSalts();                // forget per-bar variations (used by the main Generate button)
    juce::File writeMidiFile (bool chords, const juce::File& folder);
    int getVersion() const { return version.load(); }
    int getScalePitchClassMask() const;

    juce::StringArray getProgressionChoices() const;   // names for the "pick" list (without Auto)
    juce::StringArray getMelodyChoices() const;        // names for the melody list (without Random)

    static juce::String chordName (int root, int type);
    static juce::StringArray getChordTypeLongNames();
    static juce::StringArray getNoteNames();
    static juce::String getGenreTempoText (int genreIndex);
    static bool isMinorScaleIndex (int scaleIndex);

    std::atomic<bool> previewOn { false };
    std::atomic<bool> running { false };
    std::atomic<double> loopPosBeats { 0.0 };

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    void detectChord();
    int effectiveBarsPerChord() const;
    int activeBarsPerChord() const;
    void regenerateProgressionLocked();
    void regenerateMelodyLocked (bool rebuildChords);
    void rebuildChordNotesLocked();
    void rebuildChordNotesForSlotLocked (int slot);
    void updateSlotsFromChordNotesLocked();
    void generateRandomMelodyLocked (const std::array<ChordSlot, 8>& chords, int bpc);
    void generateTemplateMelodyLocked (const std::array<ChordSlot, 8>& chords, int bpc, int templateIndex);
    void setParamValue (const char* id, float value);
    bool syncSongParams();
    std::array<int, 8> currentProgSig() const;
    std::array<int, 3> currentLayoutSig() const;
    std::array<int, 11> currentMelSig() const;
    std::array<int, 3> currentChordSig() const;
    void addVoicedChordLocked (const ChordSlot& cs, double t0, double len, int salt);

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
    std::array<Note, 1024> melody {};
    int melodyCount = 0;
    std::array<Note, 512> chordNotes {};
    int chordNoteCount = 0;
    std::array<ChordSlot, 8> slots {};
    int slotCount = 4;
    ChordSlot liveSlot;
    bool liveValid = false;
    int clipBars = 4;
    std::array<int, 8> lastProgSig {};
    std::array<int, 3> lastLayoutSig {};
    std::array<int, 11> lastMelSig {};
    std::array<int, 32> barSalt {};
    int genN = 1;                      // number of distinct chords the melody generators cycle through
    bool bookActive = false;
    std::vector<std::pair<int, int>> bookChords;   // (semitones from tonic, chord type) from the Songbook
    std::array<int, 3> lastChordSig {};
    bool prevHostPlaying = false;
    std::atomic<int> version { 0 };

    // ---- parameters ----
    std::atomic<float>* genreP = nullptr;
    std::atomic<float>* complexP = nullptr;
    std::atomic<float>* lengthP = nullptr;
    std::atomic<float>* scaleMaskP = nullptr;
    std::atomic<float>* spaceP = nullptr;
    std::atomic<float>* instrumentP = nullptr;
    std::atomic<float>* soundP = nullptr;
    std::atomic<float>* volumeP = nullptr;
    std::atomic<float>* timingP = nullptr;
    std::atomic<float>* strumP = nullptr;
    std::atomic<float>* strumDirP = nullptr;
    std::atomic<float>* strumHumP = nullptr;
    std::atomic<float>* sourceP = nullptr;
    std::atomic<float>* outputP = nullptr;
    std::atomic<float>* keyP = nullptr;
    std::atomic<float>* scaleP = nullptr;
    std::atomic<float>* eraP = nullptr;
    std::atomic<float>* levelP = nullptr;
    std::atomic<float>* pickP = nullptr;
    std::atomic<float>* mlibP = nullptr;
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
    struct ActiveNote { bool used = false; bool chord = false; int pitch = 0; double offPpq = 0.0; };

    // ---- built-in sounds (so the plugin can be heard on its own) ----
    struct SynthEv { int offset = 0; bool on = false; int pitch = 0; int vel = 0; bool chord = false; };
    struct SynthVoice
    {
        bool used = false, released = false, chord = false;
        int pitch = 0, sound = 0, ksLen = 0, ksPos = 0, age = 0;
        float pan = 0.0f, y1 = 0.0f, y2 = 0.0f, tone = 0.0f;
        std::array<float, 10> pp {};
        float vel = 0.0f, atk = 0.0f, dec = 1.0f, rel = 1.0f, relG = 1.0f, ph = 0.0f, ph2 = 0.0f, ph3 = 0.0f, lp = 0.0f, vib = 0.0f;
        double freq = 440.0;
        juce::uint32 order = 0;
        std::array<float, 2048> ks {};
    };
    void processBlockInner (juce::AudioBuffer<float>&, juce::MidiBuffer&);
    void renderSynth (juce::AudioBuffer<float>&);
    int soundFor (bool chord) const;
    std::array<SynthEv, 512> synthEv {};
    int synthEvCount = 0;
    std::array<SynthVoice, 24> voices {};
    juce::uint32 voiceCounter = 0;
    juce::Random noiseRng;
    juce::Reverb reverb;
    bool reverbWasOn = false;
    std::array<ActiveNote, 64> active {};
    double sampleRate = 44100.0;
    double freeRunPpq = 0.0;
    bool prevPreview = false;
    std::atomic<double> hostBpm { 120.0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MelodyRipperProcessor)
};
