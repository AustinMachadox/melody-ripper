#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Generator.h"
#include "PreviewSynth.h"
#include <atomic>
#include <thread>
#include <vector>

struct Slot { int semi = 0; int type = 0; double beats = 4.0; bool locked = false;
    std::vector<int> voicing;          // notes placed by hand, measured from the key. Empty: voiced automatically
    std::vector<Note> chordHand, bassHand;      // notes timed by hand: pitch from the key, start from the chord. They replace the pattern here
    bool bassByHand = false;           // true even when every bass note has been taken out
    bool edited() const { return ! voicing.empty() || ! chordHand.empty() || bassByHand; }
};

// What the editor draws.
struct View
{
    Clip clip;
    std::vector<Slot> slots;
    juce::String progName, progNote;
    bool minorKey = false, keepMelody = false, melodyHeld = false, live = false;
    int key = 0, scaleMask = 0;        // relative to the key
};

constexpr int numFx = 15;
struct FxDef { const char* id; const char* name; int def; };
const std::array<FxDef, numFx>& fxDefs();

class MelodyRipperProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    MelodyRipperProcessor();
    ~MelodyRipperProcessor() override { stopTimer(); if (loader.joinable()) loader.join(); }
    void waitForPiano() { if (loader.joinable()) loader.join(); }

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 1.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- everything below is for the message thread ----
    void getView (View&) const;
    std::atomic<int> focusPart { 0 };                             // a view choice, not a saved one: show only this part's lane, the others keep playing
    int shownParts() const { const int f = focusPart.load(); return f != 0 && (parts() & f) != 0 ? f : parts(); }
    std::vector<Note> hmBuf;                                       // the melody with its second voice, for the audio thread
    std::vector<Note> melodyWithHarmony (const Clip&) const;       // the melody and, if it is on, its second voice
    int  getVersion() const { return version.load(); }
    void regenerateIfNeeded();

    void spin();                                    // rolls whatever is switched on
    void clearMelody();
    // The three parts. Any mix of them can be switched on; what is on is what you hear, spin and rip.
    enum Parts { Chords = 1, Melody = 2, Bass = 4, All = 7 };
    int  parts() const { return param ("parts"); }
    bool hears (int part) const { return (parts() & part) != 0; }
    bool spinsChords() const { return parts() != Melody; }
    bool hearsMelody() const { return hears (Melody); }
    void newMelody();
    void newChords (bool melodyToo = true);          // false: the melody stays exactly as it is
    void newBass();                     // a different bass line over the same chords
    bool muted (int part) const { return muteP[(size_t) part] != nullptr && muteP[(size_t) part]->load() > 0.5f; }
    int mutedMask() const { return (muted (0) ? Chords : 0) | (muted (1) ? Melody : 0) | (muted (2) ? Bass : 0); }
    void spinPart (int part);           // Parts::Chords, Melody or Bass on its own
    void loadProgression (int libraryIndex, bool append);
    void setGenre (int);
    void setKey (int);
    void setScale (int index);
    void setCustomScale (int maskRelativeToKey);
    void setSlotChord (int slot, int semi, int type, bool undoable = true);
    void setVoicing (int slot, std::vector<int> pitches);   // hand edit: locks the chord so Spin leaves it alone
    void setHand (int slot, bool bass, std::vector<Note>);  // the same for single notes: real pitches, starts counted from the chord
    void resetVoicing (int slot);
    void choose (const char* param, int value);             // a way of playing: it replaces hand timing in that part
    int  level (int part) const { return param (part == 0 ? "chordvol" : part == 1 ? "melvol" : "bassvol"); }        // 0 chords, 1 melody, 2 bass
    void auditionSlot (int slot);
    void setSlotBeats (int slot, double beats);
    void addSlot();
    void removeSlot (int slot);
    void toggleLock (int slot);
    void setKeepMelody (bool);
    void respinPartBars (int part, int firstBar, int lastBar);       // chords or bass: new notes for just these bars
    bool melodyIsSaved() const;                      // is the melody you are hearing in the saved list
    void toggleSavedMelody();
    void loadSavedMelody (int i);
    void clearSavedMelodies();
    int numSavedMelodies() const { return favs.size(); }
    juce::String savedMelodyName (int i) const;
    juce::StringArray favs, favMeta;                 // the saved melodies, and the genre and key each was made in
    void varyMelody();                              // change a few notes of the melody and keep the tune
    void respinBars (int firstBar, int lastBar);   // new notes for just these bars of the melody; the rest stays
    void setMelody (const std::vector<Note>&);      // hand edit: turns Keep on
    std::vector<theory::ProgChord> alternatives (int slot) const;   // [0] is the chord itself

    void pushUndo();
    void undo();
    void redo();
    bool canUndo() const { return ! undoStack.empty(); }
    bool canRedo() const { return ! redoStack.empty(); }

    void auditionNote (int pitch, int part = Melody);
    void auditionChord (int semi, int type);

    juce::File writeMidiFile (int parts, const juce::File& folder);
    juce::File writeAudioFile (int parts, const juce::File& folder);      // one loop of the built-in sounds as a WAV that loops cleanly

    int  param (const char* id) const;
    void setParam (const char* id, float value);
    int  effectiveType (int semi, int type) const;

    std::atomic<bool> previewOn { false };
    std::atomic<bool> running { false };
    std::atomic<double> loopPosBeats { 0.0 };
    std::atomic<double> hostBpm { 120.0 };
    std::atomic<bool> hostPlaying { false };
    std::atomic<int> editorWidth { 0 };

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void timerCallback() override { regenerateIfNeeded(); }

    struct Model
    {
        std::vector<Slot> slots;
        juce::String name, note;
        bool minorKey = false, keep = false, userLock = false;   // keep = the tune is protected from a spin; userLock = the padlock was clicked
        std::vector<Note> melody;                   // filled in only for undo and saving
    };
    struct Memento { std::vector<std::pair<juce::String, float>> params; Model model; };

    int scaleMaskNow() const;
    std::array<int, 24> partSig() const;             // safe on the audio thread
    int keyShift() const { const int k = param ("key"); return k > 6 ? k - 12 : k; }
    bool scaleIsMinor() const { return theory::isMinorMask (scaleMaskNow()); }
    GenSettings settings() const;
    std::array<int, 5> progSig() const;
    std::array<int, 24> melSig() const;
    void syncSigs() { lastProg = progSig(); lastMel = melSig(); lastKey = param ("key"); }
    void pickProgression();
    void fillByFlow (std::vector<Slot>&, juce::Random&, bool minorKey, bool onlyUnlocked) const;
    void fitSlots();
    void rebuild (bool melodyToo);
    void applyHands (const GenSettings&);
    void publish();
    Memento capture() const;
    void restore (const Memento&);

    mutable juce::CriticalSection modelLock;        // never touched by the audio thread
    Model model;
    Clip clip;
    std::array<int, 5> lastProg {};
    std::array<int, 24> lastMel {};
    int lastKey = 0;
    std::vector<Memento> undoStack, redoStack;
    std::atomic<int> version { 0 };

    // ---- hand-over to the audio thread. It only ever try-locks and keeps playing its own copy.
    mutable juce::SpinLock handover;
    Clip shared, liveShared;
    std::atomic<int> sharedVersion { 0 };

    // ---- audio thread only ----
    Clip playing, liveClip;
    int playingVersion = -1;
    std::array<int, 24> liveSig {};
    bool livePublishPending = false;
    std::array<bool, 128> held {};
    int heldCount = 0;
    struct Active { bool used = false; int pitch = 0, ch = 1; double offPpq = 0; int samples = -1; double onPpq = -1e9; };
    std::array<Active, 128> active {};
    double sampleRate = 44100.0, freePpq = 0.0, expectedPpq = -1.0;
    bool prevPreview = false, prevLive = false;
    PreviewSynth synth;
    juce::MidiBuffer synthMidi;                     // same notes, but the melody on channel 2
    std::shared_ptr<const Piano> piano;
    std::thread loader;

    struct Audition { int pitch, vel; float seconds; int ch; };
    juce::AbstractFifo auditionFifo { 64 };
    std::array<Audition, 64> auditions {};
    void queueAudition (int pitch, int vel, float seconds, int ch);

    void buildLiveClip();

    std::vector<std::pair<const char*, std::atomic<float>*>> raw;
    std::atomic<float> *genreP {}, *sourceP {}, *partsP {}, *soundP {}, *melSoundP {}, *bassSoundP {}, *bassFeelP {}, *progSeedP {}, *volP {}, *toneP {}, *bloomP {}, *spaceP {}, *instrumentP {}, *voicingP {}, *bassSeedP {}, *strumP {}, *chumanP {}, *driveP {}, *moodP {}, *trebleP {}, *bassOctP {};
    std::array<std::array<std::atomic<float>*, numFx>, 3> fxP {};
    float velScale (int part) const;
    std::array<std::atomic<float>*, 3> levelP {};
    std::array<std::atomic<float>*, 3> muteP {};      // a part can be silenced here without leaving the mix
    std::array<std::atomic<float>*, 15> genP {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MelodyRipperProcessor)
};
