#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>
#include <cmath>

namespace
{
    // =================================================================== chords
    enum ChordTypeId
    {
        T_MAJ = 0, T_MIN, T_DIM, T_AUG, T_SUS2, T_SUS4, T_7, T_MAJ7, T_M7, T_6, T_M6, T_ADD9, T_MADD9,
        T_9, T_MAJ9, T_M9, T_M11, T_13, T_MAJ13, T_7SUS4, T_M7B5, T_DIM7, T_7S9, T_7B9, T_7S5,
        T_MAJ7S11, T_69, T_MMAJ7, NUM_CHORD_TYPES
    };
    constexpr int numChordTypes = (int) NUM_CHORD_TYPES;

    struct ChordType { const char* name; const char* longName; std::vector<int> iv; int mask; };

    int pcMaskOf (const std::vector<int>& iv)
    {
        int m = 0;
        for (int i : iv) m |= (1 << (i % 12));
        return m;
    }

    const std::vector<ChordType>& chordTypes()
    {
        static const std::vector<ChordType> t = []
        {
            std::vector<ChordType> v = {
                { "",        "major",      { 0, 4, 7 }, 0 },
                { "m",       "minor",      { 0, 3, 7 }, 0 },
                { "dim",     "dim",        { 0, 3, 6 }, 0 },
                { "aug",     "aug",        { 0, 4, 8 }, 0 },
                { "sus2",    "sus2",       { 0, 2, 7 }, 0 },
                { "sus4",    "sus4",       { 0, 5, 7 }, 0 },
                { "7",       "7",          { 0, 4, 7, 10 }, 0 },
                { "maj7",    "maj7",       { 0, 4, 7, 11 }, 0 },
                { "m7",      "min7",       { 0, 3, 7, 10 }, 0 },
                { "6",       "6",          { 0, 4, 7, 9 }, 0 },
                { "m6",      "min6",       { 0, 3, 7, 9 }, 0 },
                { "add9",    "add9",       { 0, 4, 7, 14 }, 0 },
                { "m(add9)", "min add9",   { 0, 3, 7, 14 }, 0 },
                { "9",       "9",          { 0, 4, 7, 10, 14 }, 0 },
                { "maj9",    "maj9",       { 0, 4, 7, 11, 14 }, 0 },
                { "m9",      "min9",       { 0, 3, 7, 10, 14 }, 0 },
                { "m11",     "min11",      { 0, 3, 7, 10, 14, 17 }, 0 },
                { "13",      "13",         { 0, 4, 7, 10, 14, 21 }, 0 },
                { "maj13",   "maj13",      { 0, 4, 7, 11, 14, 21 }, 0 },
                { "7sus4",   "7sus4",      { 0, 5, 7, 10 }, 0 },
                { "m7b5",    "min7b5",     { 0, 3, 6, 10 }, 0 },
                { "dim7",    "dim7",       { 0, 3, 6, 9 }, 0 },
                { "7#9",     "7#9",        { 0, 4, 7, 10, 15 }, 0 },
                { "7b9",     "7b9",        { 0, 4, 7, 10, 13 }, 0 },
                { "7#5",     "7#5",        { 0, 4, 8, 10 }, 0 },
                { "maj7#11", "maj7#11",    { 0, 4, 7, 11, 18 }, 0 },
                { "6/9",     "6/9",        { 0, 4, 7, 9, 14 }, 0 },
                { "mMaj7",   "min maj7",   { 0, 3, 7, 11 }, 0 },
            };
            for (auto& c : v) c.mask = pcMaskOf (c.iv);
            return v;
        }();
        return t;
    }

    int rotateMask (int mask, int by)
    {
        int out = 0;
        for (int i = 0; i < 12; ++i)
            if ((mask >> i) & 1) out |= (1 << ((i + by) % 12));
        return out;
    }

    int maskFor (int root, int type)
    {
        if (type < 0 || type >= numChordTypes) return 1 << (root % 12);
        return rotateMask (chordTypes()[(size_t) type].mask, root);
    }

    // Finds the chord type for a set of pitch classes. The bass note is tried first as the root.
    bool findChord (int mask, int bass, int& rootOut, int& typeOut)
    {
        if (mask == 0) return false;
        std::array<int, 12> candidates {};
        int n = 0;
        if (bass >= 0 && ((mask >> bass) & 1)) candidates[(size_t) n++] = bass;
        for (int r = 0; r < 12; ++r)
            if (((mask >> r) & 1) && r != bass) candidates[(size_t) n++] = r;

        const auto& types = chordTypes();
        for (int c = 0; c < n; ++c)
        {
            const int r = candidates[(size_t) c];
            int rel = 0;
            for (int i = 0; i < 12; ++i)
                if ((mask >> ((r + i) % 12)) & 1) rel |= (1 << i);
            for (size_t t = 0; t < types.size(); ++t)
                if (types[t].mask == rel) { rootOut = r; typeOut = (int) t; return true; }
        }
        return false;
    }

    const char* noteNamesArr[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

    // ================================================================== scales
    int maskOf (std::initializer_list<int> intervals)
    {
        int m = 0;
        for (int i : intervals) m |= (1 << i);
        return m;
    }

    struct ScaleDef { const char* name; int cats; int mask; };
    // categories: 0 Essentials, 1 Modes, 2 Minor colours, 3 Pentatonic and blues, 4 Jazz, 5 Around the world,
    //             6 Symmetric and strange, 7 Indian melakarta.   (the first 8 keep the old order on purpose)
    constexpr int C_ESS = 1, C_MOD = 2, C_MIN = 4, C_PEN = 8, C_JAZ = 16, C_WLD = 32, C_SYM = 64, C_IND = 128;
    const std::vector<ScaleDef>& scaleCatalog()
    {
        static const std::vector<ScaleDef> t = {
            { "Major",                 C_ESS,                    maskOf ({ 0, 2, 4, 5, 7, 9, 11 }) },
            { "Minor",                 C_ESS | C_MIN,            maskOf ({ 0, 2, 3, 5, 7, 8, 10 }) },
            { "Dorian",                C_ESS | C_MOD | C_MIN,    maskOf ({ 0, 2, 3, 5, 7, 9, 10 }) },
            { "Mixolydian",            C_ESS | C_MOD,            maskOf ({ 0, 2, 4, 5, 7, 9, 10 }) },
            { "Major pentatonic",      C_ESS | C_PEN,            maskOf ({ 0, 2, 4, 7, 9 }) },
            { "Minor pentatonic",      C_ESS | C_PEN | C_MIN,    maskOf ({ 0, 3, 5, 7, 10 }) },
            { "Harmonic minor",        C_ESS | C_MIN,            maskOf ({ 0, 2, 3, 5, 7, 8, 11 }) },
            { "Blues",                 C_ESS | C_PEN,            maskOf ({ 0, 3, 5, 6, 7, 10 }) },
            { "Phrygian",              C_ESS | C_MOD | C_MIN,    maskOf ({ 0, 1, 3, 5, 7, 8, 10 }) },
            { "Lydian",                C_ESS | C_MOD,            maskOf ({ 0, 2, 4, 6, 7, 9, 11 }) },
            { "Locrian",               C_MOD,                    maskOf ({ 0, 1, 3, 5, 6, 8, 10 }) },
            { "Melodic minor",         C_ESS | C_MIN | C_JAZ,    maskOf ({ 0, 2, 3, 5, 7, 9, 11 }) },
            { "Phrygian natural 6",    C_MOD | C_MIN,            maskOf ({ 0, 1, 3, 5, 7, 9, 10 }) },
            { "Lydian augmented",      C_MOD,                    maskOf ({ 0, 2, 4, 6, 8, 9, 11 }) },
            { "Lydian dominant",       C_MOD | C_JAZ,            maskOf ({ 0, 2, 4, 6, 7, 9, 10 }) },
            { "Mixolydian flat 6",     C_MOD,                    maskOf ({ 0, 2, 4, 5, 7, 8, 10 }) },
            { "Locrian natural 2",     C_MOD | C_JAZ,            maskOf ({ 0, 2, 3, 5, 6, 8, 10 }) },
            { "Altered",               C_MOD | C_JAZ,            maskOf ({ 0, 1, 3, 4, 6, 8, 10 }) },
            { "Phrygian dominant",     C_MOD | C_WLD,            maskOf ({ 0, 1, 4, 5, 7, 8, 10 }) },
            { "Harmonic major",        C_MOD,                    maskOf ({ 0, 2, 4, 5, 7, 8, 11 }) },
            { "Double harmonic",       C_WLD,                    maskOf ({ 0, 1, 4, 5, 7, 8, 11 }) },
            { "Hungarian minor",       C_MIN | C_WLD,            maskOf ({ 0, 2, 3, 6, 7, 8, 11 }) },
            { "Neapolitan minor",      C_MIN,                    maskOf ({ 0, 1, 3, 5, 7, 8, 11 }) },
            { "Neapolitan major",      C_MIN,                    maskOf ({ 0, 1, 3, 5, 7, 9, 11 }) },
            { "Major blues",           C_PEN,                    maskOf ({ 0, 2, 3, 4, 7, 9 }) },
            { "Egyptian",              C_PEN | C_WLD,            maskOf ({ 0, 2, 5, 7, 10 }) },
            { "Minor six pentatonic",  C_PEN,                    maskOf ({ 0, 3, 5, 7, 9 }) },
            { "Dominant pentatonic",   C_PEN,                    maskOf ({ 0, 2, 4, 7, 10 }) },
            { "Hirajoshi",             C_WLD | C_PEN,            maskOf ({ 0, 2, 3, 7, 8 }) },
            { "In Sen",                C_WLD,                    maskOf ({ 0, 1, 5, 7, 10 }) },
            { "Iwato",                 C_WLD,                    maskOf ({ 0, 1, 5, 6, 10 }) },
            { "Yo",                    C_WLD,                    maskOf ({ 0, 2, 5, 7, 9 }) },
            { "Kumoi",                 C_WLD,                    maskOf ({ 0, 2, 3, 7, 9 }) },
            { "Miyako-bushi",          C_WLD,                    maskOf ({ 0, 1, 5, 7, 8 }) },
            { "Pelog",                 C_WLD,                    maskOf ({ 0, 1, 3, 7, 8 }) },
            { "Chinese",               C_WLD,                    maskOf ({ 0, 4, 6, 7, 11 }) },
            { "Persian",               C_WLD,                    maskOf ({ 0, 1, 4, 5, 6, 8, 11 }) },
            { "Hungarian gypsy",       C_WLD,                    maskOf ({ 0, 2, 3, 6, 7, 8, 10 }) },
            { "Romanian minor",        C_WLD | C_MIN,            maskOf ({ 0, 2, 3, 6, 7, 9, 10 }) },
            { "Bebop dominant",        C_JAZ,                    maskOf ({ 0, 2, 4, 5, 7, 9, 10, 11 }) },
            { "Bebop major",           C_JAZ,                    maskOf ({ 0, 2, 4, 5, 7, 8, 9, 11 }) },
            { "Bebop dorian",          C_JAZ,                    maskOf ({ 0, 2, 3, 4, 5, 7, 9, 10 }) },
            { "Half-whole diminished", C_JAZ | C_SYM,            maskOf ({ 0, 1, 3, 4, 6, 7, 9, 10 }) },
            { "Whole-half diminished", C_JAZ | C_SYM,            maskOf ({ 0, 2, 3, 5, 6, 8, 9, 11 }) },
            { "Whole tone",            C_SYM,                    maskOf ({ 0, 2, 4, 6, 8, 10 }) },
            { "Augmented",             C_SYM,                    maskOf ({ 0, 3, 4, 7, 8, 11 }) },
            { "Prometheus",            C_SYM,                    maskOf ({ 0, 2, 4, 6, 9, 10 }) },
            { "Tritone",               C_SYM,                    maskOf ({ 0, 1, 4, 6, 7, 10 }) },
            { "Leading whole tone",    C_SYM,                    maskOf ({ 0, 2, 4, 6, 8, 10, 11 }) },
            { "Enigmatic",             C_SYM,                    maskOf ({ 0, 1, 4, 6, 8, 10, 11 }) },
            { "Messiaen mode 3",       C_SYM,                    maskOf ({ 0, 2, 3, 4, 6, 7, 8, 10, 11 }) },
            { "Messiaen mode 4",       C_SYM,                    maskOf ({ 0, 1, 2, 5, 6, 7, 8, 11 }) },
            { "Chromatic",             C_SYM,                    maskOf ({ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 }) },
            { "Todi",                  C_IND,                    maskOf ({ 0, 1, 3, 6, 7, 8, 11 }) },
            { "Marva",                 C_IND,                    maskOf ({ 0, 1, 4, 6, 7, 9, 11 }) },
            { "Purvi",                 C_IND,                    maskOf ({ 0, 1, 4, 6, 7, 8, 11 }) },
            { "Custom",                0,                        maskOf ({ 0, 2, 4, 5, 7, 9, 11 }) },
        };
        return t;
    }
    int scaleMask (int idx)
    {
        const auto& t = scaleCatalog();
        return t[(size_t) juce::jlimit (0, (int) t.size() - 1, idx)].mask;
    }
    bool isMinorMask (int m) { return ((m >> 3) & 1) && ! ((m >> 4) & 1); }
    bool isMinorScale (int idx) { return isMinorMask (scaleMask (idx)); }

    const char* scaleNamesArr[8] = { "Major", "Minor", "Dorian", "Mixolydian", "Pentatonic Major",
                                     "Pentatonic Minor", "Harmonic Minor", "Blues" };

    // ================================================================== genres
    struct Genre
    {
        const char* name;
        const char* tempo;
        int scale, density, leap, gate, swing, lowOct, range, repeat, group;
        std::array<float, 16> rhythm;   // chance of a note on each 16th step of a bar
    };
    constexpr int numGenres = 8;

    const std::array<Genre, numGenres>& genres()
    {
        static const std::array<Genre, numGenres> g = {{
            { "Pop",       "100-125 BPM", 0, 60, 25, 80,  0, 5, 2, 10, 0,
              {{ 1.0f,0.15f,0.5f,0.15f, 0.8f,0.15f,0.5f,0.25f, 0.9f,0.15f,0.5f,0.15f, 0.8f,0.2f,0.55f,0.3f }} },
            { "Hip Hop",   "80-95 BPM",   5, 45, 20, 60, 12, 5, 2, 25, 2,
              {{ 1.0f,0.0f,0.2f,0.35f, 0.3f,0.0f,0.5f,0.0f, 0.8f,0.0f,0.25f,0.4f, 0.3f,0.0f,0.55f,0.2f }} },
            { "Trap",      "130-170 BPM", 1, 40, 20, 45,  0, 5, 2, 30, 2,
              {{ 1.0f,0.0f,0.0f,0.3f, 0.0f,0.0f,0.5f,0.0f, 0.7f,0.0f,0.0f,0.3f, 0.0f,0.4f,0.0f,0.5f }} },
            { "R&B",       "60-90 BPM",   2, 55, 30, 95, 10, 5, 2,  8, 1,
              {{ 1.0f,0.2f,0.3f,0.5f, 0.35f,0.2f,0.55f,0.3f, 0.7f,0.25f,0.4f,0.5f, 0.3f,0.3f,0.6f,0.4f }} },
            { "Reggaeton", "90-100 BPM",  1, 55, 20, 55,  0, 5, 2, 15, 2,
              {{ 1.0f,0.0f,0.2f,0.9f, 0.0f,0.2f,0.85f,0.0f, 0.7f,0.0f,0.2f,0.9f, 0.0f,0.2f,0.85f,0.1f }} },
            { "Lo-Fi",     "70-90 BPM",   2, 40, 18, 85, 18, 5, 2, 12, 1,
              {{ 1.0f,0.0f,0.25f,0.0f, 0.4f,0.0f,0.45f,0.2f, 0.8f,0.0f,0.3f,0.0f, 0.4f,0.15f,0.5f,0.2f }} },
            { "EDM",       "120-130 BPM", 1, 65, 30, 70,  0, 5, 2, 20, 0,
              {{ 1.0f,0.0f,0.6f,0.0f, 0.9f,0.0f,0.6f,0.1f, 0.95f,0.0f,0.6f,0.0f, 0.9f,0.1f,0.6f,0.3f }} },
            { "Afrobeats", "95-110 BPM",  4, 55, 25, 60,  6, 5, 2, 12, 0,
              {{ 1.0f,0.0f,0.25f,0.8f, 0.3f,0.2f,0.75f,0.0f, 0.6f,0.0f,0.3f,0.8f, 0.3f,0.2f,0.7f,0.35f }} },
        }};
        return g;
    }

    // ============================================================= instruments
    // How each instrument is usually played: register, how busy, how jumpy, how often it repeats a note,
    // and how long the notes ring (gate) / whether it plays legato.
    struct Inst { const char* name; int lo, hi; float dens, leap, rep, gate; bool legato; };
    constexpr int numInst = 9;
    const std::array<Inst, numInst>& insts()
    {
        static const std::array<Inst, numInst> t = {{
            { "Any (random)",  0, 127, 1.0f, 1.0f, 0.00f, 1.00f, false },
            { "Piano",        36,  96, 1.0f, 1.0f, 0.00f, 1.00f, false },
            { "Guitar",       52,  79, 1.0f, 0.8f, 0.12f, 0.75f, false },
            { "Synth lead",   48,  96, 1.0f, 1.25f, 0.00f, 1.05f, false },
            { "Pluck",        55,  96, 1.25f, 1.0f, 0.08f, 0.50f, false },
            { "Bells",        60, 100, 0.55f, 0.8f, 0.10f, 1.10f, false },
            { "Bass",         28,  55, 0.8f, 0.3f, 0.25f, 0.70f, false },
            { "Strings",      48,  91, 0.45f, 0.5f, 0.00f, 1.20f, true },
            { "Flute",        60,  91, 0.85f, 0.7f, 0.00f, 0.90f, false },
        }};
        return t;
    }

    void instrumentRange (int inst, int& low, int& high)
    {
        if (inst <= 0) return;
        const Inst& I = insts()[(size_t) inst];
        const int span = juce::jmax (11, high - low);
        low = juce::jlimit (I.lo, juce::jmax (I.lo, I.hi - 11), low);
        high = juce::jmin (I.hi, low + span);
    }


    // ============================================================ Songbook
    // Progressions written relative to the tonic (semitones, chord type); they are shown and played in the chosen key.
    // Categories (bit): 0 All-time greats, 1 Hip hop and trap, 2 R&B and soul, 3 Pop, 4 Jazz, 5 Gospel, 6 Blues,
    // 7 Rock, 8 Electronic, 9 Latin and Afro, 10 Dark and cinematic, 11 Lo-fi and dreamy, 12 Classical, 13 Off the map
    struct BookCh { int semi; int type; };
    struct BookProg { const char* name; const char* sub; int cats; bool minor; std::vector<BookCh> ch; };
    constexpr int B_GR = 1, B_HH = 2, B_RB = 4, B_POP = 8, B_JZ = 16, B_GS = 32, B_BL = 64, B_RK = 128, B_EL = 256,
                  B_LA = 512, B_DK = 1024, B_LO = 2048, B_CL = 4096, B_OM = 8192;

    const std::vector<BookProg>& bookProgs()
    {
        static const std::vector<BookProg> t = {
            { "The four-chord song", "I-V-vi-IV, the pop standard", B_GR | B_POP | B_RK, false, { {0,T_MAJ}, {7,T_MAJ}, {9,T_MIN}, {5,T_MAJ} } },
            { "The four-chord song, from the minor", "vi-IV-I-V", B_GR | B_POP | B_EL, true, { {0,T_MIN}, {8,T_MAJ}, {3,T_MAJ}, {10,T_MAJ} } },
            { "Fifties doo-wop", "I-vi-IV-V, Stand By Me style", B_GR | B_POP | B_RB, false, { {0,T_MAJ}, {9,T_MIN}, {5,T_MAJ}, {7,T_MAJ} } },
            { "Rock and roll", "I-IV-V-IV", B_GR | B_RK | B_BL, false, { {0,T_MAJ}, {5,T_MAJ}, {7,T_MAJ}, {5,T_MAJ} } },
            { "Pachelbel canon", "I-V-vi-iii-IV-I-IV-V", B_GR | B_CL | B_POP, false, { {0,T_MAJ}, {7,T_MAJ}, {9,T_MIN}, {4,T_MIN}, {5,T_MAJ}, {0,T_MAJ}, {5,T_MAJ}, {7,T_MAJ} } },
            { "Epic minor", "i-VI-III-VII", B_GR | B_POP | B_EL | B_DK | B_HH, true, { {0,T_MIN}, {8,T_MAJ}, {3,T_MAJ}, {10,T_MAJ} } },
            { "Andalusian cadence", "i-VII-VI-V, flamenco and beyond", B_GR | B_LA | B_DK, true, { {0,T_MIN}, {10,T_MAJ}, {8,T_MAJ}, {7,T_MAJ} } },
            { "Rock anthem", "I-bVII-IV-I", B_GR | B_RK, false, { {0,T_MAJ}, {10,T_MAJ}, {5,T_MAJ}, {0,T_MAJ} } },
            { "Grunge power", "I-IV-bIII-bVI", B_RK | B_GR, false, { {0,T_MAJ}, {5,T_MAJ}, {3,T_MAJ}, {8,T_MAJ} } },
            { "Epic lift", "I-bVI-bVII-I", B_RK | B_DK | B_EL, false, { {0,T_MAJ}, {8,T_MAJ}, {10,T_MAJ}, {0,T_MAJ} } },
            { "Hotel-style eight", "i-V-bVII-IV-bVI-bIII-iv-V", B_GR | B_RK, true, { {0,T_MIN}, {7,T_MAJ}, {10,T_MAJ}, {5,T_MAJ}, {8,T_MAJ}, {3,T_MAJ}, {5,T_MIN}, {7,T_MAJ} } },
            { "Three chords", "I-IV-V-I, plain and strong", B_GR | B_RK | B_BL, false, { {0,T_MAJ}, {5,T_MAJ}, {7,T_MAJ}, {0,T_MAJ} } },
            { "Plagal sway", "I-IV, back and forth", B_GS | B_POP, false, { {0,T_MAJ}, {5,T_MAJ}, {0,T_MAJ}, {5,T_MAJ} } },
            { "Soul stroll", "bVII-IV-I-I", B_RB | B_RK, false, { {10,T_MAJ}, {5,T_MAJ}, {0,T_MAJ}, {0,T_MAJ} } },
            { "Classic soul", "I-iii-IV-V", B_RB | B_POP, false, { {0,T_MAJ}, {4,T_MIN}, {5,T_MAJ}, {7,T_MAJ} } },
            { "Gospel walk-up", "I-ii-iii-IV", B_GS | B_RB, false, { {0,T_MAJ}, {2,T_MIN}, {4,T_MIN}, {5,T_MAJ} } },
            { "Gospel turnaround", "vi-ii-V-I with sevenths", B_GS | B_JZ | B_RB, false, { {9,T_M7}, {2,T_M7}, {7,T_7}, {0,T_MAJ7} } },
            { "Gospel lift", "I-IV-I-V with added colour", B_GS, false, { {0,T_ADD9}, {5,T_MAJ7}, {0,T_ADD9}, {7,T_SUS4} } },
            { "Neo-soul glide", "Imaj9-IVmaj9-iii7-vi9", B_RB | B_LO, false, { {0,T_MAJ9}, {5,T_MAJ9}, {4,T_M7}, {9,T_M9} } },
            { "Slow jam", "ii9-V13-Imaj9-vi9", B_RB | B_JZ, false, { {2,T_M9}, {7,T_13}, {0,T_MAJ9}, {9,T_M9} } },
            { "Smooth R&B minor", "i9-VImaj7-III-VII", B_RB | B_HH, true, { {0,T_M9}, {8,T_MAJ7}, {3,T_MAJ}, {10,T_MAJ} } },
            { "Quiet storm", "Imaj7-iii7-vi7-IVmaj7", B_RB | B_LO, false, { {0,T_MAJ7}, {4,T_M7}, {9,T_M7}, {5,T_MAJ7} } },
            { "Jazz ii-V-I", "Dm7-G7-Cmaj7-Am7", B_JZ | B_GR, false, { {2,T_M7}, {7,T_7}, {0,T_MAJ7}, {9,T_M7} } },
            { "Rhythm turnaround", "I-vi-ii-V", B_JZ | B_GR, false, { {0,T_MAJ7}, {9,T_M7}, {2,T_M7}, {7,T_7} } },
            { "Minor ii-V-i", "iim7b5-V7b9-im7-im6", B_JZ | B_DK, true, { {2,T_M7B5}, {7,T_7B9}, {0,T_M7}, {0,T_M6} } },
            { "Falling leaves cycle", "Circle of fourths in a minor key", B_JZ | B_GR, true, { {5,T_M7}, {10,T_7}, {3,T_MAJ7}, {8,T_MAJ7}, {2,T_M7B5}, {7,T_7}, {0,T_M7} } },
            { "Backdoor", "iv7-bVII7-Imaj7", B_JZ | B_OM, false, { {5,T_M7}, {10,T_7}, {0,T_MAJ7}, {0,T_MAJ7} } },
            { "Tritone swap", "ii7-bII7-Imaj7", B_JZ | B_OM, false, { {2,T_M7}, {1,T_7}, {0,T_MAJ7}, {0,T_MAJ7} } },
            { "Bossa nova", "Imaj7-ii7-iii7-ii7", B_JZ | B_LA | B_LO, false, { {0,T_MAJ7}, {2,T_M7}, {4,T_M7}, {2,T_M7} } },
            { "Descending sevenths", "IVmaj7-iii7-ii7-Imaj7", B_LO | B_JZ, false, { {5,T_MAJ7}, {4,T_M7}, {2,T_M7}, {0,T_MAJ7} } },
            { "Circle of thirds", "iii7-vi7-ii7-V7", B_JZ | B_LO, false, { {4,T_M7}, {9,T_M7}, {2,T_M7}, {7,T_7} } },
            { "Eight-bar blues", "I7-V7-IV7-IV7-I7-V7-I7-V7", B_BL | B_GR, false, { {0,T_7}, {7,T_7}, {5,T_7}, {5,T_7}, {0,T_7}, {7,T_7}, {0,T_7}, {7,T_7} } },
            { "Blues turnaround", "I7-IV7-I7-V7", B_BL | B_RK, false, { {0,T_7}, {5,T_7}, {0,T_7}, {7,T_7} } },
            { "Minor blues", "i7-iv7-i7-V7", B_BL | B_DK, true, { {0,T_M7}, {5,T_M7}, {0,T_M7}, {7,T_7} } },
            { "Boom bap smoke", "i9-iv9-i9-V7b9", B_HH | B_LO | B_JZ, true, { {0,T_M9}, {5,T_M9}, {0,T_M9}, {7,T_7B9} } },
            { "Dark trap", "i-VI, two chords on repeat", B_HH | B_DK, true, { {0,T_MIN}, {8,T_MAJ}, {0,T_MIN}, {8,T_MAJ} } },
            { "Phrygian trap", "i-bII", B_HH | B_DK, true, { {0,T_MIN}, {1,T_MAJ}, {0,T_MIN}, {1,T_MAJ} } },
            { "Melodic trap", "i-VI-III-VII, with sevenths", B_HH | B_EL, true, { {0,T_M7}, {8,T_MAJ7}, {3,T_MAJ7}, {10,T_7} } },
            { "G-funk sevenths", "im7-ivm7-im7-V7", B_HH | B_RB, true, { {0,T_M7}, {5,T_M7}, {0,T_M7}, {7,T_7} } },
            { "Soul sample loop", "iim9-V13", B_HH | B_RB | B_LO, false, { {2,T_M9}, {7,T_13}, {2,T_M9}, {7,T_13} } },
            { "Hip hop soul", "i-bVII-bVI-bVII", B_HH | B_RB, true, { {0,T_MIN}, {10,T_MAJ}, {8,T_MAJ}, {10,T_MAJ} } },
            { "Perreo loop", "i-VI-III-VII", B_LA | B_HH, true, { {0,T_MIN}, {8,T_MAJ}, {3,T_MAJ}, {10,T_MAJ} } },
            { "Bachata", "I-vi-IV-V", B_LA | B_POP, false, { {0,T_MAJ}, {9,T_MIN}, {5,T_MAJ}, {7,T_MAJ} } },
            { "Son montuno", "I-IV-V-IV", B_LA, false, { {0,T_MAJ}, {5,T_MAJ}, {7,T_MAJ}, {5,T_MAJ} } },
            { "Highlife swing", "I-IV-V, bright and bouncy", B_LA | B_POP, false, { {0,T_MAJ}, {5,T_MAJ}, {0,T_MAJ}, {7,T_MAJ} } },
            { "Afro-pop", "vi-V-IV-V", B_LA | B_POP, true, { {0,T_MIN}, {10,T_MAJ}, {8,T_MAJ}, {10,T_MAJ} } },
            { "Soulful house", "i9-iv9, jacking along", B_EL | B_LA | B_LO, true, { {0,T_M9}, {5,T_M9}, {0,T_M9}, {10,T_9} } },
            { "Trance lift", "vi-V-IV-V", B_EL | B_POP, true, { {0,T_MIN}, {10,T_MAJ}, {8,T_MAJ}, {10,T_MAJ} } },
            { "Future bass", "IVmaj7-V-iii7-vi7", B_EL | B_POP | B_OM, false, { {5,T_MAJ7}, {7,T_MAJ}, {4,T_M7}, {9,T_M7} } },
            { "Royal road", "IVmaj7-V7-iii7-vi", B_POP | B_OM, false, { {5,T_MAJ7}, {7,T_7}, {4,T_M7}, {9,T_MIN} } },
            { "Synthwave drive", "vi-IV-I-V, neon lights", B_EL | B_POP, true, { {0,T_MIN}, {8,T_MAJ}, {3,T_MAJ}, {10,T_MAJ} } },
            { "Pop ballad", "I-iii-vi-IV", B_POP, false, { {0,T_MAJ}, {4,T_MIN}, {9,T_MIN}, {5,T_MAJ} } },
            { "Singer-songwriter", "I-V-vi-iii-IV-I-IV-V", B_POP | B_GR, false, { {0,T_MAJ}, {7,T_MAJ}, {9,T_MIN}, {4,T_MIN}, {5,T_MAJ}, {0,T_MAJ}, {5,T_MAJ}, {7,T_MAJ} } },
            { "Bright pop", "I-V-IV-V", B_POP, false, { {0,T_MAJ}, {7,T_MAJ}, {5,T_MAJ}, {7,T_MAJ} } },
            { "Pop minor turn", "i-iv-VI-V", B_POP | B_DK, true, { {0,T_MIN}, {5,T_MIN}, {8,T_MAJ}, {7,T_MAJ} } },
            { "Cinematic rise", "i-VI-VII-i", B_DK | B_EL, true, { {0,T_MIN}, {8,T_MAJ}, {10,T_MAJ}, {0,T_MIN} } },
            { "Film noir", "i-bVI-iv-V", B_DK | B_JZ, true, { {0,T_MIN}, {8,T_MAJ}, {5,T_MIN}, {7,T_MAJ} } },
            { "Spy line", "i-i(maj7)-i7-i6, a chromatic slide", B_DK | B_OM, true, { {0,T_MIN}, {0,T_MMAJ7}, {0,T_M7}, {0,T_M6} } },
            { "Tension and release", "i-bII-i-bVII", B_DK | B_OM, true, { {0,T_MIN}, {1,T_MAJ}, {0,T_MIN}, {10,T_MAJ} } },
            { "Lament", "i-bVII-bVI-V, a falling bass", B_DK | B_CL, true, { {0,T_MIN}, {10,T_MAJ}, {8,T_MAJ}, {7,T_7} } },
            { "Dreamy drift", "Imaj7-IVmaj7, slow", B_LO | B_POP, false, { {0,T_MAJ7}, {5,T_MAJ7}, {0,T_MAJ7}, {5,T_MAJ7} } },
            { "Rainy day", "vi9-IVmaj9-Imaj9-V6", B_LO, true, { {0,T_M9}, {8,T_MAJ9}, {3,T_MAJ9}, {10,T_9} } },
            { "Sleepy circle", "iii7-vi7-ii7-V7", B_LO | B_JZ, false, { {4,T_M7}, {9,T_M7}, {2,T_M7}, {7,T_7} } },
            { "Lo-fi nostalgia", "ii7-V7-iii7-vi7", B_LO | B_JZ, false, { {2,T_M7}, {7,T_7}, {4,T_M7}, {9,T_M7} } },
            { "Romanesca", "III-VII-i-V", B_CL | B_GR, true, { {3,T_MAJ}, {10,T_MAJ}, {0,T_MIN}, {7,T_MAJ} } },
            { "Falling fifths", "i-iv-VII-III-VI-ii-V-i", B_CL | B_JZ, true, { {0,T_MIN}, {5,T_MIN}, {10,T_MAJ}, {3,T_MAJ}, {8,T_MAJ}, {2,T_DIM}, {7,T_MAJ}, {0,T_MIN} } },
            { "Classic cadence", "I-IV-V-I", B_CL | B_GR, false, { {0,T_MAJ}, {5,T_MAJ}, {7,T_MAJ}, {0,T_MAJ} } },
            { "Amen", "IV-I, the plagal cadence", B_CL | B_GS, false, { {5,T_MAJ}, {0,T_MAJ}, {5,T_MAJ}, {0,T_MAJ} } },
            { "Float", "I-II, Lydian", B_OM | B_LO, false, { {0,T_MAJ7}, {2,T_MAJ}, {0,T_MAJ7}, {2,T_MAJ} } },
            { "Mixolydian vamp", "I-bVII", B_OM | B_RK, false, { {0,T_MAJ}, {10,T_MAJ}, {0,T_MAJ}, {10,T_MAJ} } },
            { "Chromatic mediants", "I-bIII-bVI-V", B_OM | B_DK, false, { {0,T_MAJ}, {3,T_MAJ}, {8,T_MAJ}, {7,T_MAJ} } },
            { "Parallel sevenths", "Imaj7-bIIImaj7-bVImaj7-bVIImaj7", B_OM | B_EL, false, { {0,T_MAJ7}, {3,T_MAJ7}, {8,T_MAJ7}, {10,T_MAJ7} } },
            { "Suspended sky", "Isus2-IVsus2-vi-Vsus4", B_OM | B_LO | B_POP, false, { {0,T_SUS2}, {5,T_SUS2}, {9,T_MIN}, {7,T_SUS4} } },
        };
        return t;
    }

    // ================================================================== eras
    const char* eraNamesArr[8] = { "Any era", "1950s-60s", "1970s", "1980s", "1990s", "2000s", "2010s", "2020s" };
    int eraOfYear (int year)
    {
        if (year < 1970) return 0;
        if (year < 1980) return 1;
        if (year < 1990) return 2;
        if (year < 2000) return 3;
        if (year < 2010) return 4;
        if (year < 2020) return 5;
        return 6;
    }

    // ===================================================== progression library
    enum Role { R_MAJ = 0, R_MIN = 1, R_DOM = 2, R_DIM = 3 };
    struct PC { int semi; int role; };
    struct BankProg { const char* name; int groups; std::vector<PC> ch; };   // groups: 1 pop, 2 soul, 4 dark

    const std::vector<BankProg>& bankFor (bool minor)
    {
        static const std::vector<BankProg> maj = {
            { "I - V - vi - IV",        1 | 4, {{0,R_MAJ},{7,R_DOM},{9,R_MIN},{5,R_MAJ}} },
            { "vi - IV - I - V",        1 | 4, {{9,R_MIN},{5,R_MAJ},{0,R_MAJ},{7,R_DOM}} },
            { "I - vi - IV - V",        1 | 2, {{0,R_MAJ},{9,R_MIN},{5,R_MAJ},{7,R_DOM}} },
            { "I - IV - vi - V",        1,     {{0,R_MAJ},{5,R_MAJ},{9,R_MIN},{7,R_DOM}} },
            { "I - iii - IV - V",       1 | 2, {{0,R_MAJ},{4,R_MIN},{5,R_MAJ},{7,R_DOM}} },
            { "IV - V - iii - vi",      1 | 2, {{5,R_MAJ},{7,R_DOM},{4,R_MIN},{9,R_MIN}} },
            { "IV - I - V - vi",        1 | 4, {{5,R_MAJ},{0,R_MAJ},{7,R_DOM},{9,R_MIN}} },
            { "I - bVII - IV - I",      1 | 4, {{0,R_MAJ},{10,R_DOM},{5,R_MAJ},{0,R_MAJ}} },
            { "ii - V - I - vi",        2,     {{2,R_MIN},{7,R_DOM},{0,R_MAJ},{9,R_MIN}} },
            { "I - vi - ii - V",        2,     {{0,R_MAJ},{9,R_MIN},{2,R_MIN},{7,R_DOM}} },
            { "iii - vi - ii - V",      2,     {{4,R_MIN},{9,R_MIN},{2,R_MIN},{7,R_DOM}} },
            { "ii - V - I - IV",        2,     {{2,R_MIN},{7,R_DOM},{0,R_MAJ},{5,R_MAJ}} },
            { "Canon: I V vi iii IV I IV V", 1, {{0,R_MAJ},{7,R_DOM},{9,R_MIN},{4,R_MIN},{5,R_MAJ},{0,R_MAJ},{5,R_MAJ},{7,R_DOM}} },
        };
        static const std::vector<BankProg> mnr = {
            { "i - VI - III - VII",     1 | 4, {{0,R_MIN},{8,R_MAJ},{3,R_MAJ},{10,R_DOM}} },
            { "i - VII - VI - V",       1 | 4, {{0,R_MIN},{10,R_MAJ},{8,R_MAJ},{7,R_DOM}} },
            { "i - iv - VII - III",     1 | 2, {{0,R_MIN},{5,R_MIN},{10,R_DOM},{3,R_MAJ}} },
            { "i - VI - iv - V",        1 | 4, {{0,R_MIN},{8,R_MAJ},{5,R_MIN},{7,R_DOM}} },
            { "i - VII - VI - VII",     4,     {{0,R_MIN},{10,R_MAJ},{8,R_MAJ},{10,R_MAJ}} },
            { "ii dim - V - i - VI",    2,     {{2,R_DIM},{7,R_DOM},{0,R_MIN},{8,R_MAJ}} },
            { "i - iv - i - V",         2 | 4, {{0,R_MIN},{5,R_MIN},{0,R_MIN},{7,R_DOM}} },
            { "i - VI - VII - i",       1 | 4, {{0,R_MIN},{8,R_MAJ},{10,R_MAJ},{0,R_MIN}} },
            { "VI - VII - i - i",       1 | 2 | 4, {{8,R_MAJ},{10,R_MAJ},{0,R_MIN},{0,R_MIN}} },
            { "i - v - VII - IV",       1 | 2, {{0,R_MIN},{7,R_MIN},{10,R_MAJ},{5,R_MAJ}} },
            { "i - III - VII - VI",     1 | 4, {{0,R_MIN},{3,R_MAJ},{10,R_DOM},{8,R_MAJ}} },
        };
        return minor ? mnr : maj;
    }

    int colorType (int role, int level, juce::Random& rng)
    {
        static const int majC[3][4] = { { T_MAJ, T_MAJ, T_MAJ, T_MAJ }, { T_MAJ7, T_6, T_ADD9, T_MAJ7 }, { T_MAJ9, T_MAJ7S11, T_69, T_MAJ13 } };
        static const int minC[3][4] = { { T_MIN, T_MIN, T_MIN, T_MIN }, { T_M7, T_M7, T_MADD9, T_M6 },   { T_M9, T_M11, T_M9, T_M11 } };
        static const int domC[3][4] = { { T_MAJ, T_MAJ, T_MAJ, T_MAJ }, { T_7, T_7, T_7SUS4, T_7 },       { T_9, T_13, T_7S9, T_7B9 } };
        static const int dimC[3][4] = { { T_DIM, T_DIM, T_DIM, T_DIM }, { T_M7B5, T_M7B5, T_M7B5, T_M7B5 }, { T_M7B5, T_DIM7, T_M7B5, T_DIM7 } };
        const int l = juce::jlimit (0, 2, level);
        const int k = rng.nextInt (4);
        switch (role)
        {
            case R_MIN: return minC[l][k];
            case R_DOM: return domC[l][k];
            case R_DIM: return dimC[l][k];
            default:    return majC[l][k];
        }
    }

    // genre bits
    constexpr int GP = 1, GH = 2, GT = 4, GR = 8, GG = 16, GL = 32, GE = 64, GA = 128;

    struct SongChord { int semi; int type; };
    struct Song
    {
        const char* name; const char* artist; int year; int era; int genres; bool minor; int scaleHint;
        std::vector<SongChord> ch;
    };

    const std::vector<Song>& songs()
    {
        static const std::vector<Song> s = {
            // ---- real songs (progressions checked against published chord charts)
            { "Stand By Me", "Ben E. King", 1961, 0, GP | GR, false, -1, {{0,T_MAJ},{9,T_MIN},{5,T_MAJ},{7,T_MAJ}} },
            { "Let It Be", "The Beatles", 1970, 0, GP, false, -1, {{0,T_MAJ},{7,T_MAJ},{9,T_MIN},{5,T_MAJ}} },
            { "Hotel California", "Eagles", 1976, 0, GP, true, -1,
              {{0,T_MIN},{7,T_MAJ},{10,T_MAJ},{5,T_MAJ},{8,T_MAJ},{3,T_MAJ},{5,T_MIN},{7,T_MAJ}} },
            { "Don't Stop Believin'", "Journey", 1981, 0, GP, false, -1, {{0,T_MAJ},{7,T_MAJ},{9,T_MIN},{5,T_MAJ}} },
            { "Livin' on a Prayer", "Bon Jovi", 1986, 0, GP, true, -1, {{0,T_MIN},{8,T_MAJ},{10,T_MAJ},{0,T_MIN}} },
            { "With or Without You", "U2", 1987, 0, GP, false, -1, {{0,T_MAJ},{7,T_MAJ},{9,T_MIN},{5,T_MAJ}} },
            { "Smells Like Teen Spirit", "Nirvana", 1991, 0, GP, true, -1, {{0,T_MIN},{5,T_MAJ},{3,T_MAJ},{8,T_MAJ}} },
            { "Wonderwall", "Oasis", 1995, 0, GP, true, -1, {{0,T_M7},{3,T_MAJ},{10,T_SUS4},{5,T_7SUS4}} },
            { "Lose Yourself", "Eminem", 2002, 0, GH, true, -1, {{0,T_MIN},{8,T_MAJ},{10,T_9},{0,T_MIN}} },
            { "Till I Collapse", "Eminem", 2002, 0, GH, true, -1, {{0,T_MIN},{8,T_MAJ},{0,T_MIN},{8,T_MAJ}} },
            { "Viva la Vida", "Coldplay", 2008, 0, GP, false, -1, {{5,T_MAJ},{7,T_MAJ},{0,T_MAJ},{9,T_MIN}} },
            { "Not Afraid", "Eminem", 2010, 0, GH, true, -1, {{0,T_MIN},{8,T_MAJ7},{3,T_MAJ},{10,T_MAJ}} },
            { "Someone Like You", "Adele", 2011, 0, GP, false, -1, {{0,T_MAJ},{7,T_MAJ},{9,T_MIN},{5,T_MAJ}} },
            { "Levels", "Avicii", 2011, 0, GE, true, -1, {{0,T_MIN},{3,T_MAJ},{10,T_MAJ},{8,T_MAJ}} },
            { "Wake Me Up", "Avicii", 2013, 0, GE | GP, true, -1, {{0,T_MIN},{8,T_MAJ},{3,T_MAJ},{10,T_MAJ}} },
            { "Get Lucky", "Daft Punk", 2013, 0, GP | GE, true, -1, {{0,T_M7},{3,T_MAJ},{7,T_M7},{5,T_MAJ}} },
            { "The Nights", "Avicii", 2014, 0, GE | GP, false, -1, {{5,T_MAJ},{0,T_MAJ},{7,T_MAJ},{9,T_MIN}} },
            { "Thinking Out Loud", "Ed Sheeran", 2014, 0, GP | GR, false, -1, {{0,T_MAJ},{4,T_MIN},{5,T_MAJ},{7,T_MAJ}} },
            { "Closer", "The Chainsmokers", 2016, 0, GP | GE, false, -1, {{5,T_MAJ},{7,T_MAJ},{9,T_MIN},{7,T_MAJ}} },
            { "Redbone", "Childish Gambino", 2016, 0, GR | GH, true, -1, {{8,T_MAJ},{10,T_MAJ},{0,T_MIN},{0,T_MIN}} },
            { "Despacito", "Luis Fonsi & Daddy Yankee", 2017, 0, GG | GP, true, -1, {{0,T_MIN},{8,T_MAJ},{3,T_MAJ},{10,T_MAJ}} },
            { "Shape of You", "Ed Sheeran", 2017, 0, GP, true, -1, {{0,T_MIN},{5,T_MIN},{8,T_MAJ},{10,T_MAJ}} },
            { "Blinding Lights", "The Weeknd", 2019, 0, GP | GR, true, 2, {{0,T_MIN},{7,T_MIN},{10,T_MAJ},{5,T_MAJ}} },
            { "Calm Down", "Rema", 2022, 0, GA | GP, false, -1, {{5,T_MAJ},{0,T_MAJ},{5,T_MAJ},{0,T_MAJ}} },
            // ---- classic style loops (typical of the genre and era, not a specific song)
            { "Soul loop (Imaj7 vi7 ii7 V7)", "classic loop", 0, 2, GR, false, -1, {{0,T_MAJ7},{9,T_M7},{2,T_M7},{7,T_7}} },
            { "Disco groove (i7 iv7 bVII7 bIIImaj7)", "classic loop", 0, 2, GE | GP, true, -1, {{0,T_M7},{5,T_M7},{10,T_7},{3,T_MAJ7}} },
            { "Slow jam (Imaj7 iii7 vi7 IVmaj7)", "classic loop", 0, 4, GR, false, -1, {{0,T_MAJ7},{4,T_M7},{9,T_M7},{5,T_MAJ7}} },
            { "Boom-bap loop (i7 iv7 i7 V7)", "classic loop", 0, 4, GH, true, -1, {{0,T_M7},{5,T_M7},{0,T_M7},{7,T_7}} },
            { "Perreo loop (i VII VI VII)", "classic loop", 0, 5, GG, true, -1, {{0,T_MIN},{10,T_MAJ},{8,T_MAJ},{10,T_MAJ}} },
            { "Dark trap loop (i VI III VII)", "classic loop", 0, 6, GT, true, -1, {{0,T_MIN},{8,T_MAJ},{3,T_MAJ},{10,T_MAJ}} },
            { "Melodic trap loop (i VII VI V)", "classic loop", 0, 6, GT, true, -1, {{0,T_MIN},{10,T_MAJ},{8,T_MAJ},{7,T_MAJ}} },
            { "Trap haze (i7 iv7 VImaj7 v7)", "classic loop", 0, 7, GT, true, -1, {{0,T_M7},{5,T_M7},{8,T_MAJ7},{7,T_M7}} },
            { "Lo-fi loop (ii7 V7 Imaj7 vi7)", "classic loop", 0, 6, GL, false, -1, {{2,T_M7},{7,T_7},{0,T_MAJ7},{9,T_M7}} },
            { "Lo-fi late night (i9 iv7 bVII9 bIIImaj7)", "classic loop", 0, 6, GL, true, -1, {{0,T_M9},{5,T_M7},{10,T_9},{3,T_MAJ7}} },
            { "Lo-fi sunrise (Imaj9 iii7 vi9 IVmaj7)", "classic loop", 0, 7, GL, false, -1, {{0,T_MAJ9},{4,T_M7},{9,T_M9},{5,T_MAJ7}} },
            { "Highlife loop (I IV I V)", "classic loop", 0, 2, GA, false, -1, {{0,T_MAJ},{5,T_MAJ},{0,T_MAJ},{7,T_MAJ}} },
            { "Afro-soul groove (Imaj7 vi7 IVmaj7 V7)", "classic loop", 0, 7, GA, false, -1, {{0,T_MAJ7},{9,T_M7},{5,T_MAJ7},{7,T_7}} },
        };
        return s;
    }

    // fills in era from year for the real songs (done once)
    const std::vector<Song>& songsReady()
    {
        static const std::vector<Song> s = []
        {
            auto v = songs();
            for (auto& x : v) if (x.year > 0) x.era = eraOfYear (x.year);
            return v;
        }();
        return s;
    }

    // Songs shown for a genre + era (era index 0 = Any). Falls back so the list is never empty.
    std::vector<int> songsFor (int genre, int eraSel)
    {
        const auto& all = songsReady();
        std::vector<int> out;
        const int bit = 1 << juce::jlimit (0, 7, genre);
        for (size_t i = 0; i < all.size(); ++i)
            if ((all[i].genres & bit) && (eraSel <= 0 || all[i].era == eraSel - 1))
                out.push_back ((int) i);
        if (out.empty())
            for (size_t i = 0; i < all.size(); ++i)
                if (all[i].genres & bit) out.push_back ((int) i);
        if (out.empty())
            for (size_t i = 0; i < all.size(); ++i) out.push_back ((int) i);
        return out;
    }

    juce::String songLabel (const Song& s)
    {
        if (s.year > 0) return juce::String (s.name) + " - " + s.artist + " (" + juce::String (s.year) + ")";
        return juce::String (s.name);
    }

    // ======================================================== melody style library
    struct Ev { int step; int deg; int len; };
    struct MelStyle { const char* name; int genres; int era; std::vector<Ev> a, b; };   // a = bar 1, b = bar 2 (steps 0-15 / 16-31)

    const std::vector<MelStyle>& melStyles()
    {
        static const std::vector<MelStyle> m = {
            // Pop
            { "Sing-along hook",            GP,        6, {{0,4,3},{4,4,1},{6,5,2},{8,4,4},{12,2,3}},               {{16,2,3},{20,2,1},{22,4,2},{24,2,3},{28,0,4}} },
            { "Pop rock chorus line",       GP,        5, {{0,4,2},{2,4,2},{4,5,2},{6,4,2},{8,2,6},{14,1,2}},       {{16,4,2},{18,4,2},{20,5,2},{22,7,2},{24,6,4},{28,4,4}} },
            { "90s pop ballad line",        GP | GR,   4, {{0,2,4},{4,4,4},{8,5,6},{14,4,2}},                       {{16,4,4},{20,2,4},{24,1,4},{28,0,4}} },
            { "80s synth-pop riff",         GP | GE,   3, {{0,0,2},{2,0,2},{4,2,2},{6,4,2},{8,7,4},{12,4,2},{14,2,2}}, {{16,0,2},{18,0,2},{20,2,2},{22,4,2},{24,5,4},{28,4,4}} },
            { "70s disco octave line",      GP | GE,   2, {{0,0,2},{2,7,2},{4,0,2},{6,7,2},{8,0,2},{10,7,2},{12,4,2},{14,7,2}}, {{16,2,2},{18,9,2},{20,2,2},{22,9,2},{24,4,2},{26,7,2},{28,4,4}} },
            { "Doo-wop lead",               GP | GR,   1, {{0,4,6},{6,4,2},{8,5,4},{12,4,4}},                       {{16,2,6},{22,2,2},{24,1,4},{28,0,4}} },
            // Hip hop
            { "90s boom-bap piano motif",   GH,        4, {{0,4,2},{3,2,1},{4,0,3},{8,4,2},{11,2,1},{12,1,4}},      {{16,4,2},{19,2,1},{20,0,3},{24,2,2},{27,1,1},{28,0,4}} },
            { "2000s soul-sample stab",     GH | GR,   5, {{0,2,3},{4,4,3},{8,2,2},{11,0,5}},                       {{16,2,3},{20,4,3},{24,5,2},{27,4,5}} },
            { "2010s dark piano loop",      GH | GT,   6, {{0,0,4},{6,2,2},{8,4,4},{14,2,2}},                       {{16,0,4},{22,1,2},{24,2,4},{30,1,2}} },
            // Trap
            { "Trap bell melody",           GT | GH,   6, {{0,7,2},{3,6,1},{4,4,2},{8,7,2},{11,6,1},{12,4,2},{14,2,2}}, {{16,7,2},{19,6,1},{20,4,2},{24,2,2},{27,4,1},{28,2,4}} },
            { "Dark trap flute line",       GT,        6, {{0,4,3},{4,2,1},{6,4,2},{8,5,4},{14,4,2}},               {{16,4,3},{20,2,1},{22,0,2},{24,2,6}} },
            { "Melodic trap lead",          GT | GR,   7, {{0,4,2},{2,5,1},{3,4,1},{4,2,4},{10,2,2},{12,4,4}},      {{16,5,2},{18,4,1},{19,2,1},{20,0,4},{26,2,2},{28,1,4}} },
            // R&B
            { "70s soul horn riff",         GR,        2, {{0,0,1},{2,2,1},{4,4,2},{8,4,1},{10,5,1},{12,4,4}},      {{16,0,1},{18,2,1},{20,4,2},{24,7,2},{28,6,2},{30,4,2}} },
            { "90s slow-jam run",           GR,        4, {{0,4,4},{4,5,2},{6,4,2},{8,2,4},{12,1,2},{14,0,2}},      {{16,2,4},{20,4,2},{22,6,2},{24,7,6},{30,6,2}} },
            { "Neo-soul Rhodes line",       GR | GL,   6, {{0,2,3},{4,4,2},{6,6,2},{8,7,6},{14,6,2}},               {{16,4,3},{20,2,2},{22,4,2},{24,1,4},{28,0,4}} },
            // Reggaeton
            { "Dembow lead",                GG,        5, {{0,4,2},{3,5,2},{6,4,2},{8,2,2},{11,4,2},{14,2,2}},      {{16,4,2},{19,5,2},{22,7,2},{24,5,2},{27,4,2},{30,2,2}} },
            { "Latin pop hook",             GG | GP,   6, {{0,2,3},{3,4,3},{6,5,2},{8,4,4},{12,2,4}},               {{16,2,3},{19,4,3},{22,5,2},{24,7,4},{28,4,4}} },
            // Lo-fi
            { "Lo-fi Rhodes motif",         GL,        6, {{0,2,4},{6,4,2},{8,6,6},{14,4,2}},                       {{16,2,4},{22,0,2},{24,1,6},{30,0,2}} },
            { "Lo-fi guitar sigh",          GL,        7, {{2,4,4},{8,2,4},{12,1,4}},                               {{18,4,4},{24,2,6}} },
            // EDM
            { "House stab (90s)",           GE,        4, {{0,2,1},{3,2,1},{6,4,1},{8,2,1},{11,2,1},{14,4,2}},      {{16,2,1},{19,2,1},{22,5,1},{24,4,1},{27,2,1},{30,0,2}} },
            { "Trance lead (2000s)",        GE,        5, {{0,4,4},{4,4,2},{6,5,2},{8,7,4},{12,5,4}},               {{16,4,4},{20,4,2},{22,5,2},{24,9,4},{28,7,4}} },
            { "Festival pluck arpeggio",    GE,        6, {{0,0,2},{2,2,2},{4,4,2},{6,7,2},{8,4,2},{10,2,2},{12,0,2},{14,2,2}}, {{16,0,2},{18,2,2},{20,4,2},{22,7,2},{24,9,2},{26,7,2},{28,4,2},{30,2,2}} },
            // Afrobeats
            { "Highlife hook (70s)",        GA,        2, {{0,4,2},{2,5,2},{4,4,2},{6,2,2},{8,4,4},{12,2,4}},       {{16,5,2},{18,7,2},{20,5,2},{22,4,2},{24,2,4},{28,0,4}} },
            { "Afrobeats guitar line",      GA,        6, {{0,2,2},{3,4,2},{6,2,2},{8,0,2},{11,2,2},{14,4,2}},      {{16,2,2},{19,4,2},{22,5,2},{24,4,2},{27,2,2},{30,0,2}} },
            { "Amapiano pluck",             GA,        7, {{0,4,1},{3,2,1},{6,4,1},{8,5,2},{12,4,2},{14,2,2}},      {{16,4,1},{19,2,1},{22,5,1},{24,7,2},{28,5,2},{30,4,2}} },
        };
        return m;
    }

    // Styles shown for a genre + era (era index 0 = Any). Allocation-free so it is safe on the audio thread.
    int melStylesFor (int genre, int eraSel, std::array<int, 64>& out)
    {
        const auto& all = melStyles();
        int n = 0;
        const int bit = 1 << juce::jlimit (0, 7, genre);
        for (size_t i = 0; i < all.size() && n < 64; ++i)
            if ((all[i].genres & bit) && (eraSel <= 0 || all[i].era == eraSel - 1))
                out[(size_t) n++] = (int) i;
        if (n == 0)
            for (size_t i = 0; i < all.size() && n < 64; ++i)
                if (all[i].genres & bit) out[(size_t) n++] = (int) i;
        if (n == 0)
            for (size_t i = 0; i < all.size() && n < 64; ++i) out[(size_t) n++] = (int) i;
        return n;
    }

    juce::uint64 progSeedFor (int progSeed, int genre, int level, int era, int pick)
    {
        return (juce::uint64) progSeed * 7919ULL + (juce::uint64) genre * 101ULL + (juce::uint64) level * 37ULL
             + (juce::uint64) era * 13ULL + (juce::uint64) pick * 17ULL + 5ULL;
    }

    int readInt (const std::atomic<float>* p) { return (int) std::lround (p->load()); }

    // Notes of a chord slot as a playable voicing (root kept low, extensions stacked above). Returns the count.
    int voiceChord (const ChordSlot& s, std::array<int, 16>& out)
    {
        int n = 0;
        const int base = 48 + ((s.root + 6) % 12) - 6;
        if (s.type >= 0 && s.type < numChordTypes)
        {
            for (int iv : chordTypes()[(size_t) s.type].iv)
                if (n < 16) out[(size_t) n++] = base + iv;
        }
        else
        {
            for (int k = 0; k < 12; ++k)
                if (((s.mask >> ((s.root + k) % 12)) & 1) && n < 16) out[(size_t) n++] = base + k;
        }
        return n;
    }
}

// ====================================================================== setup
juce::AudioProcessorValueTreeState::ParameterLayout MelodyRipperProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    StringArray genreNames;
    for (const auto& g : genres()) genreNames.add (g.name);
    StringArray eraNames;
    for (auto* e : eraNamesArr) eraNames.add (e);
    StringArray scaleNames;
    for (const auto& s : scaleCatalog()) scaleNames.add (s.name);

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "genre", 1 }, "Genre", genreNames, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "theme", 1 }, "Color",
                    StringArray { "Ocean", "Purple", "Pink", "Red", "Orange", "Gold", "Green", "Teal", "Mono" }, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "source", 1 }, "Chord source",
                    StringArray { "Played chord", "Progression" }, 1));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "output", 1 }, "Output",
                    StringArray { "Melody only", "Chords only", "Melody + chords" }, 2));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "key", 1 }, "Key", getNoteNames(), 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "scale", 1 }, "Scale", scaleNames, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "era", 1 }, "Era", eraNames, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "level", 1 }, "Chord style",
                    StringArray { "Simple", "In-between", "Complex", "Popular songs" }, 0));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { "pick", 1 }, "Progression pick", 0, 63, 0));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { "mlib", 1 }, "Melody style pick", 0, 63, 0));

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "complex", 1 }, "Melody complexity",
                    StringArray { "Simple", "Medium", "Complex" }, 1));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "length", 1 }, "Clip length",
                    StringArray { "Auto", "4 bars", "8 bars", "12 bars", "16 bars", "24 bars", "32 bars" }, 0));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { "scalemask", 1 }, "Custom scale notes", 0, 4095, 2741));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { "space", 1 }, "Built-in reverb", 0, 100, 22));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "instrument", 1 }, "Instrument", getInstrumentNames(), 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "sound", 1 }, "Built-in sound", getSoundNames(), 1));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { "volume", 1 }, "Built-in volume", 0, 100, 70));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "timing", 1 }, "Loop timing",
                    StringArray { "Own clock (best for FL)", "Follow host position" }, 0));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { "strum", 1 }, "Strum amount", 0, 100, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "strumdir", 1 }, "Strum direction",
                    StringArray { "Down (low to high)", "Up (high to low)", "Alternate" }, 0));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { "strumhum", 1 }, "Strum humanize", 0, 100, 0));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { "density", 1 }, "Density", 0, 100, 60));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { "leap", 1 },    "Leaps", 0, 100, 25));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { "gate", 1 },    "Note length", 10, 100, 80));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { "swing", 1 },   "Swing", 0, 60, 0));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { "lowoct", 1 },  "Low octave", 2, 6, 5));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { "range", 1 },   "Range", 1, 3, 2));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { "seed", 1 },    "Seed", 0, 9999, 1));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "chords", 1 }, "Chords",
                    StringArray { "1", "2", "3", "4", "5", "6", "7", "8" }, 3));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "barsper", 1 }, "Bars per chord",
                    StringArray { "1 bar", "2 bars" }, 0));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { "progseed", 1 }, "Progression seed", 0, 9999, 1));
    return layout;
}

juce::StringArray MelodyRipperProcessor::getInstrumentNames()
{
    juce::StringArray a;
    for (const auto& i : insts()) a.add (i.name);
    return a;
}

juce::StringArray MelodyRipperProcessor::getSoundNames()
{
    return { "Off (use other plugin)", "Auto", "Grand piano", "Guitar", "Synth lead", "Pluck", "Bells", "Bass", "Soft pad", "Flute", "Electric piano", "Strings", "Marimba", "Brass" };
}

juce::StringArray MelodyRipperProcessor::getNoteNames()
{
    juce::StringArray a;
    for (auto* n : noteNamesArr) a.add (n);
    return a;
}

juce::StringArray MelodyRipperProcessor::getChordTypeLongNames()
{
    juce::StringArray a;
    for (const auto& t : chordTypes()) a.add (t.longName);
    return a;
}

juce::String MelodyRipperProcessor::chordName (int root, int type)
{
    const juce::String r = noteNamesArr[juce::jlimit (0, 11, root)];
    if (type < 0 || type >= numChordTypes) return r + "*";
    return r + chordTypes()[(size_t) type].name;
}

juce::String MelodyRipperProcessor::getGenreTempoText (int genreIndex)
{
    return genres()[(size_t) juce::jlimit (0, numGenres - 1, genreIndex)].tempo;
}

bool MelodyRipperProcessor::isMinorScaleIndex (int scaleIndex) { return isMinorScale (scaleIndex); }

int MelodyRipperProcessor::getScaleCount() { return (int) scaleCatalog().size(); }
juce::String MelodyRipperProcessor::getScaleName (int i) { return scaleCatalog()[(size_t) juce::jlimit (0, getScaleCount() - 1, i)].name; }
int MelodyRipperProcessor::getScaleCategoryMask (int i) { return scaleCatalog()[(size_t) juce::jlimit (0, getScaleCount() - 1, i)].cats; }
int MelodyRipperProcessor::getScaleIntervals (int i) { return scaleCatalog()[(size_t) juce::jlimit (0, getScaleCount() - 1, i)].mask; }
int MelodyRipperProcessor::getCustomScaleIndex() { return getScaleCount() - 1; }
int MelodyRipperProcessor::getBookCount() { return (int) bookProgs().size(); }
juce::StringArray MelodyRipperProcessor::getBookCategories()
{
    return { "Everything", "All-time greats", "Hip hop and trap", "R&B and soul", "Pop", "Jazz", "Gospel", "Blues", "Rock",
             "Electronic", "Latin and Afro", "Dark and cinematic", "Lo-fi and dreamy", "Classical", "Off the map" };
}
MelodyRipperProcessor::BookInfo MelodyRipperProcessor::getBookInfo (int i)
{
    BookInfo b;
    const auto& t = bookProgs();
    if (i < 0 || i >= (int) t.size()) return b;
    const auto& p = t[(size_t) i];
    b.name = p.name; b.sub = p.sub; b.cats = p.cats; b.minor = p.minor;
    for (const auto& c : p.ch) b.chords.push_back ({ c.semi, c.type });
    return b;
}

// Loads a Songbook progression into the plugin (in the current key) and rebuilds everything from it.
void MelodyRipperProcessor::loadBookProgression (int index)
{
    const auto info = getBookInfo (index);
    if (info.chords.empty()) return;
    const int n = juce::jmin (8, (int) info.chords.size());
    {
        juce::SpinLock::ScopedLockType sl (clipLock);
        bookChords.assign (info.chords.begin(), info.chords.begin() + n);
        bookActive = true;
    }
    setParamValue ("source", 1.0f);
    setParamValue ("chords", (float) (n - 1));
    if (info.minor != scaleIsMinor()) setParamValue ("scale", info.minor ? 1.0f : 0.0f);
    { juce::SpinLock::ScopedLockType sl2 (clipLock); barSalt.fill (0); }

    juce::SpinLock::ScopedLockType sl (clipLock);
    regenerateProgressionLocked();
    regenerateMelodyLocked (true);
    lastProgSig = currentProgSig();
    lastLayoutSig = currentLayoutSig();
    lastMelSig = currentMelSig();
}

juce::StringArray MelodyRipperProcessor::getScaleCategories()
{
    return { "Essentials", "Modes", "Minor colours", "Pentatonic and blues", "Jazz", "Around the world", "Symmetric and strange", "Indian melakarta" };
}

int MelodyRipperProcessor::scaleRel() const
{
    const int idx = readInt (scaleP);
    if (idx == getCustomScaleIndex()) return (readInt (scaleMaskP) & 0xfff) | 1;
    return scaleMask (idx);
}
bool MelodyRipperProcessor::scaleIsMinor() const { return isMinorMask (scaleRel()); }
int MelodyRipperProcessor::totalBarsSetting() const
{
    static const int bars[7] = { 0, 4, 8, 12, 16, 24, 32 };
    return bars[juce::jlimit (0, 6, readInt (lengthP))];
}

MelodyRipperProcessor::MelodyRipperProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    genreP    = apvts.getRawParameterValue ("genre");
    complexP  = apvts.getRawParameterValue ("complex");
    lengthP   = apvts.getRawParameterValue ("length");
    scaleMaskP = apvts.getRawParameterValue ("scalemask");
    spaceP    = apvts.getRawParameterValue ("space");
    instrumentP = apvts.getRawParameterValue ("instrument");
    soundP    = apvts.getRawParameterValue ("sound");
    volumeP   = apvts.getRawParameterValue ("volume");
    timingP   = apvts.getRawParameterValue ("timing");
    strumP    = apvts.getRawParameterValue ("strum");
    strumDirP = apvts.getRawParameterValue ("strumdir");
    strumHumP = apvts.getRawParameterValue ("strumhum");
    sourceP   = apvts.getRawParameterValue ("source");
    outputP   = apvts.getRawParameterValue ("output");
    keyP      = apvts.getRawParameterValue ("key");
    scaleP    = apvts.getRawParameterValue ("scale");
    eraP      = apvts.getRawParameterValue ("era");
    levelP    = apvts.getRawParameterValue ("level");
    pickP     = apvts.getRawParameterValue ("pick");
    mlibP     = apvts.getRawParameterValue ("mlib");
    densityP  = apvts.getRawParameterValue ("density");
    leapP     = apvts.getRawParameterValue ("leap");
    gateP     = apvts.getRawParameterValue ("gate");
    swingP    = apvts.getRawParameterValue ("swing");
    lowOctP   = apvts.getRawParameterValue ("lowoct");
    rangeP    = apvts.getRawParameterValue ("range");
    seedP     = apvts.getRawParameterValue ("seed");
    chordsP   = apvts.getRawParameterValue ("chords");
    barsP     = apvts.getRawParameterValue ("barsper");
    progSeedP = apvts.getRawParameterValue ("progseed");

    chordTypes(); genres(); songsReady(); melStyles(); bankFor (true); bankFor (false);

    juce::SpinLock::ScopedLockType sl (clipLock);
    regenerateProgressionLocked();
    regenerateMelodyLocked (true);
    lastProgSig = currentProgSig();
    lastLayoutSig = currentLayoutSig();
    lastMelSig = currentMelSig();
    lastChordSig = currentChordSig();
}

void MelodyRipperProcessor::prepareToPlay (double sr, int)
{
    sampleRate = sr;
    reverb.setSampleRate (sr);
    reverb.reset();
    freeRunPpq = 0.0;
    for (auto& a : active) a.used = false;
}

bool MelodyRipperProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        || layouts.getMainOutputChannelSet() == juce::AudioChannelSet::mono();
}

std::array<int, 8> MelodyRipperProcessor::currentProgSig() const
{
    return { readInt (genreP), readInt (keyP), scaleIsMinor() ? 1 : 0, readInt (levelP),
             readInt (pickP), readInt (eraP), readInt (chordsP), readInt (progSeedP) };
}

std::array<int, 3> MelodyRipperProcessor::currentLayoutSig() const
{
    return { readInt (barsP), readInt (sourceP), readInt (lengthP) };
}

std::array<int, 3> MelodyRipperProcessor::currentChordSig() const
{
    return { readInt (strumP), readInt (strumDirP), readInt (strumHumP) };
}

// Puts one voiced chord into the chord clip, strummed according to the Strum settings.
void MelodyRipperProcessor::addVoicedChordLocked (const ChordSlot& cs, double t0, double len, int salt)
{
    std::array<int, 16> pitches {};
    const int np = voiceChord (cs, pitches);
    std::sort (pitches.begin(), pitches.begin() + np);

    const double step = (double) readInt (strumP) / 100.0 * 0.125;      // beats between notes
    const double hum = (double) readInt (strumHumP) / 100.0 * 0.04;
    const int dir = readInt (strumDirP);
    const bool down = dir == 0 || (dir == 2 && salt % 2 == 0);
    juce::Random rng ((juce::int64) (salt * 7919 + np * 31 + cs.mask));

    for (int k = 0; k < np; ++k)
    {
        if (chordNoteCount >= (int) chordNotes.size()) return;
        const int pos = down ? k : np - 1 - k;
        double delay = pos * step;
        int vel = 85;
        if (hum > 0.0) { delay += rng.nextDouble() * hum; vel += rng.nextInt (13) - 6; }
        delay = juce::jmin (delay, len * 0.5);

        Note nt;
        nt.pitch = juce::jlimit (0, 127, pitches[(size_t) k]);
        nt.start = t0 + delay;
        nt.length = juce::jmax (0.05, len - 0.02 - delay);
        nt.velocity = juce::jlimit (1, 127, vel);
        chordNotes[(size_t) chordNoteCount++] = nt;
    }
}

std::array<int, 11> MelodyRipperProcessor::currentMelSig() const
{
    return { readInt (densityP), readInt (leapP), readInt (gateP), readInt (swingP),
             readInt (lowOctP) * 10 + readInt (rangeP), readInt (seedP), readInt (mlibP),
             readInt (scaleP) * 4096 + (readInt (scaleP) == getCustomScaleIndex() ? (readInt (scaleMaskP) & 0xfff) : 0),
             readInt (genreP), readInt (complexP), readInt (instrumentP) };
}

int MelodyRipperProcessor::effectiveBarsPerChord() const
{
    int bpc = readInt (barsP) + 1;
    if (slotCount * bpc > 8) bpc = 1;
    return bpc;
}

int MelodyRipperProcessor::activeBarsPerChord() const
{
    return readInt (sourceP) == 0 ? 2 : effectiveBarsPerChord();
}

int MelodyRipperProcessor::getScalePitchClassMask() const
{
    return rotateMask (scaleRel(), readInt (keyP));
}

juce::StringArray MelodyRipperProcessor::getProgressionChoices() const
{
    juce::StringArray out;
    if (readInt (levelP) == 3)
    {
        for (int i : songsFor (readInt (genreP), readInt (eraP)))
            out.add (songLabel (songsReady()[(size_t) i]));
    }
    else
    {
        for (const auto& b : bankFor (scaleIsMinor())) out.add (b.name);
    }
    return out;
}

juce::StringArray MelodyRipperProcessor::getMelodyChoices() const
{
    juce::StringArray out;
    std::array<int, 64> list {};
    const int n = melStylesFor (readInt (genreP), readInt (eraP), list);
    for (int i = 0; i < n; ++i) out.add (melStyles()[(size_t) list[(size_t) i]].name);
    return out;
}

// ================================================================ chord input
void MelodyRipperProcessor::detectChord()
{
    chordRoot = -1;
    chordType = -1;
    heldMask = 0;
    heldCountShown = heldCount;
    if (heldCount == 0) return;

    int bass = -1;
    for (int n = 0; n < 128; ++n)
        if (heldNotes[(size_t) n])
        {
            heldMask |= (1 << (n % 12));
            if (bass < 0) bass = n % 12;
        }
    bassPc = bass;

    int r = 0, t = 0;
    if (findChord (heldMask, bass, r, t)) { chordRoot = r; chordType = t; }
}

juce::String MelodyRipperProcessor::getChordText() const
{
    const int r = chordRoot.load();
    const int t = chordType.load();
    if (r >= 0 && t >= 0) return chordName (r, t);
    if (heldCountShown.load() > 0) return "?";
    return "-";
}

// =========================================================== chord progression
void MelodyRipperProcessor::regenerateProgressionLocked()
{
    const int gi = juce::jlimit (0, numGenres - 1, readInt (genreP));
    const int key = readInt (keyP);
    const bool minor = scaleIsMinor();
    const int level = juce::jlimit (0, 3, readInt (levelP));
    const int era = readInt (eraP);
    const int pick = readInt (pickP);
    const int count = juce::jlimit (1, 8, readInt (chordsP) + 1);

    if (bookActive && ! bookChords.empty())
    {
        slotCount = juce::jmin (8, (int) bookChords.size());
        for (int i = 0; i < slotCount; ++i)
        {
            ChordSlot cs;
            cs.root = (key + bookChords[(size_t) i].first) % 12;
            cs.type = juce::jlimit (0, numChordTypes - 1, bookChords[(size_t) i].second);
            cs.mask = maskFor (cs.root, cs.type);
            slots[(size_t) i] = cs;
        }
        return;
    }

    juce::Random rng ((juce::int64) (progSeedFor (readInt (progSeedP), gi, level, era, pick) & 0x7fffffffffffffffULL));

    if (level == 3)
    {
        const auto list = songsFor (gi, era);
        int idx = list[0];
        if (pick > 0 && pick <= (int) list.size()) idx = list[(size_t) (pick - 1)];
        else idx = list[(size_t) rng.nextInt ((int) list.size())];

        const Song& s = songsReady()[(size_t) idx];
        slotCount = juce::jmin (8, (int) s.ch.size());
        for (int i = 0; i < slotCount; ++i)
        {
            ChordSlot cs;
            cs.root = (key + s.ch[(size_t) i].semi) % 12;
            cs.type = s.ch[(size_t) i].type;
            cs.mask = maskFor (cs.root, cs.type);
            slots[(size_t) i] = cs;
        }
        return;
    }

    const auto& bank = bankFor (minor);
    int idx = 0;
    if (pick > 0 && pick <= (int) bank.size())
        idx = pick - 1;
    else
    {
        const int bit = 1 << genres()[(size_t) gi].group;
        std::vector<int> cand;
        for (size_t i = 0; i < bank.size(); ++i)
            if (bank[i].groups & bit) cand.push_back ((int) i);
        if (cand.empty()) for (size_t i = 0; i < bank.size(); ++i) cand.push_back ((int) i);
        idx = cand[(size_t) rng.nextInt ((int) cand.size())];
    }

    const BankProg& bp = bank[(size_t) idx];
    const int len = (int) bp.ch.size();
    std::array<int, 16> types {};
    for (int j = 0; j < len && j < 16; ++j) types[(size_t) j] = colorType (bp.ch[(size_t) j].role, level, rng);

    slotCount = count;
    for (int i = 0; i < count; ++i)
    {
        const PC& pc = bp.ch[(size_t) (i % len)];
        ChordSlot cs;
        cs.root = (key + pc.semi) % 12;
        cs.type = types[(size_t) (i % len)];
        cs.mask = maskFor (cs.root, cs.type);
        slots[(size_t) i] = cs;
    }
}

// Keeps the song/progression selection and the dependent settings consistent. Returns true if it changed a setting.
bool MelodyRipperProcessor::syncSongParams()
{
    if (readInt (levelP) != 3) return false;

    const int gi = juce::jlimit (0, numGenres - 1, readInt (genreP));
    const int era = readInt (eraP);
    const int pick = readInt (pickP);
    const auto list = songsFor (gi, era);

    int idx = list[0];
    if (pick > 0 && pick <= (int) list.size()) idx = list[(size_t) (pick - 1)];
    else
    {
        juce::Random rng ((juce::int64) (progSeedFor (readInt (progSeedP), gi, 3, era, pick) & 0x7fffffffffffffffULL));
        idx = list[(size_t) rng.nextInt ((int) list.size())];
    }

    const Song& s = songsReady()[(size_t) idx];
    if (s.minor != scaleIsMinor())
    {
        setParamValue ("scale", (float) (s.minor ? (s.scaleHint >= 0 ? s.scaleHint : 1) : 0));
        return true;
    }
    const int len = juce::jmin (8, (int) s.ch.size());
    if (readInt (chordsP) + 1 != len)
    {
        setParamValue ("chords", (float) (len - 1));
        return true;
    }
    return false;
}

void MelodyRipperProcessor::rebuildChordNotesLocked()
{
    chordNoteCount = 0;
    const bool live = readInt (sourceP) == 0;

    std::array<ChordSlot, 8> act {};
    int n = 0, bpc = 1;
    if (live)
    {
        if (liveValid) { act[0] = liveSlot; n = 1; bpc = 2; }
    }
    else
    {
        n = slotCount;
        bpc = effectiveBarsPerChord();
        for (int i = 0; i < n; ++i) act[(size_t) i] = slots[(size_t) i];
    }

    if (n == 0) return;
    const int blocks = (clipBars + bpc - 1) / bpc;
    for (int b = 0; b < blocks; ++b)
        addVoicedChordLocked (act[(size_t) (b % n)], b * bpc * 4.0, bpc * 4.0, b % n);
}

void MelodyRipperProcessor::rebuildChordNotesForSlotLocked (int slot)
{
    if (slot < 0 || slot >= slotCount) return;
    const int bpc = effectiveBarsPerChord();
    const int blocks = (clipBars + bpc - 1) / bpc;

    int w = 0;
    for (int i = 0; i < chordNoteCount; ++i)
    {
        const auto& n = chordNotes[(size_t) i];
        const int block = (int) std::floor ((n.start + 1.0e-6) / (bpc * 4.0));
        if (block % slotCount == slot) continue;
        chordNotes[(size_t) w++] = n;
    }
    chordNoteCount = w;

    for (int b = slot; b < blocks; b += slotCount)
        addVoicedChordLocked (slots[(size_t) slot], b * bpc * 4.0, bpc * 4.0, slot);
}

// After the user edits chord notes by hand, work out which chord each bar now holds.
void MelodyRipperProcessor::updateSlotsFromChordNotesLocked()
{
    if (readInt (sourceP) == 0) return;
    const int bpc = effectiveBarsPerChord();
    for (int i = 0; i < slotCount; ++i)
    {
        const double t0 = i * bpc * 4.0, t1 = t0 + bpc * 4.0;
        int mask = 0, lowest = 128;
        for (int k = 0; k < chordNoteCount; ++k)
        {
            const auto& n = chordNotes[(size_t) k];
            if (n.start >= t0 - 1.0e-6 && n.start < t1 - 1.0e-6)
            {
                mask |= (1 << (n.pitch % 12));
                lowest = juce::jmin (lowest, n.pitch);
            }
        }
        if (mask == 0) continue;

        ChordSlot cs;
        cs.mask = mask;
        int r = 0, t = 0;
        if (findChord (mask, lowest % 12, r, t)) { cs.root = r; cs.type = t; }
        else { cs.root = lowest % 12; cs.type = -1; }
        slots[(size_t) i] = cs;
    }
}

// ================================================================== melodies
void MelodyRipperProcessor::regenerateMelodyLocked (bool rebuildChords)
{
    melodyCount = 0;
    const bool live = readInt (sourceP) == 0;

    std::array<ChordSlot, 8> chords {};
    int n = 0, bpc = 1;
    if (live)
    {
        if (liveValid) { chords[0] = liveSlot; n = 1; bpc = 2; }
    }
    else
    {
        n = slotCount;
        bpc = effectiveBarsPerChord();
        for (int i = 0; i < n; ++i) chords[(size_t) i] = slots[(size_t) i];
    }

    {
        const int fixed = totalBarsSetting();
        clipBars = (live || fixed == 0) ? juce::jlimit (1, 32, n * bpc) : fixed;
    }
    genN = juce::jmax (1, n);
    if (rebuildChords) rebuildChordNotesLocked();
    ++version;
    if (n == 0) return;

    std::array<int, 64> list {};
    const int count = melStylesFor (readInt (genreP), readInt (eraP), list);
    const int pick = readInt (mlibP);
    if (pick > 0 && pick <= count)
        generateTemplateMelodyLocked (chords, bpc, list[(size_t) (pick - 1)]);
    else
        generateRandomMelodyLocked (chords, bpc);
}

// Phrase engine: builds a short hook (rhythm + contour) in the genre's style, then develops it across the
// bars the way songwriters do (repeat, answer, sequence, cadence). Simple / Medium / Complex changes how many
// notes the hook has and how much it is developed. Every bar has its own random stream, so one bar can be
// re-rolled (barSalt) without touching the others.
void MelodyRipperProcessor::generateRandomMelodyLocked (const std::array<ChordSlot, 8>& chords, int bpc)
{
    const int n = juce::jmax (1, genN);
    const int genreIdx = juce::jlimit (0, numGenres - 1, readInt (genreP));
    const Genre& g = genres()[(size_t) genreIdx];
    const int key = readInt (keyP);
    const int sMask = scaleRel();
    const int cx = juce::jlimit (0, 2, readInt (complexP));
    const int inst = juce::jlimit (0, numInst - 1, readInt (instrumentP));
    const Inst& I = insts()[(size_t) inst];
    const float density = (float) readInt (densityP) / 100.0f;
    const float leapAmt = (float) readInt (leapP) / 100.0f * I.leap;
    double gate = (double) readInt (gateP) / 100.0;
    if (inst > 0)
    {
        gate *= I.gate;
        if (! I.legato)
        {
            if (genreIdx == 1 || genreIdx == 2 || genreIdx == 4) gate *= 0.85;   // clipped genres
            if (genreIdx == 3 || genreIdx == 5) gate *= 1.15;                     // smooth genres
        }
        gate = I.legato ? 0.98 : juce::jlimit (0.08, 1.0, gate);
    }
    const double swing = (double) readInt (swingP) / 100.0;
    int low = 12 * readInt (lowOctP);
    int high = juce::jmin (127, low + 12 * readInt (rangeP) - 1);
    instrumentRange (inst, low, high);
    const int centre = low + (high - low) / 2;
    const float repeatAmt = juce::jmin (0.8f, (float) g.repeat / 100.0f + I.rep);

    // Pop, Hip Hop, Trap, R&B, Reggaeton, Lo-Fi, EDM, Afrobeats
    static const float sparse[8] = { 1.0f, 0.8f, 0.6f, 0.9f, 1.0f, 0.7f, 1.2f, 1.0f };

    juce::uint64 mix = (juce::uint64) readInt (seedP) * 1000003ULL + (juce::uint64) genreIdx * 7919ULL
                     + (juce::uint64) readInt (scaleP) * 131ULL + (juce::uint64) key * 17ULL
                     + (juce::uint64) cx * 53ULL;
    for (int i = 0; i < n; ++i) mix = mix * 31ULL + (juce::uint64) chords[(size_t) i].mask;

    struct Motif { int n = 0; std::array<int, 16> step {}, deg {}; };

    auto makeMotif = [&] (juce::Random& r)
    {
        Motif m;
        static const int baseCount[3] = { 3, 5, 8 };
        const int maxCount = cx == 0 ? 5 : (cx == 1 ? 8 : 12);
        int count = (int) std::lround ((float) baseCount[cx] * sparse[genreIdx] * (0.45f + 1.1f * density) * I.dens);
        count = juce::jlimit (2, maxCount, count);

        std::array<float, 16> w {};
        std::array<bool, 16> chosen {};
        for (int s = 0; s < 16; ++s) w[(size_t) s] = g.rhythm[(size_t) s] + 0.04f;
        w[0] *= 2.0f;
        int picked = 0;
        if (r.nextFloat() < 0.85f) { chosen[0] = true; picked = 1; }
        while (picked < count)
        {
            float total = 0.0f;
            for (int s = 0; s < 16; ++s) if (! chosen[(size_t) s]) total += w[(size_t) s];
            float t = r.nextFloat() * total;
            int pick = -1;
            for (int s = 0; s < 16; ++s)
            {
                if (chosen[(size_t) s]) continue;
                pick = s;
                t -= w[(size_t) s];
                if (t <= 0.0f) break;
            }
            if (pick < 0) break;
            chosen[(size_t) pick] = true;
            ++picked;
        }
        for (int s = 0; s < 16; ++s) if (chosen[(size_t) s]) m.step[(size_t) m.n++] = s;

        static const int arp[8] = { 0, 2, 4, 2, 0, 2, 4, 5 };
        const int shape = r.nextInt (4);   // 0 arch, 1 falling, 2 rising, 3 wave
        int d = r.nextInt (3) * 2;
        const int arpShift = r.nextInt (4);
        for (int i = 0; i < m.n; ++i)
        {
            if (inst == 6)       // bass: roots, fifths and octaves
            {
                static const int bassDeg[8] = { 0, 0, 4, 0, 7, 4, 0, 5 };
                m.deg[(size_t) i] = bassDeg[(i + arpShift) % 8];
                continue;
            }
            if (genreIdx == 6 || inst == 5)   // EDM riff / music-box bells: chord-tone arpeggio
            {
                m.deg[(size_t) i] = arp[(i + arpShift) % 8] - (cx == 0 ? 0 : (i % 5 == 4 ? 2 : 0));
                continue;
            }
            const float t = m.n > 1 ? (float) i / (float) (m.n - 1) : 0.0f;
            const int bias = shape == 0 ? (t < 0.5f ? 1 : -1) : shape == 1 ? -1 : shape == 2 ? 1 : (i % 2 == 0 ? 1 : -1);
            const float q = r.nextFloat();
            int move = 0;
            if (i == 0)                   move = 0;
            else if (q < repeatAmt)       move = 0;
            else if (q < repeatAmt + leapAmt * (cx == 2 ? 1.3f : 1.0f)) move = bias * (2 + r.nextInt (3));
            else                          move = (r.nextFloat() < 0.8f ? bias : -bias);
            d = juce::jlimit (-4, 8, d + move);
            m.deg[(size_t) i] = d;
        }
        return m;
    };

    // the hook and (for Complex) a second idea
    juce::Random rngM ((juce::int64) (mix & 0x7fffffffffffffffULL));
    const Motif hook = makeMotif (rngM);
    const Motif second = makeMotif (rngM);

    struct BEv { int step; int deg; int len; int vel; int oct; int harm; };
    std::array<BEv, 48> ev {};
    std::array<int, 96> ladder {};

    for (int bar = 0; bar < clipBars && bar < 32; ++bar)
    {
        const ChordSlot& cs = chords[(size_t) ((bar / juce::jmax (1, bpc)) % n)];
        const bool finalBar = (bar == clipBars - 1);
        const int salt = barSalt[(size_t) bar];

        juce::Random rb ((juce::int64) ((mix * 6364136223846793005ULL + (juce::uint64) (bar + 1) * 1442695040888963407ULL
                                         + (juce::uint64) salt * 2654435761ULL) & 0x7fffffffffffffffULL));

        // ---- which idea does this bar play?
        enum Role { A, Answer, Sequence, Other };
        Role role = A;
        const int pos = bar % 4;
        if (cx == 0)      role = (pos == 3) ? Answer : A;
        else if (cx == 1) role = pos == 1 ? Answer : (pos == 2 ? Sequence : (pos == 3 ? Answer : A));
        else              role = pos == 1 ? Sequence : (pos == 2 ? Answer : (pos == 3 ? Other : A));
        if (((bar / 4) % 2) == 1 && cx > 0 && pos == 0) role = Sequence;   // second half lifts the hook
        if (salt != 0) role = A;

        Motif base = hook;
        if (salt != 0)
        {
            juce::Random rs ((juce::int64) ((mix + (juce::uint64) salt * 911382323ULL + (juce::uint64) bar * 97ULL) & 0x7fffffffffffffffULL));
            base = makeMotif (rs);
        }
        else if (role == Other) base = second;

        int ne = 0;
        for (int i = 0; i < base.n && ne < 40; ++i)
            ev[(size_t) ne++] = { base.step[(size_t) i], base.deg[(size_t) i], 0, 0, 0, 0 };

        if (role == Answer && ne > 0)
        {
            const int k = juce::jmax (1, ne / 3);
            static const int shifts[4] = { -2, -1, 1, 2 };
            for (int i = ne - k; i < ne; ++i) ev[(size_t) i].deg += shifts[rb.nextInt (4)];
        }
        else if (role == Sequence && ne > 0)
        {
            const int shift = rb.nextBool() ? 2 : -2;
            for (int i = 0; i < ne; ++i) ev[(size_t) i].deg += shift;
            if (cx == 2 && rb.nextFloat() < 0.4f)
                for (int i = 1; i < ne; ++i) ev[(size_t) i].deg = 2 * ev[0].deg - ev[(size_t) i].deg;
            if (genreIdx == 0 && ne > 0) ev[0].deg += 2;   // pop: lift to the hook's high point
        }
        if (genreIdx == 7 && cx > 0 && role != A && rb.nextFloat() < 0.5f)    // Afrobeats: displaced answer
        {
            int w = 0;
            for (int i = 0; i < ne; ++i)
                if (ev[(size_t) i].step + 2 < 16) { ev[(size_t) w] = ev[(size_t) i]; ev[(size_t) w].step += 2; ++w; }
            if (w > 0) ne = w;
        }

        // ---- genre / complexity flourishes
        auto stepFree = [&] (int s) { for (int i = 0; i < ne; ++i) if (ev[(size_t) i].step == s) return false; return s >= 0 && s < 16; };
        auto lastStep = [&] { int m = 0; for (int i = 0; i < ne; ++i) m = juce::jmax (m, ev[(size_t) i].step); return m; };

        if (cx >= 1 && ne > 0)
        {
            const int ls = lastStep();
            int lastIdx = 0;
            for (int i = 0; i < ne; ++i) if (ev[(size_t) i].step == ls) lastIdx = i;

            if (genreIdx == 2 && ls <= 11 && rb.nextFloat() < (cx == 1 ? 0.3f : 0.6f))   // trap hi-hat style roll
            {
                for (int s = 12; s < 16 && ne < 46; ++s)
                    ev[(size_t) ne++] = { s, ev[(size_t) lastIdx].deg, 1, 60 + (s - 12) * 8, 0, 0 };
            }
            else if (genreIdx == 3 && ls <= 11 && rb.nextFloat() < 0.45f)               // R&B run
            {
                int d = ev[(size_t) lastIdx].deg;
                for (int s = ls + 1; s <= ls + 3 && s < 16 && ne < 46; ++s)
                    if (stepFree (s)) ev[(size_t) ne++] = { s, --d, 1, 0, 0, 0 };
            }
            else if (cx == 2 && ls <= 12 && rb.nextFloat() < 0.5f)                      // generic fill
            {
                int d = ev[(size_t) lastIdx].deg;
                for (int s = ls + 2; s < 16 && ne < 46; s += 1)
                    if (stepFree (s)) ev[(size_t) ne++] = { s, d += (rb.nextBool() ? 1 : -1), 1, 0, 0, 0 };
            }
        }
        if (cx == 2)   // passing notes between far-apart notes
        {
            std::sort (ev.begin(), ev.begin() + ne, [] (const BEv& x, const BEv& y) { return x.step < y.step; });
            int added = 0;
            const int base0 = ne;
            for (int i = 0; i + 1 < base0 && added < 3 && ne < 46; ++i)
            {
                const int gap = ev[(size_t) (i + 1)].step - ev[(size_t) i].step;
                if (gap >= 4 && std::abs (ev[(size_t) (i + 1)].deg - ev[(size_t) i].deg) >= 2 && rb.nextFloat() < 0.6f)
                {
                    const int s = ev[(size_t) i].step + gap / 2;
                    if (stepFree (s)) { ev[(size_t) ne++] = { s, (ev[(size_t) i].deg + ev[(size_t) (i + 1)].deg) / 2, 0, 0, 0, 0 }; ++added; }
                }
            }
        }
        // ---- how this instrument is usually played
        if (inst == 2 && ne > 0)   // guitar: hammer-ons and double stops
        {
            const int base0 = ne;
            int added = 0;
            for (int i = 0; i < base0 && added < 3 && ne < 44; ++i)
            {
                const auto e0 = ev[(size_t) i];
                if (e0.step % 2 == 0 && stepFree (e0.step + 1) && rb.nextFloat() < (cx == 0 ? 0.10f : 0.30f))
                { ev[(size_t) ne++] = { e0.step + 1, e0.deg + (rb.nextBool() ? 1 : -1), 1, 68, 0, 0 }; ++added; }
            }
            if (cx > 0)
                for (int i = 0; i < base0; ++i)
                    if (ev[(size_t) i].step % 8 == 0 && rb.nextFloat() < (cx == 2 ? 0.35f : 0.2f)) ev[(size_t) i].harm = -2;
        }
        else if (inst == 1 && cx > 0)   // piano: two-note voicings on strong beats
        {
            for (int i = 0; i < ne; ++i)
                if (ev[(size_t) i].step % 8 == 0 && rb.nextFloat() < (cx == 2 ? 0.4f : 0.2f)) ev[(size_t) i].harm = rb.nextBool() ? -2 : -4;
        }
        else if (inst == 8 && cx > 0)   // flute: grace notes into strong beats
        {
            const int base0 = ne;
            for (int i = 0; i < base0 && ne < 44; ++i)
            {
                const auto e0 = ev[(size_t) i];
                if (e0.step > 0 && e0.step % 8 == 0 && stepFree (e0.step - 1) && rb.nextFloat() < 0.35f)
                    ev[(size_t) ne++] = { e0.step - 1, e0.deg + 1, 1, 60, 0, 0 };
            }
        }
        if (genreIdx == 6 && cx >= 1)   // EDM: octave pops
            for (int i = 3; i < ne; i += 4) if (rb.nextFloat() < 0.5f) ev[(size_t) i].oct = 12;

        std::sort (ev.begin(), ev.begin() + ne, [] (const BEv& x, const BEv& y) { return x.step < y.step; });
        // one note per step
        {
            int w = 0;
            for (int i = 0; i < ne; ++i)
                if (w == 0 || ev[(size_t) w - 1].step != ev[(size_t) i].step) ev[(size_t) w++] = ev[(size_t) i];
            ne = w;
        }
        if (ne == 0) continue;

        // ---- map scale degrees onto this bar's chord
        int ladderCount = 0;
        for (int p = juce::jmax (0, low - 12); p <= juce::jmin (127, high + 12) && ladderCount < 96; ++p)
        {
            const bool inScale = ((sMask >> (((p % 12) - key + 12) % 12)) & 1) != 0;
            const bool inChord = ((cs.mask >> (p % 12)) & 1) != 0;
            if (inScale || inChord) ladder[(size_t) ladderCount++] = p;
        }
        if (ladderCount < 3) continue;

        int rootIdx = 0, bestD = 1000;
        for (int i = 0; i < ladderCount; ++i)
            if (ladder[(size_t) i] % 12 == cs.root)
            {
                const int d = std::abs (ladder[(size_t) i] - centre);
                if (d < bestD) { bestD = d; rootIdx = i; }
            }

        auto isChordTone = [&] (int idx) { return ((cs.mask >> (ladder[(size_t) idx] % 12)) & 1) != 0; };
        auto fitOctave = [&] (int pitch)
        {
            while (pitch > high + 2 && pitch - 12 >= low - 2) pitch -= 12;
            while (pitch < low - 2 && pitch + 12 <= high + 2) pitch += 12;
            return juce::jlimit (0, 127, pitch);
        };

        std::array<int, 48> pitches {};
        std::array<int, 48> harmPitch {};
        for (int i = 0; i < ne; ++i)
        {
            harmPitch[(size_t) i] = -1;
            int idx = juce::jlimit (0, ladderCount - 1, rootIdx + ev[(size_t) i].deg);
            const bool strong = (ev[(size_t) i].step % 8) == 0;
            const bool isLast = (i == ne - 1);
            const float snapP = cx == 0 ? 1.0f : (cx == 1 ? 0.85f : 0.6f);
            if (((strong && rb.nextFloat() < snapP) || (finalBar && isLast)) && ! isChordTone (idx))
            {
                for (int d = 1; d <= 4; ++d)
                {
                    if (idx - d >= 0 && isChordTone (idx - d)) { idx -= d; break; }
                    if (idx + d < ladderCount && isChordTone (idx + d)) { idx += d; break; }
                }
            }
            pitches[(size_t) i] = juce::jlimit (0, 127, fitOctave (ladder[(size_t) idx]) + ev[(size_t) i].oct);
            if (ev[(size_t) i].harm != 0)
            {
                const int hi2 = juce::jlimit (0, ladderCount - 1, idx + ev[(size_t) i].harm);
                const int hp = fitOctave (ladder[(size_t) hi2]);
                if (hp < pitches[(size_t) i] && hp >= low - 2) harmPitch[(size_t) i] = hp;
            }
        }

        // ---- write the notes
        for (int i = 0; i < ne && melodyCount < (int) melody.size(); ++i)
        {
            const BEv& e = ev[(size_t) i];
            const bool strong = (e.step % 8) == 0;
            int vel = e.vel > 0 ? e.vel : (strong ? 105 : ((e.step % 4) == 0 ? 95 : 82));
            vel = juce::jlimit (1, 127, vel + rb.nextInt (9) - 4);

            const double start = bar * 4.0 + e.step * 0.25 + ((e.step & 1) ? swing * 0.12 : 0.0);
            const double nextStart = (i + 1 < ne) ? bar * 4.0 + ev[(size_t) (i + 1)].step * 0.25 : bar * 4.0 + 4.0;
            const bool lastOfBar = (i == ne - 1);
            double len = (nextStart - start) * gate;
            if (e.len > 0) len = e.len * 0.25 * gate;
            if (lastOfBar && (finalBar || pos == 3)) len = juce::jmin (3.0, (bar * 4.0 + 4.0 - start) * 0.95);
            else if (lastOfBar) len = juce::jmin (2.0, len);

            Note nt;
            nt.pitch = pitches[(size_t) i];
            nt.start = start;
            nt.length = juce::jlimit (0.08, 3.0, len);
            nt.velocity = vel;
            melody[(size_t) melodyCount++] = nt;
            if (harmPitch[(size_t) i] >= 0 && melodyCount < (int) melody.size())
            {
                nt.pitch = harmPitch[(size_t) i];
                nt.velocity = juce::jmax (1, nt.velocity - 12);
                melody[(size_t) melodyCount++] = nt;
            }
        }
    }
}

// Plays one of the library's melody styles over the current chords: the style gives the rhythm and the
// contour (as steps up/down the scale from each chord's root), and the chords decide the actual notes.
void MelodyRipperProcessor::generateTemplateMelodyLocked (const std::array<ChordSlot, 8>& chords, int bpc, int templateIndex)
{
    const MelStyle& st = melStyles()[(size_t) juce::jlimit (0, (int) melStyles().size() - 1, templateIndex)];
    const int key = readInt (keyP);
    const int sMask = scaleRel();
    const int instT = juce::jlimit (0, numInst - 1, readInt (instrumentP));
    const float density = (float) readInt (densityP) / 100.0f;
    const float varBase = (float) readInt (leapP) / 100.0f;
    double gate = (double) readInt (gateP) / 100.0;
    if (instT > 0) gate = insts()[(size_t) instT].legato ? 0.98 : juce::jlimit (0.08, 1.0, gate * insts()[(size_t) instT].gate);
    const double swing = (double) readInt (swingP) / 100.0;
    int low = 12 * readInt (lowOctP);
    int high = juce::jmin (127, low + 12 * readInt (rangeP) - 1);
    instrumentRange (instT, low, high);
    const int centre = low + (high - low) / 2;
    const int n = juce::jmax (1, genN);

    juce::uint64 mix = (juce::uint64) readInt (seedP) * 1000003ULL + (juce::uint64) readInt (mlibP) * 7919ULL
                     + (juce::uint64) readInt (genreP) * 131ULL + (juce::uint64) readInt (scaleP) * 17ULL
                     + (juce::uint64) key * 31ULL + (juce::uint64) templateIndex * 977ULL;
    for (int i = 0; i < n; ++i) mix = mix * 31ULL + (juce::uint64) chords[(size_t) i].mask;
    const int cxl = juce::jlimit (0, 2, readInt (complexP));

    std::array<int, 96> ladder {};
    int ladderCount = 0;

    for (int bar = 0; bar < clipBars && bar < 32; ++bar)
    {
        const ChordSlot& cs = chords[(size_t) ((bar / juce::jmax (1, bpc)) % n)];
        const int salt = barSalt[(size_t) bar];
        juce::Random rng ((juce::int64) ((mix * 6364136223846793005ULL + (juce::uint64) (bar + 1) * 1442695040888963407ULL
                                          + (juce::uint64) salt * 2654435761ULL) & 0x7fffffffffffffffULL));
        const float varAmt = salt != 0 ? juce::jmax (varBase, 0.6f) : varBase;

        ladderCount = 0;
        for (int p = juce::jmax (0, low - 12); p <= juce::jmin (127, high + 12) && ladderCount < 96; ++p)
        {
            const bool inScale = ((sMask >> (((p % 12) - key + 12) % 12)) & 1) != 0;
            const bool inChord = ((cs.mask >> (p % 12)) & 1) != 0;
            if (inScale || inChord) ladder[(size_t) ladderCount++] = p;
        }
        if (ladderCount < 3) continue;

        int rootIdx = 0, bestD = 1000;
        for (int i = 0; i < ladderCount; ++i)
            if (ladder[(size_t) i] % 12 == cs.root)
            {
                const int d = std::abs (ladder[(size_t) i] - centre);
                if (d < bestD) { bestD = d; rootIdx = i; }
            }

        const auto& events = (bar % 2 == 0) ? st.a : st.b;
        const bool lastBar = (bar == clipBars - 1);

        for (size_t ei = 0; ei < events.size(); ++ei)
        {
            const Ev& e = events[ei];
            const int stepInBar = e.step % 16;
            const bool strong = (stepInBar % 8) == 0;
            const bool isLast = lastBar && (ei + 1 == events.size());

            if (! strong && ! isLast)
            {
                const float dropP = juce::jmin (0.9f, juce::jmax (0.0f, 0.6f - density) / 0.6f * 0.55f + (cxl == 0 ? 0.3f : 0.0f));
                if (rng.nextFloat() < dropP) continue;
            }

            int deg = e.deg;
            if (rng.nextFloat() < varAmt * 0.35f)
                deg += (rng.nextBool() ? 1 : -1) * (varAmt > 0.5f ? 2 : 1);
            int idx = juce::jlimit (0, ladderCount - 1, rootIdx + deg);

            if ((strong || isLast) && ! ((cs.mask >> (ladder[(size_t) idx] % 12)) & 1) && (isLast || rng.nextFloat() < 0.75f))
            {
                for (int d = 1; d <= 4; ++d)
                {
                    if (idx - d >= 0 && ((cs.mask >> (ladder[(size_t) (idx - d)] % 12)) & 1)) { idx -= d; break; }
                    if (idx + d < ladderCount && ((cs.mask >> (ladder[(size_t) (idx + d)] % 12)) & 1)) { idx += d; break; }
                }
            }

            auto fitOctave = [&] (int pitch)
            {
                while (pitch > high + 2 && pitch - 12 >= low - 2) pitch -= 12;
                while (pitch < low - 2 && pitch + 12 <= high + 2) pitch += 12;
                return juce::jlimit (0, 127, pitch);
            };

            const double start = bar * 4.0 + stepInBar * 0.25 + ((stepInBar & 1) ? swing * 0.12 : 0.0);
            int vel = strong ? 105 : ((stepInBar % 4) == 0 ? 95 : 82);
            vel = juce::jlimit (1, 127, vel + rng.nextInt (9) - 4);

            int len16 = e.len;
            bool ornament = false;
            const float orn = density + (float) (cxl - 1) * 0.2f;
            if (orn > 0.7f && len16 >= 4 && ! isLast && rng.nextFloat() < (orn - 0.7f) * 1.6f)
            {
                ornament = true;
                len16 = len16 / 2;
            }

            if (melodyCount < (int) melody.size())
            {
                Note nt;
                nt.pitch = fitOctave (ladder[(size_t) idx]);
                nt.start = start;
                nt.length = juce::jmax (0.1, len16 * 0.25 * gate);
                nt.velocity = vel;
                melody[(size_t) melodyCount++] = nt;
            }

            if (ornament && melodyCount < (int) melody.size())
            {
                const int j = juce::jlimit (0, ladderCount - 1, idx + (rng.nextBool() ? 1 : -1));
                Note nt;
                nt.pitch = fitOctave (ladder[(size_t) j]);
                nt.start = start + len16 * 0.25;
                nt.length = juce::jmax (0.1, (e.len - len16) * 0.25 * gate);
                nt.velocity = juce::jmax (1, vel - 14);
                melody[(size_t) melodyCount++] = nt;
            }
        }
    }
}

void MelodyRipperProcessor::setParamValue (const char* id, float value)
{
    if (auto* p = apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (value));
        p->endChangeGesture();
    }
}

void MelodyRipperProcessor::applyGenrePreset (int genreIndex)
{
    { juce::SpinLock::ScopedLockType sl (clipLock); bookActive = false; }
    const Genre& g = genres()[(size_t) juce::jlimit (0, numGenres - 1, genreIndex)];
    setParamValue ("scale",   (float) g.scale);
    setParamValue ("density", (float) g.density);
    setParamValue ("leap",    (float) g.leap);
    setParamValue ("gate",    (float) g.gate);
    setParamValue ("swing",   (float) g.swing);
    setParamValue ("lowoct",  (float) g.lowOct);
    setParamValue ("range",   (float) g.range);
    setParamValue ("pick", 0.0f);
    setParamValue ("mlib", 0.0f);
    resetBarSalts();
}

void MelodyRipperProcessor::resetBarSalts()
{
    juce::SpinLock::ScopedLockType sl (clipLock);
    barSalt.fill (0);
}

// Re-rolls one bar of the melody; every other bar (including hand edits) is left alone.
void MelodyRipperProcessor::regenerateBar (int bar)
{
    juce::SpinLock::ScopedLockType sl (clipLock);
    if (bar < 0 || bar >= clipBars || bar >= 32) return;

    const int old = barSalt[(size_t) bar];
    barSalt[(size_t) bar] = 1 + (int) (juce::Random::getSystemRandom().nextInt (100000)) + (old == 0 ? 0 : 0);

    std::vector<Note> keep;
    keep.reserve ((size_t) melodyCount);
    const double lo = bar * 4.0, hi = lo + 4.0;
    for (int i = 0; i < melodyCount; ++i)
        if (melody[(size_t) i].start < lo - 1.0e-6 || melody[(size_t) i].start >= hi - 1.0e-6)
            keep.push_back (melody[(size_t) i]);

    regenerateMelodyLocked (false);   // fills melody[] with a full new clip

    std::vector<Note> fresh;
    for (int i = 0; i < melodyCount; ++i)
        if (melody[(size_t) i].start >= lo - 1.0e-6 && melody[(size_t) i].start < hi - 1.0e-6)
            fresh.push_back (melody[(size_t) i]);

    for (auto& k : keep) fresh.push_back (k);
    std::stable_sort (fresh.begin(), fresh.end(), [] (const Note& a, const Note& b) { return a.start < b.start; });
    melodyCount = juce::jmin ((int) melody.size(), (int) fresh.size());
    for (int i = 0; i < melodyCount; ++i) melody[(size_t) i] = fresh[(size_t) i];
    ++version;
}

void MelodyRipperProcessor::resetPicks (bool progression, bool melodyToo)
{
    if (progression) { juce::SpinLock::ScopedLockType sl (clipLock); bookActive = false; }
    if (progression) setParamValue ("pick", 0.0f);
    if (melodyToo)   setParamValue ("mlib", 0.0f);
}

void MelodyRipperProcessor::setPick (bool melodyPick, int value)
{
    if (! melodyPick) { juce::SpinLock::ScopedLockType sl (clipLock); bookActive = false; }
    setParamValue (melodyPick ? "mlib" : "pick", (float) juce::jlimit (0, 63, value));
}

void MelodyRipperProcessor::regenerateIfNeeded()
{
    if (syncSongParams()) return;   // a setting was adjusted to match the chosen song; carry on next tick

    const auto ps = currentProgSig();
    const auto ls = currentLayoutSig();
    const auto ms = currentMelSig();
    const auto cs = currentChordSig();

    juce::SpinLock::ScopedLockType sl (clipLock);
    const bool chordOnly = (cs != lastChordSig) && ps == lastProgSig && ls == lastLayoutSig;
    lastChordSig = cs;
    if (chordOnly)
    {
        rebuildChordNotesLocked();
        ++version;
    }
    if (ps != lastProgSig)
    {
        lastProgSig = ps; lastLayoutSig = ls; lastMelSig = ms;
        regenerateProgressionLocked();
        regenerateMelodyLocked (true);
    }
    else if (ls != lastLayoutSig)
    {
        lastLayoutSig = ls; lastMelSig = ms;
        regenerateMelodyLocked (true);
    }
    else if (ms != lastMelSig)
    {
        lastMelSig = ms;
        regenerateMelodyLocked (false);
    }
}

// ============================================================= editor access
void MelodyRipperProcessor::getSnapshot (ClipSnapshot& out) const
{
    juce::SpinLock::ScopedLockType sl (clipLock);
    out.melody.assign (melody.begin(), melody.begin() + melodyCount);
    out.chords.assign (chordNotes.begin(), chordNotes.begin() + chordNoteCount);
    out.slots.assign (slots.begin(), slots.begin() + slotCount);
    out.bars = clipBars;

    out.activeSlots.clear();
    if (readInt (sourceP) == 0)
    {
        if (liveValid) out.activeSlots.push_back (liveSlot);
        out.activeBarsPerChord = 2;
    }
    else
    {
        out.activeSlots = out.slots;
        out.activeBarsPerChord = (slotCount * (readInt (barsP) + 1) > 8) ? 1 : (readInt (barsP) + 1);
    }
}

void MelodyRipperProcessor::setMelody (const std::vector<Note>& notes)
{
    juce::SpinLock::ScopedLockType sl (clipLock);
    melodyCount = juce::jmin ((int) melody.size(), (int) notes.size());
    for (int i = 0; i < melodyCount; ++i) melody[(size_t) i] = notes[(size_t) i];
    ++version;
}

void MelodyRipperProcessor::setChordNotes (const std::vector<Note>& notes)
{
    juce::SpinLock::ScopedLockType sl (clipLock);
    chordNoteCount = juce::jmin ((int) chordNotes.size(), (int) notes.size());
    for (int i = 0; i < chordNoteCount; ++i) chordNotes[(size_t) i] = notes[(size_t) i];
    updateSlotsFromChordNotesLocked();
    ++version;
}

void MelodyRipperProcessor::setChord (int slot, int root, int type)
{
    juce::SpinLock::ScopedLockType sl (clipLock);
    if (slot < 0 || slot >= slotCount) return;
    ChordSlot s;
    s.root = juce::jlimit (0, 11, root);
    s.type = juce::jlimit (0, numChordTypes - 1, type);
    s.mask = maskFor (s.root, s.type);
    slots[(size_t) slot] = s;
    rebuildChordNotesForSlotLocked (slot);
    regenerateMelodyLocked (false);
}

juce::File MelodyRipperProcessor::writeMidiFile (bool chords, const juce::File& folder)
{
    std::vector<Note> notes;
    {
        juce::SpinLock::ScopedLockType sl (clipLock);
        if (chords) notes.assign (chordNotes.begin(), chordNotes.begin() + chordNoteCount);
        else        notes.assign (melody.begin(), melody.begin() + melodyCount);
    }
    if (notes.empty()) return {};

    const int tpq = 480;
    const double bpm = juce::jlimit (30.0, 300.0, hostBpm.load());

    juce::MidiMessageSequence seq;
    seq.addEvent (juce::MidiMessage::tempoMetaEvent ((int) (60000000.0 / bpm)), 0.0);
    seq.addEvent (juce::MidiMessage::timeSignatureMetaEvent (4, 4), 0.0);
    for (const auto& n : notes)
    {
        seq.addEvent (juce::MidiMessage::noteOn (1, n.pitch, (juce::uint8) n.velocity), n.start * tpq);
        seq.addEvent (juce::MidiMessage::noteOff (1, n.pitch), (n.start + n.length) * tpq);
    }
    seq.updateMatchedPairs();

    juce::MidiFile mf;
    mf.setTicksPerQuarterNote (tpq);
    mf.addTrack (seq);

    if (! folder.createDirectory()) return {};

    const int gi = juce::jlimit (0, numGenres - 1, readInt (genreP));
    juce::String name = juce::String (chords ? "Chords" : "Melody") + " - " + genres()[(size_t) gi].name + " - "
                      + noteNamesArr[juce::jlimit (0, 11, readInt (keyP))] + " "
                      + scaleNamesArr[juce::jlimit (0, 7, readInt (scaleP))] + ".mid";
    auto file = folder.getChildFile (juce::File::createLegalFileName (name));
    file.deleteFile();

    juce::FileOutputStream os (file);
    if (! os.openedOk()) return {};
    mf.writeTo (os);
    os.flush();
    return file;
}

// ================================================================== playback
void MelodyRipperProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    synthEvCount = 0;
    processBlockInner (buffer, midi);
    renderSynth (buffer);
}

void MelodyRipperProcessor::processBlockInner (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();
    const int numSamples = buffer.getNumSamples();

    // 1. Read incoming chord notes
    bool changed = false;
    for (const auto metadata : midi)
    {
        const auto msg = metadata.getMessage();
        if (msg.isNoteOn())
        {
            const int n = msg.getNoteNumber();
            if (! heldNotes[(size_t) n]) { heldNotes[(size_t) n] = true; ++heldCount; }
            changed = true;
        }
        else if (msg.isNoteOff())
        {
            const int n = msg.getNoteNumber();
            if (heldNotes[(size_t) n]) { heldNotes[(size_t) n] = false; --heldCount; }
            changed = true;
        }
        else if (msg.isAllNotesOff() || msg.isAllSoundOff())
        {
            heldNotes.fill (false);
            heldCount = 0;
            changed = true;
        }
    }
    midi.clear();

    auto emit = [&] (bool on, int pitch, int vel, int offset, bool chord)
    {
        midi.addEvent (on ? juce::MidiMessage::noteOn (1, pitch, (juce::uint8) juce::jlimit (1, 127, vel))
                          : juce::MidiMessage::noteOff (1, pitch), offset);
        if (synthEvCount < (int) synthEv.size())
            synthEv[(size_t) synthEvCount++] = { offset, on, pitch, vel, chord };
    };

    const bool live = readInt (sourceP) == 0;

    if (changed)
    {
        detectChord();
        if (live && heldCount > 0)
        {
            juce::SpinLock::ScopedLockType sl (clipLock);
            liveSlot.root = chordRoot.load() >= 0 ? chordRoot.load() : bassPc;
            liveSlot.type = chordType.load();
            liveSlot.mask = heldMask;
            liveValid = true;
            regenerateMelodyLocked (true);
        }
    }

    auto endAllNotes = [&]
    {
        for (auto& a : active)
            if (a.used)
            {
                emit (false, a.pitch, 0, 0, a.chord);
                a.used = false;
            }
    };

    // 2. Transport
    double bpm = 120.0;
    double ppqStart = freeRunPpq;
    bool playing = false;

    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            bpm = pos->getBpm().orFallback (120.0);
            if (pos->getIsPlaying())
            {
                if (auto ppq = pos->getPpqPosition())
                {
                    ppqStart = *ppq;
                    playing = true;
                }
            }
        }
    }
    hostBpm.store (bpm);

    // "Own clock": count beats ourselves from the moment play starts, so the loop is the length of the clip
    // no matter how long the pattern or clip is in the host (FL loops short patterns and resets its position).
    const bool followHost = readInt (timingP) == 1;
    const bool hostPlaying = playing;
    if (hostPlaying && ! followHost)
    {
        if (! prevHostPlaying) freeRunPpq = 0.0;
        ppqStart = freeRunPpq;
    }
    prevHostPlaying = hostPlaying;

    const bool preview = previewOn.load();
    if (preview && ! prevPreview && ! playing)
    {
        freeRunPpq = 0.0;
        ppqStart = 0.0;
    }
    prevPreview = preview;

    const bool run = live ? (heldCount > 0) : (playing || preview);
    if (! run)
    {
        endAllNotes();
        running = false;
        return;
    }

    const double ppqPerSample = bpm / 60.0 / sampleRate;
    const double ppqEnd = ppqStart + numSamples * ppqPerSample;
    if (! playing || ! followHost) freeRunPpq = ppqEnd;
    running = true;

    const double eps = 1.0e-7;
    auto offsetOf = [&] (double ppq)
    {
        return juce::jlimit (0, numSamples - 1, (int) ((ppq - ppqStart) / ppqPerSample));
    };

    const int outMode = live ? 0 : readInt (outputP);   // 0 melody, 1 chords, 2 both
    double loopBeats = 4.0;

    auto startNote = [&] (const Note& nt, double t, bool isChord)
    {
        const int pitch = juce::jlimit (0, 127, nt.pitch);
        const int off = offsetOf (t);

        for (auto& a : active)
            if (a.used && a.pitch == pitch)
            {
                emit (false, pitch, 0, off, a.chord);
                a.used = false;
            }

        for (auto& a : active)
            if (! a.used)
            {
                emit (true, pitch, nt.velocity, off, isChord);
                a.used = true;
                a.chord = isChord;
                a.pitch = pitch;
                a.offPpq = t + juce::jmax (0.05, nt.length);
                return;
            }
    };

    auto scan = [&] (const Note* notes, int count, bool isChord)
    {
        for (int i = 0; i < count; ++i)
        {
            const Note& nt = notes[i];
            const double k0 = std::floor ((ppqStart - nt.start) / loopBeats);
            for (int k = 0; k < 2; ++k)
            {
                const double t = (k0 + k) * loopBeats + nt.start;
                if (t >= ppqStart - eps && t < ppqEnd - eps)
                    startNote (nt, t, isChord);
            }
        }
    };

    for (auto& a : active)
        if (a.used && a.offPpq > ppqEnd + 40.0)
            a.offPpq = ppqStart;

    {
        juce::SpinLock::ScopedTryLockType tl (clipLock);
        if (tl.isLocked())
        {
            loopBeats = clipBars * 4.0;
            const double pos = ppqStart - std::floor (ppqStart / loopBeats) * loopBeats;
            loopPosBeats = pos;

            if (outMode == 0 || outMode == 2) scan (melody.data(), melodyCount, false);
            if (outMode == 1 || outMode == 2) scan (chordNotes.data(), chordNoteCount, true);
        }
    }

    for (auto& a : active)
        if (a.used && a.offPpq < ppqEnd - eps)
        {
            emit (false, a.pitch, 0, offsetOf (juce::jmax (a.offPpq, ppqStart)), a.chord);
            a.used = false;
        }
}

// ===================================================================== state
static juce::String notesToString (const Note* notes, int count)
{
    juce::String m;
    for (int i = 0; i < count; ++i)
    {
        const auto& n = notes[i];
        m << n.pitch << "," << juce::String (n.start, 4) << "," << juce::String (n.length, 4) << "," << n.velocity << ";";
    }
    return m;
}

static int stringToNotes (const juce::String& str, Note* dest, int maxCount)
{
    juce::StringArray rows;
    rows.addTokens (str, ";", "");
    rows.removeEmptyStrings();
    int count = 0;
    for (auto& row : rows)
    {
        juce::StringArray f;
        f.addTokens (row, ",", "");
        if (f.size() == 4 && count < maxCount)
        {
            Note nt;
            nt.pitch = juce::jlimit (0, 127, f[0].getIntValue());
            nt.start = f[1].getDoubleValue();
            nt.length = juce::jmax (0.05, f[2].getDoubleValue());
            nt.velocity = juce::jlimit (1, 127, f[3].getIntValue());
            dest[count++] = nt;
        }
    }
    return count;
}


// ================================================================ built-in sounds
namespace
{
    // cheap, accurate-enough sine for a phase in 0..1
    inline float fsin (float ph)
    {
        float x = (ph - std::floor (ph) - 0.5f) * 6.2831853f;   // -pi..pi (shifted by half a turn)
        const float B = 1.2732395f, C = -0.40528473f;
        float y = B * x + C * x * std::abs (x);
        y = 0.225f * (y * std::abs (y) - y) + y;
        return -y;
    }
    inline float pcPan (int pitch) { return juce::jlimit (-0.55f, 0.55f, (pitch - 66) / 40.0f); }
}

// A small, simple synth so the plugin can be heard without another instrument. Sound ids:
// 0 Keys, 1 Guitar, 2 Synth lead, 3 Pluck, 4 Bells, 5 Bass, 6 Pad, 7 Flute
int MelodyRipperProcessor::soundFor (bool chord) const
{
    const int p = readInt (soundP);
    int melodySound = 0;
    if (p >= 2) melodySound = p - 2;
    else
    {
        static const int map[numInst] = { 0, 0, 1, 2, 3, 4, 5, 9, 7 };
        melodySound = map[juce::jlimit (0, numInst - 1, readInt (instrumentP))];
    }
    if (! chord) return melodySound;
    return (melodySound == 6 || melodySound == 9) ? 0 : (melodySound == 0 || melodySound == 8 ? 9 : 6);   // chords: strings/pad underneath
}

void MelodyRipperProcessor::renderSynth (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    const int chans = buffer.getNumChannels();
    if (chans < 1 || n < 1) return;

    // pressing PLAY HERE with the sound set to Off would be silent, so it falls back to Auto while previewing
    const bool soundOff = readInt (soundP) == 0 && ! previewOn.load();
    if (soundOff)
    {
        for (auto& v : voices) v.used = false;
        if (reverbWasOn) { reverb.reset(); reverbWasOn = false; }
        return;
    }

    // keep events in time order
    for (int i = 1; i < synthEvCount; ++i)
    {
        const SynthEv e = synthEv[(size_t) i];
        int j = i - 1;
        while (j >= 0 && synthEv[(size_t) j].offset > e.offset) { synthEv[(size_t) (j + 1)] = synthEv[(size_t) j]; --j; }
        synthEv[(size_t) (j + 1)] = e;
    }

    const float sr = (float) sampleRate;
    const float vol = (float) readInt (volumeP) / 100.0f;
    const float master = vol * vol * 0.6f;
    constexpr float twoPi = 6.2831853f;

    auto startVoice = [&] (const SynthEv& e)
    {
        SynthVoice* v = nullptr;
        for (auto& c : voices) if (! c.used) { v = &c; break; }
        if (v == nullptr)
        {
            v = &voices[0];
            for (auto& c : voices) if (c.order < v->order) v = &c;
        }
        const int snd = soundFor (e.chord);
        *v = SynthVoice();
        v->used = true; v->chord = e.chord; v->pitch = e.pitch; v->sound = snd;
        v->vel = (float) e.vel / 127.0f;
        v->order = ++voiceCounter;
        v->freq = 440.0 * std::pow (2.0, (e.pitch - 69) / 12.0);

        static const float atkSec[12] = { 0.002f, 0.0f, 0.012f, 0.002f, 0.002f, 0.006f, 0.14f, 0.07f, 0.004f, 0.22f, 0.001f, 0.05f };
        static const float decSec[12] = { 3.2f, 0.0f, 0.0f, 0.28f, 2.2f, 0.0f, 0.0f, 0.0f, 2.4f, 0.0f, 0.55f, 0.0f };
        static const float relSec[12] = { 0.30f, 0.16f, 0.12f, 0.10f, 0.7f, 0.09f, 0.6f, 0.16f, 0.35f, 0.55f, 0.18f, 0.14f };
        v->atk = atkSec[snd] > 0.0f ? juce::jmin (1.0f, 1.0f / (atkSec[snd] * sr)) : 1.0f;
        v->dec = decSec[snd] > 0.0f ? std::exp (-1.0f / (decSec[snd] * sr)) : 1.0f;
        v->rel = std::exp (-1.0f / (relSec[snd] * sr));
        v->pan = e.chord ? 0.0f : pcPan (e.pitch);
        if (snd == 0)   // low piano notes ring much longer than high ones
        {
            const float sec = juce::jlimit (0.7f, 6.0f, 6.5f - (float) (e.pitch - 28) * 0.075f);
            v->dec = std::exp (-1.0f / (sec * sr));
        }
        if (snd == 8)
            v->dec = std::exp (-1.0f / (juce::jlimit (0.9f, 3.5f, 4.0f - (float) (e.pitch - 36) * 0.045f) * sr));
        v->tone = 0.0f;

        if (snd == 1)   // Karplus-Strong string
        {
            v->ksLen = juce::jlimit (8, 2047, (int) (sr / (float) v->freq));
            float prev = 0.0f;
            for (int i = 0; i < v->ksLen; ++i)
            {
                const float x = noiseRng.nextFloat() * 2.0f - 1.0f;
                v->ks[(size_t) i] = 0.5f * (x + prev);      // soften the pluck a little
                prev = x;
            }
            // pick position: cancels some harmonics, like plucking a real string away from the bridge
            const int pk = juce::jmax (1, v->ksLen / 5);
            std::array<float, 64> head {};
            for (int i = 0; i < 64 && i < v->ksLen; ++i) head[(size_t) i] = v->ks[(size_t) i];
            for (int i = v->ksLen - 1; i >= 0; --i)
                v->ks[(size_t) i] -= 0.55f * v->ks[(size_t) ((i + v->ksLen - pk) % v->ksLen)];
            const float brightness = 0.55f + 0.45f * v->vel;
            for (int i = 0; i < v->ksLen; ++i) v->ks[(size_t) i] *= brightness;
        }
    };

    auto stopVoice = [&] (const SynthEv& e)
    {
        SynthVoice* best = nullptr;
        for (auto& c : voices)
            if (c.used && ! c.released && c.pitch == e.pitch && c.chord == e.chord && (best == nullptr || c.order < best->order))
                best = &c;
        if (best) best->released = true;
    };

    float* L = buffer.getWritePointer (0);
    float* R = chans > 1 ? buffer.getWritePointer (1) : nullptr;

    auto renderRange = [&] (int from, int to)
    {
        for (auto& v : voices)
        {
            if (! v.used) continue;
            const float inc = (float) v.freq / sr;
            const float gain = v.vel * (v.chord ? 0.5f : 0.85f) * master * 0.9f;

            for (int i = from; i < to; ++i)
            {
                const float t = (float) v.age / sr;
                float atkG = 1.0f;
                if (v.atk < 1.0f) atkG = juce::jmin (1.0f, (float) v.age * v.atk);
                const float decG = v.dec < 1.0f ? std::pow (v.dec, (float) v.age) : 1.0f;
                ++v.age;

                if (v.released) v.relG *= v.rel;
                const float amp = atkG * decG * v.relG;

                float s = 0.0f;
                switch (v.sound)
                {
                    case 0:   // grand piano: inharmonic partials, pitch-dependent decay, hammer thump, two slightly detuned strings
                    {
                        const float f = (float) v.freq;
                        const float Bc = 0.00012f * std::pow (f / 130.0f, 2.0f);        // string stiffness: partials run a little sharp
                        const float bright = 0.35f + 0.65f * v.vel;
                        float sum = 0.0f;
                        for (int k = 1; k <= 7; ++k)
                        {
                            const float inc2 = inc * (float) k * std::sqrt (1.0f + Bc * (float) (k * k));
                            if (inc2 > 0.45f) break;
                            v.pp[(size_t) k] += inc2; if (v.pp[(size_t) k] >= 1.0f) v.pp[(size_t) k] -= 1.0f;
                            const float partialDecay = std::pow (v.dec, (float) v.age * (0.35f * (float) (k - 1)));   // upper partials die sooner
                            const float amp2 = std::pow (bright, (float) (k - 1) * 0.55f) / std::pow ((float) k, 1.15f);
                            sum += amp2 * partialDecay * fsin (v.pp[(size_t) k]);
                        }
                        v.pp[8] += inc * 1.0012f; if (v.pp[8] >= 1.0f) v.pp[8] -= 1.0f;     // second string of the unison pair
                        sum += 0.45f * fsin (v.pp[8]);
                        const float hammer = (noiseRng.nextFloat() * 2.0f - 1.0f) * std::exp (-(float) v.age / (0.004f * sr)) * 0.45f * v.vel;
                        v.lp += 0.18f * (hammer - v.lp);
                        s = 0.42f * sum + v.lp;
                        break;
                    }
                    case 8:   // electric piano: tine-style FM
                    {
                        v.ph += inc; if (v.ph >= 1.0f) v.ph -= 1.0f;
                        v.ph2 += inc * 14.0f; if (v.ph2 >= 1.0f) v.ph2 -= 1.0f;     // the "tine" bark, fades fast
                        v.ph3 += inc; if (v.ph3 >= 1.0f) v.ph3 -= 1.0f;
                        const float fast = std::exp (-(float) v.age / (0.09f * sr));
                        const float mod1 = fsin (v.ph2) * (0.10f + 1.5f * v.vel * fast);
                        const float body = fsin (v.ph + mod1 * 0.18f + fsin (v.ph3) * 0.5f * (0.2f + 0.8f * decG * v.vel));
                        v.vib += 5.0f / sr; if (v.vib >= 1.0f) v.vib -= 1.0f;
                        const float trem = 1.0f + 0.07f * fsin (v.vib);
                        s = 0.62f * body * trem;
                        break;
                    }
                    case 9:   // string ensemble: detuned saws, slow bow, vibrato
                    {
                        v.vib += 5.4f / sr; if (v.vib >= 1.0f) v.vib -= 1.0f;
                        const float vibAmt = 1.0f + 0.0035f * fsin (v.vib) * juce::jmin (1.0f, t * 1.5f);
                        const float dets[4] = { 0.996f, 0.9985f, 1.0018f, 1.004f };
                        float raw = 0.0f;
                        for (int k = 0; k < 4; ++k)
                        {
                            v.pp[(size_t) k] += inc * dets[k] * vibAmt; if (v.pp[(size_t) k] >= 1.0f) v.pp[(size_t) k] -= 1.0f;
                            raw += 2.0f * v.pp[(size_t) k] - 1.0f;
                        }
                        const float a = juce::jmin (0.5f, twoPi * (900.0f + 1800.0f * v.vel + (float) v.freq * 1.5f) / sr);
                        v.lp += a * (raw * 0.25f - v.lp);
                        v.y1 += a * 0.7f * (v.lp - v.y1);
                        s = 0.95f * v.y1;
                        break;
                    }
                    case 10:  // marimba: soft mallet, bar partials
                    {
                        v.pp[1] += inc; if (v.pp[1] >= 1.0f) v.pp[1] -= 1.0f;
                        v.pp[2] += inc * 3.99f; if (v.pp[2] >= 1.0f) v.pp[2] -= 1.0f;
                        v.pp[3] += inc * 9.9f; if (v.pp[3] >= 1.0f) v.pp[3] -= 1.0f;
                        const float d2 = std::exp (-(float) v.age / (0.12f * sr)), d3 = std::exp (-(float) v.age / (0.04f * sr));
                        const float knock = (noiseRng.nextFloat() * 2.0f - 1.0f) * std::exp (-(float) v.age / (0.003f * sr)) * 0.25f * v.vel;
                        v.lp += 0.25f * (knock - v.lp);
                        s = 0.75f * (fsin (v.pp[1]) + 0.35f * d2 * fsin (v.pp[2]) + 0.12f * d3 * fsin (v.pp[3])) + v.lp;
                        break;
                    }
                    case 11:  // brass: saws with a filter that opens as the note swells
                    {
                        v.vib += 5.0f / sr; if (v.vib >= 1.0f) v.vib -= 1.0f;
                        const float vibAmt = 1.0f + 0.004f * fsin (v.vib) * juce::jlimit (0.0f, 1.0f, (t - 0.25f) * 2.0f);
                        v.ph += inc * vibAmt; if (v.ph >= 1.0f) v.ph -= 1.0f;
                        v.ph2 += inc * 1.003f * vibAmt; if (v.ph2 >= 1.0f) v.ph2 -= 1.0f;
                        const float raw = ((2.0f * v.ph - 1.0f) + (2.0f * v.ph2 - 1.0f)) * 0.5f;
                        const float open = juce::jmin (1.0f, t * 9.0f);
                        const float a = juce::jmin (0.6f, twoPi * ((350.0f + 3200.0f * open * (0.4f + 0.6f * v.vel)) + (float) v.freq) / sr);
                        v.lp += a * (raw - v.lp);
                        v.y1 += a * (v.lp - v.y1);
                        s = 1.1f * v.y1;
                        break;
                    }
                    case 1:   // guitar string
                    {
                        const int nx = (v.ksPos + 1) % v.ksLen;
                        s = v.ks[(size_t) v.ksPos] * 1.1f;
                        v.ks[(size_t) v.ksPos] = 0.5f * (v.ks[(size_t) v.ksPos] + v.ks[(size_t) nx]) * 0.9965f;
                        v.ksPos = nx;
                        // wooden body: a resonance near 200 Hz (state-variable filter) plus a little air
                        const float bf = 2.0f * std::sin (3.14159f * 200.0f / sr);
                        v.y2 += bf * v.y1;
                        const float hi = s - v.y2 - 0.16f * v.y1;
                        v.y1 += bf * hi;
                        s = s * 0.75f + v.y1 * 0.9f;
                        break;
                    }
                    case 2:   // synth lead: two detuned saws, low-passed
                    {
                        v.ph += inc; if (v.ph >= 1.0f) v.ph -= 1.0f;
                        v.ph2 += inc * 1.006f; if (v.ph2 >= 1.0f) v.ph2 -= 1.0f;
                        const float raw = ((2.0f * v.ph - 1.0f) + (2.0f * v.ph2 - 1.0f)) * 0.5f;
                        const float a = juce::jmin (0.9f, twoPi * (1400.0f + 3200.0f * v.vel) / sr);
                        v.lp += a * (raw - v.lp);
                        s = v.lp * 0.8f;
                        break;
                    }
                    case 3:   // pluck: saw with a closing filter
                    {
                        v.ph += inc; if (v.ph >= 1.0f) v.ph -= 1.0f;
                        const float raw = 2.0f * v.ph - 1.0f;
                        const float a = juce::jmin (0.9f, twoPi * (300.0f + 5200.0f * decG) / sr);
                        v.lp += a * (raw - v.lp);
                        s = v.lp;
                        break;
                    }
                    case 4:   // bell: simple FM
                    {
                        v.ph += inc; if (v.ph >= 1.0f) v.ph -= 1.0f;
                        v.ph2 += inc * 3.5f; if (v.ph2 >= 1.0f) v.ph2 -= 1.0f;
                        const float mod = std::sin (v.ph2 * twoPi) * (0.4f + 2.6f * decG);
                        s = 0.7f * std::sin (v.ph * twoPi + mod);
                        break;
                    }
                    case 5:   // bass: sine with a little harmonic, softly saturated
                    {
                        v.ph += inc; if (v.ph >= 1.0f) v.ph -= 1.0f;
                        const float p = v.ph * twoPi;
                        s = std::tanh (1.6f * (std::sin (p) + 0.35f * std::sin (2.0f * p))) * 0.75f;
                        break;
                    }
                    case 6:   // pad: three detuned saws, low-passed
                    {
                        v.ph += inc * 0.994f; if (v.ph >= 1.0f) v.ph -= 1.0f;
                        v.ph2 += inc; if (v.ph2 >= 1.0f) v.ph2 -= 1.0f;
                        v.ph3 += inc * 1.006f; if (v.ph3 >= 1.0f) v.ph3 -= 1.0f;
                        const float raw = ((2.0f * v.ph - 1.0f) + (2.0f * v.ph2 - 1.0f) + (2.0f * v.ph3 - 1.0f)) * 0.33f;
                        const float a = juce::jmin (0.9f, twoPi * 1500.0f / sr);
                        v.lp += a * (raw - v.lp);
                        s = v.lp;
                        break;
                    }
                    default:  // flute: sine with vibrato and a little breath
                    {
                        v.vib += 5.2f / sr; if (v.vib >= 1.0f) v.vib -= 1.0f;
                        const float vibAmt = 0.004f * juce::jmin (1.0f, t * 3.0f);
                        v.ph += inc * (1.0f + vibAmt * std::sin (v.vib * twoPi)); if (v.ph >= 1.0f) v.ph -= 1.0f;
                        const float p = v.ph * twoPi;
                        s = 0.6f * (std::sin (p) + 0.18f * std::sin (2.0f * p) + 0.06f * std::sin (3.0f * p)
                                    + (noiseRng.nextFloat() * 2.0f - 1.0f) * 0.025f);
                        break;
                    }
                }

                const float out = s * amp * gain;
                const float pl = v.chord ? 1.0f : 1.0f - 0.7f * juce::jmax (0.0f, v.pan * 1.8f);
                const float pr = v.chord ? 1.0f : 1.0f + 0.7f * juce::jmin (0.0f, v.pan * 1.8f);
                L[i] += out * pl;
                if (R) R[i] += out * pr;
            }

            if (v.relG < 0.001f || (v.dec < 1.0f && std::pow (v.dec, (float) v.age) < 0.0008f)) v.used = false;
            if (v.age > (int) (sr * 20.0f)) v.used = false;
        }
    };

    int pos = 0, ev = 0;
    while (pos < n)
    {
        while (ev < synthEvCount && synthEv[(size_t) ev].offset <= pos)
        {
            const auto& e = synthEv[(size_t) ev++];
            if (e.on) startVoice (e); else stopVoice (e);
        }
        const int end = ev < synthEvCount ? juce::jmin (n, synthEv[(size_t) ev].offset) : n;
        if (end > pos) renderRange (pos, end);
        pos = juce::jmax (end, pos + (end > pos ? 0 : 1));
        if (end <= pos && ev < synthEvCount && synthEv[(size_t) ev].offset > pos) continue;
    }

    if (R != nullptr)
    {
        const float space = (float) readInt (spaceP) / 100.0f;
        juce::Reverb::Parameters rp;
        rp.roomSize = 0.55f + 0.25f * space;
        rp.damping = 0.5f;
        rp.wetLevel = 0.40f * space;
        rp.dryLevel = 1.0f - 0.25f * space;
        rp.width = 1.0f;
        reverb.setParameters (rp);
        reverb.processStereo (L, R, n);
        reverbWasOn = true;
    }
    for (int i = 0; i < n; ++i)
    {
        L[i] = std::tanh (L[i]);
        if (R) R[i] = std::tanh (R[i]);
    }
    for (int ch = 2; ch < chans; ++ch) buffer.copyFrom (ch, 0, buffer, 0, 0, n);
}

void MelodyRipperProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    if (xml == nullptr) return;

    xml->deleteAllChildElementsWithTagName ("CLIP");
    auto* clip = xml->createNewChildElement ("CLIP");
    {
        juce::SpinLock::ScopedLockType sl (clipLock);
        juce::String s;
        for (int i = 0; i < slotCount; ++i)
            s << slots[(size_t) i].root << "," << slots[(size_t) i].type << ";";
        clip->setAttribute ("melody", notesToString (melody.data(), melodyCount));
        clip->setAttribute ("chordnotes", notesToString (chordNotes.data(), chordNoteCount));
        clip->setAttribute ("slots", s);
        clip->setAttribute ("bars", clipBars);
        juce::String salts;
        for (int i = 0; i < 32; ++i) salts << barSalt[(size_t) i] << ",";
        clip->setAttribute ("barsalt", salts);
    }
    copyXmlToBinary (*xml, destData);
}

void MelodyRipperProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;

    juce::String melodyStr, chordStr, slotsStr, saltsStr;
    int bars = 0;
    bool haveClip = false;
    if (auto* clip = xml->getChildByName ("CLIP"))
    {
        melodyStr = clip->getStringAttribute ("melody");
        chordStr = clip->getStringAttribute ("chordnotes");
        slotsStr = clip->getStringAttribute ("slots");
        bars = clip->getIntAttribute ("bars", 0);
        saltsStr = clip->getStringAttribute ("barsalt");
        haveClip = true;
    }
    xml->deleteAllChildElementsWithTagName ("CLIP");
    apvts.replaceState (juce::ValueTree::fromXml (*xml));

    juce::SpinLock::ScopedLockType sl (clipLock);
    if (haveClip && slotsStr.isNotEmpty())
    {
        juce::StringArray rows;
        rows.addTokens (slotsStr, ";", "");
        rows.removeEmptyStrings();
        slotCount = 0;
        for (auto& row : rows)
        {
            juce::StringArray f;
            f.addTokens (row, ",", "");
            if (f.size() == 2 && slotCount < 8)
            {
                ChordSlot cs;
                cs.root = juce::jlimit (0, 11, f[0].getIntValue());
                cs.type = f[1].getIntValue();
                if (cs.type < 0 || cs.type >= numChordTypes) cs.type = -1;
                cs.mask = maskFor (cs.root, cs.type);
                slots[(size_t) slotCount++] = cs;
            }
        }
        if (slotCount == 0) regenerateProgressionLocked();

        barSalt.fill (0);
        {
            juce::StringArray sv;
            sv.addTokens (saltsStr, ",", "");
            for (int i = 0; i < 32 && i < sv.size(); ++i) barSalt[(size_t) i] = sv[i].getIntValue();
        }
        melodyCount = stringToNotes (melodyStr, melody.data(), (int) melody.size());
        clipBars = juce::jlimit (1, 32, bars > 0 ? bars : slotCount * effectiveBarsPerChord());
        if (chordStr.isNotEmpty())
            chordNoteCount = stringToNotes (chordStr, chordNotes.data(), (int) chordNotes.size());
        else
            rebuildChordNotesLocked();
        ++version;
    }
    else
    {
        regenerateProgressionLocked();
        regenerateMelodyLocked (true);
    }

    lastProgSig = currentProgSig();
    lastLayoutSig = currentLayoutSig();
    lastMelSig = currentMelSig();
    lastChordSig = currentChordSig();
}

juce::AudioProcessorEditor* MelodyRipperProcessor::createEditor()
{
    return new MelodyRipperEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MelodyRipperProcessor();
}
