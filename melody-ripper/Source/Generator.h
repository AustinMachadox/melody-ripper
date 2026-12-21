#pragma once
#include "Theory.h"
#include <array>

struct Note
{
    int pitch = 60;
    double start = 0.0;     // beats from the start of the loop
    double length = 0.25;   // beats
    int velocity = 100;
};

struct ClipChord { int semi = 0, root = 0, type = 0, mask = 0; double start = 0, beats = 4;
    bool hand = false;                              // the notes below were placed by hand, so leave them alone
    int numNotes = 0; std::array<int, 8> notes {};  // the voicing, low to high, without the bass
};

constexpr int maxSlots = 16, maxMelody = 512, maxChordNotes = 1536, maxBassNotes = 1024;
constexpr double maxBeats = 64.0;

// A finished loop. Plain data, so the audio thread can copy it without allocating.
struct Clip
{
    std::array<Note, maxMelody> melody {};
    std::array<Note, maxChordNotes> chords {};
    std::array<ClipChord, maxSlots> prog {};
    std::array<Note, maxBassNotes> bass {};
    int numMelody = 0, numChords = 0, numProg = 0, numBass = 0;

    double beats = 16.0;
};

struct GenSettings
{
    int genre = 0, key = 0, scaleMask = 0xab5;      // mask is relative to the key
    float density = .6f, leap = .25f, gate = .8f, swing = 0, repeat = .7f, human = .2f;
    int lowOct = 5, range = 2, seed = 1;
    int chordStyle = 0;
    int strum = 0, chordHuman = 0;                  // 0 to 100: how far the notes of a chord are spread in time, and how loose the timing and loudness are
    int voicing = 0;                                // 0 smooth, close voicings; 1 shapes a guitarist can really play
    int instrument = 0;                             // 0 anything, then Piano, Guitar, Synth lead, Pluck, Bells, Bass, Strings, Flute
    int rate = 1;                                   // 1/4, 1/8, 1/8 triplet, 1/16
    bool bass = true;
    bool bassLine = false;                          // a moving line in place of a held root
    int bassFeel = 0, chordSeed = 1, bassVariant = 0, bassOct = 0;                // feel 0 = whatever the genre calls for
    int mood = 0;                                   // the melody mood, which shapes the tune itself and not only how busy it is
    bool spicy = false;                             // one spin in four: a looser, more surprising idea
    int flair = 0;                                  // little runs and flourishes: 0 off, 1 as the genre likes, 2 some, 3 lots
    bool noFlair = false;                           // used while choosing the best of several tunes
    int endings = 0;                                // 0 off, 1 sometimes, 2 often: the end of a phrase gets its own little fill
};

struct Genre
{
    const char* name;
    const char* tempo;
    int scale, density, leap, gate, swing, repeat, human, lowOct, range;
    int stay;                       // % chance of repeating a pitch
    int tags;                       // progression collections
    int richness, chordStyle;
    float triplet;                  // chance of a triplet run
    bool swing8;                    // swing the eighths, not the sixteenths
    std::array<float, 16> rhythm;   // pull towards a note on each sixteenth
};

const std::vector<Genre>& genres();
const juce::StringArray& chordStyles();

// Both are allocation-free and deterministic: same settings in, same notes out.
void generateMelody (const GenSettings&, Clip&);
// A second voice that follows the melody through the scale: mode 1 a third above, 2 a sixth below, 3 an octave above. The scale mask is relative to the key
std::vector<Note> harmonyFor (const Clip&, int mode, int scaleMask, int key);
void addHarmony (const Clip&, int mode, int scaleMask, int key, std::vector<Note>& out);        // adds to the end, without making a new list
void voiceChords (const GenSettings&, Clip&);
void writeBass (const GenSettings&, Clip&);
const juce::StringArray& bassFeels();
int genreBassSound (int genre);

// How the music feels, from -1 (dark) to +1 (bright). With a beat, the chord sounding then counts for more.
float moodOf (const Clip&, int scaleMask, int key, bool withMelody, double beat = -1.0);

// Melody moods: each nudges the same knobs the player already has
const std::vector<juce::String>& moodNames();
void applyMood (GenSettings& s, int mood);
