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

    int scaleMask (int idx)
    {
        static const std::array<int, 8> masks = {{
            maskOf ({ 0, 2, 4, 5, 7, 9, 11 }),   // Major
            maskOf ({ 0, 2, 3, 5, 7, 8, 10 }),   // Minor
            maskOf ({ 0, 2, 3, 5, 7, 9, 10 }),   // Dorian
            maskOf ({ 0, 2, 4, 5, 7, 9, 10 }),   // Mixolydian
            maskOf ({ 0, 2, 4, 7, 9 }),          // Pentatonic Major
            maskOf ({ 0, 3, 5, 7, 10 }),         // Pentatonic Minor
            maskOf ({ 0, 2, 3, 5, 7, 8, 11 }),   // Harmonic Minor
            maskOf ({ 0, 3, 5, 6, 7, 10 }),      // Blues
        }};
        return masks[(size_t) juce::jlimit (0, 7, idx)];
    }

    bool isMinorScale (int idx) { return idx == 1 || idx == 2 || idx == 5 || idx == 6 || idx == 7; }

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
    for (auto* s : scaleNamesArr) scaleNames.add (s);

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

MelodyRipperProcessor::MelodyRipperProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    genreP    = apvts.getRawParameterValue ("genre");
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
}

void MelodyRipperProcessor::prepareToPlay (double sr, int)
{
    sampleRate = sr;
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
    return { readInt (genreP), readInt (keyP), isMinorScale (readInt (scaleP)) ? 1 : 0, readInt (levelP),
             readInt (pickP), readInt (eraP), readInt (chordsP), readInt (progSeedP) };
}

std::array<int, 2> MelodyRipperProcessor::currentLayoutSig() const
{
    return { readInt (barsP), readInt (sourceP) };
}

std::array<int, 9> MelodyRipperProcessor::currentMelSig() const
{
    return { readInt (densityP), readInt (leapP), readInt (gateP), readInt (swingP),
             readInt (lowOctP) * 10 + readInt (rangeP), readInt (seedP), readInt (mlibP),
             readInt (scaleP), readInt (genreP) };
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
    return rotateMask (scaleMask (readInt (scaleP)), readInt (keyP));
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
        for (const auto& b : bankFor (isMinorScale (readInt (scaleP)))) out.add (b.name);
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
    const bool minor = isMinorScale (readInt (scaleP));
    const int level = juce::jlimit (0, 3, readInt (levelP));
    const int era = readInt (eraP);
    const int pick = readInt (pickP);
    const int count = juce::jlimit (1, 8, readInt (chordsP) + 1);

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
    if (s.minor != isMinorScale (readInt (scaleP)))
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

    std::array<int, 16> pitches {};
    for (int i = 0; i < n; ++i)
    {
        const int np = voiceChord (act[(size_t) i], pitches);
        for (int pi = 0; pi < np; ++pi)
        {
            if (chordNoteCount >= (int) chordNotes.size()) return;
            Note nt;
            nt.pitch = juce::jlimit (0, 127, pitches[(size_t) pi]);
            nt.start = i * bpc * 4.0;
            nt.length = bpc * 4.0 - 0.02;
            nt.velocity = 85;
            chordNotes[(size_t) chordNoteCount++] = nt;
        }
    }
}

void MelodyRipperProcessor::rebuildChordNotesForSlotLocked (int slot)
{
    if (slot < 0 || slot >= slotCount) return;
    const int bpc = effectiveBarsPerChord();
    const double t0 = slot * bpc * 4.0, t1 = t0 + bpc * 4.0;

    int w = 0;
    for (int i = 0; i < chordNoteCount; ++i)
    {
        const auto& n = chordNotes[(size_t) i];
        if (n.start >= t0 - 1.0e-6 && n.start < t1 - 1.0e-6) continue;
        chordNotes[(size_t) w++] = n;
    }
    chordNoteCount = w;

    std::array<int, 16> pitches {};
    const int np = voiceChord (slots[(size_t) slot], pitches);
    for (int pi = 0; pi < np; ++pi)
    {
        if (chordNoteCount >= (int) chordNotes.size()) break;
        Note nt;
        nt.pitch = juce::jlimit (0, 127, pitches[(size_t) pi]);
        nt.start = t0;
        nt.length = bpc * 4.0 - 0.02;
        nt.velocity = 85;
        chordNotes[(size_t) chordNoteCount++] = nt;
    }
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

    clipBars = juce::jlimit (1, 8, n * bpc);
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

void MelodyRipperProcessor::generateRandomMelodyLocked (const std::array<ChordSlot, 8>& chords, int bpc)
{
    const int n = clipBars / juce::jmax (1, bpc);
    const Genre& g = genres()[(size_t) juce::jlimit (0, numGenres - 1, readInt (genreP))];
    const int key = readInt (keyP);
    const int sMask = scaleMask (readInt (scaleP));
    const float density = (float) readInt (densityP) / 100.0f;
    const float leapAmt = (float) readInt (leapP) / 100.0f;
    const double gate = (double) readInt (gateP) / 100.0;
    const double swing = (double) readInt (swingP) / 100.0;
    const int low = 12 * readInt (lowOctP);
    const int high = juce::jmin (127, low + 12 * readInt (rangeP) - 1);
    const float repeatAmt = (float) g.repeat / 100.0f;
    const float factor = 0.3f + 1.4f * density;

    juce::uint64 mix = (juce::uint64) readInt (seedP) * 1000003ULL + (juce::uint64) readInt (genreP) * 7919ULL
                     + (juce::uint64) readInt (scaleP) * 131ULL + (juce::uint64) key * 17ULL;
    for (int i = 0; i < n; ++i) mix = mix * 31ULL + (juce::uint64) chords[(size_t) i].mask;
    juce::Random rng ((juce::int64) (mix & 0x7fffffffffffffffULL));

    struct Avail { std::array<int, 48> note {}; std::array<bool, 48> chord {}; int count = 0; };

    auto buildAvail = [&] (int chordMask, Avail& a)
    {
        a.count = 0;
        for (int p = low; p <= high && a.count < 48; ++p)
        {
            const bool inScale = ((sMask >> (((p % 12) - key + 12) % 12)) & 1) != 0;
            const bool inChord = ((chordMask >> (p % 12)) & 1) != 0;
            if (inScale || inChord)
            {
                a.note[(size_t) a.count] = p;
                a.chord[(size_t) a.count] = inChord;
                ++a.count;
            }
        }
    };

    auto nearestIdx = [] (const Avail& a, int pitch)
    {
        int best = 0, bestDist = 1000;
        for (int i = 0; i < a.count; ++i)
        {
            const int d = std::abs (a.note[(size_t) i] - pitch);
            if (d < bestDist) { bestDist = d; best = i; }
        }
        return best;
    };

    auto nearestChordIdx = [] (const Avail& a, int from, int maxDist) -> int
    {
        for (int d = 0; d <= maxDist; ++d)
        {
            if (from - d >= 0 && a.chord[(size_t) (from - d)]) return from - d;
            if (from + d < a.count && a.chord[(size_t) (from + d)]) return from + d;
        }
        return -1;
    };

    struct Onset { double start; int pitch; int vel; };
    std::array<Onset, 160> ons {};
    int numOns = 0;
    std::array<std::array<bool, 16>, 8> barOnsets {};
    int curPitch = -1;
    Avail av;

    for (int bar = 0; bar < clipBars && bar < 8; ++bar)
    {
        const ChordSlot& cs = chords[(size_t) (bar / bpc)];
        buildAvail (cs.mask, av);
        if (av.count == 0) continue;

        if (curPitch < 0)
        {
            const int ci = nearestChordIdx (av, av.count / 2, av.count);
            curPitch = av.note[(size_t) (ci < 0 ? av.count / 2 : ci)];
        }

        auto& on = barOnsets[(size_t) bar];
        if (bar >= 2 && rng.nextFloat() < 0.55f)
            on = barOnsets[(size_t) (bar - 2)];
        else
            for (int s = 0; s < 16; ++s)
            {
                const float p = juce::jlimit (0.0f, 1.0f, g.rhythm[(size_t) s] * factor);
                on[(size_t) s] = rng.nextFloat() < p;
            }
        if (bar == 0) on[0] = true;

        int lastStep = -1;
        for (int s = 0; s < 16; ++s) if (on[(size_t) s]) lastStep = s;
        if (lastStep < 0) { on[0] = true; lastStep = 0; }

        int idx = nearestIdx (av, curPitch);
        int k = 0;
        for (int s = 0; s < 16; ++s)
        {
            if (! on[(size_t) s]) continue;
            if (numOns >= (int) ons.size()) break;

            const bool strong = (s % 8) == 0;
            const bool firstOfBar = (k == 0);

            if (! (bar == 0 && k == 0))
            {
                int dir = rng.nextBool() ? 1 : -1;
                if (idx > (av.count * 3) / 4 && rng.nextFloat() < 0.7f) dir = -1;
                if (idx < av.count / 4       && rng.nextFloat() < 0.7f) dir = 1;

                const float r = rng.nextFloat();
                int move;
                if (r < repeatAmt)                 move = 0;
                else if (r < repeatAmt + leapAmt)  move = dir * (2 + rng.nextInt (3));
                else                               move = dir;
                idx = juce::jlimit (0, av.count - 1, idx + move);
            }

            if (strong || firstOfBar)
            {
                const int c = nearestChordIdx (av, idx, 3);
                if (c >= 0) idx = c;
            }
            if (bar == clipBars - 1 && s == lastStep)
            {
                const int c = nearestChordIdx (av, idx, av.count);
                if (c >= 0) idx = c;
            }

            int vel = strong ? 105 : ((s % 4) == 0 ? 95 : 82);
            vel = juce::jlimit (1, 127, vel + rng.nextInt (9) - 4);

            Onset o;
            o.start = bar * 4.0 + s * 0.25 + ((s & 1) ? swing * 0.12 : 0.0);
            o.pitch = av.note[(size_t) idx];
            o.vel = vel;
            ons[(size_t) numOns++] = o;
            curPitch = o.pitch;
            ++k;
        }
    }

    const double clipEnd = clipBars * 4.0;
    for (int i = 0; i < numOns && melodyCount < (int) melody.size(); ++i)
    {
        const double nextStart = (i + 1 < numOns) ? ons[(size_t) (i + 1)].start : clipEnd;
        const double gap = juce::jmax (0.05, nextStart - ons[(size_t) i].start);

        Note nt;
        nt.pitch = ons[(size_t) i].pitch;
        nt.start = ons[(size_t) i].start;
        nt.length = juce::jlimit (0.1, 2.0, gap * gate);
        nt.velocity = ons[(size_t) i].vel;
        melody[(size_t) melodyCount++] = nt;
    }
}

// Plays one of the library's melody styles over the current chords: the style gives the rhythm and the
// contour (as steps up/down the scale from each chord's root), and the chords decide the actual notes.
void MelodyRipperProcessor::generateTemplateMelodyLocked (const std::array<ChordSlot, 8>& chords, int bpc, int templateIndex)
{
    const MelStyle& st = melStyles()[(size_t) juce::jlimit (0, (int) melStyles().size() - 1, templateIndex)];
    const int key = readInt (keyP);
    const int sMask = scaleMask (readInt (scaleP));
    const float density = (float) readInt (densityP) / 100.0f;
    const float varAmt = (float) readInt (leapP) / 100.0f;
    const double gate = (double) readInt (gateP) / 100.0;
    const double swing = (double) readInt (swingP) / 100.0;
    const int low = 12 * readInt (lowOctP);
    const int high = juce::jmin (127, low + 12 * readInt (rangeP) - 1);
    const int centre = low + (high - low) / 2;
    const int n = clipBars / juce::jmax (1, bpc);

    juce::uint64 mix = (juce::uint64) readInt (seedP) * 1000003ULL + (juce::uint64) readInt (mlibP) * 7919ULL
                     + (juce::uint64) readInt (genreP) * 131ULL + (juce::uint64) readInt (scaleP) * 17ULL
                     + (juce::uint64) key * 31ULL + (juce::uint64) templateIndex * 977ULL;
    for (int i = 0; i < n; ++i) mix = mix * 31ULL + (juce::uint64) chords[(size_t) i].mask;
    juce::Random rng ((juce::int64) (mix & 0x7fffffffffffffffULL));

    std::array<int, 96> ladder {};
    int ladderCount = 0;

    for (int bar = 0; bar < clipBars && bar < 8; ++bar)
    {
        const ChordSlot& cs = chords[(size_t) (bar / bpc)];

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
                const float dropP = juce::jmax (0.0f, 0.6f - density) / 0.6f * 0.55f;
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
            if (density > 0.7f && len16 >= 4 && ! isLast && rng.nextFloat() < (density - 0.7f) * 1.6f)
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
}

void MelodyRipperProcessor::resetPicks (bool progression, bool melodyToo)
{
    if (progression) setParamValue ("pick", 0.0f);
    if (melodyToo)   setParamValue ("mlib", 0.0f);
}

void MelodyRipperProcessor::setPick (bool melodyPick, int value)
{
    setParamValue (melodyPick ? "mlib" : "pick", (float) juce::jlimit (0, 63, value));
}

void MelodyRipperProcessor::regenerateIfNeeded()
{
    if (syncSongParams()) return;   // a setting was adjusted to match the chosen song; carry on next tick

    const auto ps = currentProgSig();
    const auto ls = currentLayoutSig();
    const auto ms = currentMelSig();

    juce::SpinLock::ScopedLockType sl (clipLock);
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
                midi.addEvent (juce::MidiMessage::noteOff (1, a.pitch), 0);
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
    if (! playing) freeRunPpq = ppqEnd;
    running = true;

    const double eps = 1.0e-7;
    auto offsetOf = [&] (double ppq)
    {
        return juce::jlimit (0, numSamples - 1, (int) ((ppq - ppqStart) / ppqPerSample));
    };

    const int outMode = live ? 0 : readInt (outputP);   // 0 melody, 1 chords, 2 both
    double loopBeats = 4.0;

    auto startNote = [&] (const Note& nt, double t)
    {
        const int pitch = juce::jlimit (0, 127, nt.pitch);
        const int off = offsetOf (t);

        for (auto& a : active)
            if (a.used && a.pitch == pitch)
            {
                midi.addEvent (juce::MidiMessage::noteOff (1, pitch), off);
                a.used = false;
            }

        for (auto& a : active)
            if (! a.used)
            {
                midi.addEvent (juce::MidiMessage::noteOn (1, pitch, (juce::uint8) juce::jlimit (1, 127, nt.velocity)), off);
                a.used = true;
                a.pitch = pitch;
                a.offPpq = t + juce::jmax (0.05, nt.length);
                return;
            }
    };

    auto scan = [&] (const Note* notes, int count)
    {
        for (int i = 0; i < count; ++i)
        {
            const Note& nt = notes[i];
            const double k0 = std::floor ((ppqStart - nt.start) / loopBeats);
            for (int k = 0; k < 2; ++k)
            {
                const double t = (k0 + k) * loopBeats + nt.start;
                if (t >= ppqStart - eps && t < ppqEnd - eps)
                    startNote (nt, t);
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

            if (outMode == 0 || outMode == 2) scan (melody.data(), melodyCount);
            if (outMode == 1 || outMode == 2) scan (chordNotes.data(), chordNoteCount);
        }
    }

    for (auto& a : active)
        if (a.used && a.offPpq < ppqEnd - eps)
        {
            midi.addEvent (juce::MidiMessage::noteOff (1, a.pitch), offsetOf (juce::jmax (a.offPpq, ppqStart)));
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
    }
    copyXmlToBinary (*xml, destData);
}

void MelodyRipperProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;

    juce::String melodyStr, chordStr, slotsStr;
    int bars = 0;
    bool haveClip = false;
    if (auto* clip = xml->getChildByName ("CLIP"))
    {
        melodyStr = clip->getStringAttribute ("melody");
        chordStr = clip->getStringAttribute ("chordnotes");
        slotsStr = clip->getStringAttribute ("slots");
        bars = clip->getIntAttribute ("bars", 0);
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

        melodyCount = stringToNotes (melodyStr, melody.data(), (int) melody.size());
        clipBars = juce::jlimit (1, 8, bars > 0 ? bars : slotCount * effectiveBarsPerChord());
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
}

juce::AudioProcessorEditor* MelodyRipperProcessor::createEditor()
{
    return new MelodyRipperEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MelodyRipperProcessor();
}
