#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>
#include <cmath>

namespace
{
    // ------------------------------------------------------------------ chords
    struct ChordType { const char* name; const char* longName; int mask; };

    int maskOf (std::initializer_list<int> intervals)
    {
        int m = 0;
        for (int i : intervals) m |= (1 << i);
        return m;
    }

    constexpr int numChordTypes = 9;

    const std::array<ChordType, numChordTypes>& chordTypes()
    {
        static const std::array<ChordType, numChordTypes> types = {{
            { "",     "major",  maskOf ({ 0, 4, 7 }) },
            { "m",    "minor",  maskOf ({ 0, 3, 7 }) },
            { "dim",  "dim",    maskOf ({ 0, 3, 6 }) },
            { "aug",  "aug",    maskOf ({ 0, 4, 8 }) },
            { "sus2", "sus2",   maskOf ({ 0, 2, 7 }) },
            { "sus4", "sus4",   maskOf ({ 0, 5, 7 }) },
            { "7",    "7",      maskOf ({ 0, 4, 7, 10 }) },
            { "maj7", "maj7",   maskOf ({ 0, 4, 7, 11 }) },
            { "m7",   "min7",   maskOf ({ 0, 3, 7, 10 }) },
        }};
        return types;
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

    const char* noteNamesArr[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

    // ------------------------------------------------------------------ scales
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

    // ------------------------------------------------------------------ genres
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

    // ---------------------------------------------------------- progressions
    struct ProgChord { int semi; int type; };
    using Prog = std::array<ProgChord, 4>;

    constexpr int M = 0, m = 1, D7 = 6, M7 = 7, m7 = 8;

    // index = group * 2 + (minor ? 1 : 0); groups: 0 pop-ish, 1 soul-ish, 2 dark
    const std::array<Prog, 4>& progList (int group, bool minor)
    {
        static const std::array<std::array<Prog, 4>, 6> table = {{
            // group 0, major
            {{ Prog {{ {0,M},{7,M},{9,m},{5,M} }},  Prog {{ {9,m},{5,M},{0,M},{7,M} }},
               Prog {{ {0,M},{9,m},{5,M},{7,M} }},  Prog {{ {0,M},{5,M},{9,m},{7,M} }} }},
            // group 0, minor
            {{ Prog {{ {0,m},{8,M},{3,M},{10,M} }}, Prog {{ {0,m},{5,m},{8,M},{7,M} }},
               Prog {{ {0,m},{10,M},{8,M},{10,M} }},Prog {{ {0,m},{8,M},{5,m},{7,M} }} }},
            // group 1, major
            {{ Prog {{ {0,M7},{4,m7},{9,m7},{5,M7} }}, Prog {{ {2,m7},{7,D7},{0,M7},{9,m7} }},
               Prog {{ {5,M7},{4,m7},{2,m7},{0,M7} }}, Prog {{ {0,M7},{5,M7},{4,m7},{9,m7} }} }},
            // group 1, minor
            {{ Prog {{ {0,m7},{5,m7},{10,D7},{3,M7} }}, Prog {{ {0,m7},{8,M7},{5,m7},{7,D7} }},
               Prog {{ {0,m7},{3,M7},{8,M7},{10,D7} }}, Prog {{ {0,m7},{10,D7},{8,M7},{7,D7} }} }},
            // group 2, major
            {{ Prog {{ {0,M},{5,M},{9,m},{7,M} }},  Prog {{ {9,m},{5,M},{0,M},{7,M} }},
               Prog {{ {0,M},{9,m},{5,M},{7,M} }},  Prog {{ {5,M},{0,M},{7,M},{9,m} }} }},
            // group 2, minor
            {{ Prog {{ {0,m},{10,M},{8,M},{10,M} }}, Prog {{ {0,m},{5,m},{10,M},{3,M} }},
               Prog {{ {0,m},{8,M},{10,M},{7,M} }},  Prog {{ {0,m},{10,M},{8,M},{7,M} }} }},
        }};
        return table[(size_t) (juce::jlimit (0, 2, group) * 2 + (minor ? 1 : 0))];
    }

    int readInt (const std::atomic<float>* p) { return (int) std::lround (p->load()); }

}

// ====================================================================== setup
juce::AudioProcessorValueTreeState::ParameterLayout MelodyRipperProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    StringArray genreNames;
    for (const auto& g : genres()) genreNames.add (g.name);

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "genre", 1 }, "Genre", genreNames, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "theme", 1 }, "Color",
                    StringArray { "Ocean", "Purple", "Pink", "Red", "Orange", "Gold", "Green", "Teal", "Mono" }, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "source", 1 }, "Chord source",
                    StringArray { "Played chord", "Progression" }, 1));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "output", 1 }, "Output",
                    StringArray { "Melody only", "Chords only", "Melody + chords" }, 2));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "key", 1 }, "Key", getNoteNames(), 0));

    StringArray scaleNames;
    for (auto* s : scaleNamesArr) scaleNames.add (s);
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "scale", 1 }, "Scale", scaleNames, 0));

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
    if (type < 0 || type >= numChordTypes) return juce::String (noteNamesArr[juce::jlimit (0, 11, root)]) + "?";
    return juce::String (noteNamesArr[juce::jlimit (0, 11, root)]) + chordTypes()[(size_t) type].name;
}

juce::String MelodyRipperProcessor::getGenreTempoText (int genreIndex)
{
    return genres()[(size_t) juce::jlimit (0, numGenres - 1, genreIndex)].tempo;
}

MelodyRipperProcessor::MelodyRipperProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    genreP    = apvts.getRawParameterValue ("genre");
    sourceP   = apvts.getRawParameterValue ("source");
    outputP   = apvts.getRawParameterValue ("output");
    keyP      = apvts.getRawParameterValue ("key");
    scaleP    = apvts.getRawParameterValue ("scale");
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

    chordTypes();
    genres();

    juce::SpinLock::ScopedLockType sl (clipLock);
    regenerateProgressionLocked();
    regenerateMelodyLocked();
    lastProgSig = currentProgSig();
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

std::array<int, 6> MelodyRipperProcessor::currentProgSig() const
{
    return { readInt (genreP), readInt (keyP), readInt (scaleP), readInt (chordsP), readInt (barsP), readInt (progSeedP) };
}

std::array<int, 8> MelodyRipperProcessor::currentMelSig() const
{
    return { readInt (densityP), readInt (leapP), readInt (gateP), readInt (swingP),
             readInt (lowOctP) * 10 + readInt (rangeP), readInt (seedP), readInt (sourceP), readInt (genreP) };
}

int MelodyRipperProcessor::effectiveBarsPerChord() const
{
    int bpc = readInt (barsP) + 1;
    if (slotCount * bpc > 8) bpc = 1;
    return bpc;
}

int MelodyRipperProcessor::getScalePitchClassMask() const
{
    return rotateMask (scaleMask (readInt (scaleP)), readInt (keyP));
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

    std::array<int, 12> candidates {};
    int numCandidates = 0;
    candidates[(size_t) numCandidates++] = bass;
    for (int r = 0; r < 12; ++r)
        if (r != bass && ((heldMask >> r) & 1))
            candidates[(size_t) numCandidates++] = r;

    const auto& types = chordTypes();
    for (int c = 0; c < numCandidates; ++c)
    {
        const int r = candidates[(size_t) c];
        int rel = 0;
        for (int i = 0; i < 12; ++i)
            if ((heldMask >> ((r + i) % 12)) & 1) rel |= (1 << i);

        for (size_t t = 0; t < types.size(); ++t)
            if (types[t].mask == rel)
            {
                chordRoot = r;
                chordType = (int) t;
                return;
            }
    }
}

juce::String MelodyRipperProcessor::getChordText() const
{
    const int r = chordRoot.load();
    const int t = chordType.load();
    if (r >= 0 && t >= 0) return chordName (r, t);
    if (heldCountShown.load() > 0) return "?";
    return "-";
}

// ============================================================== generation
void MelodyRipperProcessor::regenerateProgressionLocked()
{
    const int gi = juce::jlimit (0, numGenres - 1, readInt (genreP));
    const int key = readInt (keyP);
    const int sc = readInt (scaleP);
    const int count = juce::jlimit (1, 8, readInt (chordsP) + 1);
    const Genre& g = genres()[(size_t) gi];
    const auto& list = progList (g.group, isMinorScale (sc));

    juce::Random rng ((juce::int64) readInt (progSeedP) * 7919LL + gi * 101 + key * 13 + sc);
    const int a = rng.nextInt (4);
    int b = rng.nextInt (4);
    if (b == a) b = (a + 1) % 4;

    slotCount = count;
    for (int i = 0; i < count; ++i)
    {
        const Prog& pr = (i < 4) ? list[(size_t) a] : list[(size_t) b];
        const ProgChord& pc = pr[(size_t) (i % 4)];
        ChordSlot s;
        s.root = (key + pc.semi) % 12;
        s.type = pc.type;
        s.mask = maskFor (s.root, s.type);
        slots[(size_t) i] = s;
    }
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

    for (int i = 0; i < n; ++i)
    {
        const ChordSlot& s = act[(size_t) i];
        for (int k = 0; k < 12; ++k)
            if ((s.mask >> ((s.root + k) % 12)) & 1)
            {
                if (chordNoteCount >= (int) chordNotes.size()) return;
                Note nt;
                nt.pitch = 48 + s.root + k;
                nt.start = i * bpc * 4.0;
                nt.length = bpc * 4.0 - 0.02;
                nt.velocity = 85;
                chordNotes[(size_t) chordNoteCount++] = nt;
            }
    }
}

void MelodyRipperProcessor::regenerateMelodyLocked()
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

    clipBars = juce::jmax (1, n * bpc);
    rebuildChordNotesLocked();
    ++version;
    if (n == 0) return;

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

        // Rhythm for this bar (comes from the genre's groove)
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

        // Pitches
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

    // Note lengths: from each note to the next, scaled by the "note length" setting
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
}

void MelodyRipperProcessor::regenerateIfNeeded()
{
    const auto ps = currentProgSig();
    const auto ms = currentMelSig();

    juce::SpinLock::ScopedLockType sl (clipLock);
    if (ps != lastProgSig)
    {
        lastProgSig = ps;
        lastMelSig = ms;
        regenerateProgressionLocked();
        regenerateMelodyLocked();
    }
    else if (ms != lastMelSig)
    {
        lastMelSig = ms;
        regenerateMelodyLocked();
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

void MelodyRipperProcessor::setChord (int slot, int root, int type)
{
    juce::SpinLock::ScopedLockType sl (clipLock);
    if (slot < 0 || slot >= slotCount) return;
    ChordSlot s;
    s.root = juce::jlimit (0, 11, root);
    s.type = juce::jlimit (0, numChordTypes - 1, type);
    s.mask = maskFor (s.root, s.type);
    slots[(size_t) slot] = s;
    regenerateMelodyLocked();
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
            regenerateMelodyLocked();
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

    int outMode = live ? 0 : readInt (outputP);   // 0 melody, 1 chords, 2 both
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

    // Transport jumped? End stale notes right away.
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
void MelodyRipperProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    if (xml == nullptr) return;

    xml->deleteAllChildElementsWithTagName ("CLIP");
    auto* clip = xml->createNewChildElement ("CLIP");
    {
        juce::SpinLock::ScopedLockType sl (clipLock);
        juce::String m, s;
        for (int i = 0; i < melodyCount; ++i)
        {
            const auto& n = melody[(size_t) i];
            m << n.pitch << "," << juce::String (n.start, 4) << "," << juce::String (n.length, 4) << "," << n.velocity << ";";
        }
        for (int i = 0; i < slotCount; ++i)
            s << slots[(size_t) i].root << "," << slots[(size_t) i].type << ";";
        clip->setAttribute ("melody", m);
        clip->setAttribute ("slots", s);
        clip->setAttribute ("bars", clipBars);
    }
    copyXmlToBinary (*xml, destData);
}

void MelodyRipperProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;

    juce::String melodyStr, slotsStr;
    int bars = 0;
    bool haveClip = false;
    if (auto* clip = xml->getChildByName ("CLIP"))
    {
        melodyStr = clip->getStringAttribute ("melody");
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
                cs.type = juce::jlimit (0, numChordTypes - 1, f[1].getIntValue());
                cs.mask = maskFor (cs.root, cs.type);
                slots[(size_t) slotCount++] = cs;
            }
        }
        if (slotCount == 0) { regenerateProgressionLocked(); }

        juce::StringArray notes;
        notes.addTokens (melodyStr, ";", "");
        notes.removeEmptyStrings();
        melodyCount = 0;
        for (auto& row : notes)
        {
            juce::StringArray f;
            f.addTokens (row, ",", "");
            if (f.size() == 4 && melodyCount < (int) melody.size())
            {
                Note nt;
                nt.pitch = juce::jlimit (0, 127, f[0].getIntValue());
                nt.start = f[1].getDoubleValue();
                nt.length = juce::jmax (0.05, f[2].getDoubleValue());
                nt.velocity = juce::jlimit (1, 127, f[3].getIntValue());
                melody[(size_t) melodyCount++] = nt;
            }
        }
        clipBars = juce::jlimit (1, 8, bars > 0 ? bars : slotCount * effectiveBarsPerChord());
        rebuildChordNotesLocked();
        ++version;
    }
    else
    {
        regenerateProgressionLocked();
        regenerateMelodyLocked();
    }

    lastProgSig = currentProgSig();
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
