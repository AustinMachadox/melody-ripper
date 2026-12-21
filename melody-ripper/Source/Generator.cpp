#include "Generator.h"
#include "Guitar.h"
#include <algorithm>
#include <cmath>
#include <climits>
#include <cstring>

namespace
{
enum { GR = 1, HH = 2, RB = 4, PO = 8, JZ = 16, GO = 32, BL = 64, RK = 128, EL = 256, LA = 512, CI = 1024, LF = 2048, CL = 4096, OD = 8192 };

// Small hash-based random source: any (stream, index) pair gives a fixed number, so turning
// one knob never reshuffles what the others decided.
struct Dice
{
    juce::uint64 seed;
    float operator() (int a, int b, int c) const
    {
        juce::uint64 x = seed + (juce::uint64) (juce::uint32) a * 0x9E3779B97F4A7C15ULL
                              + (juce::uint64) (juce::uint32) b * 0xC2B2AE3D27D4EB4FULL
                              + (juce::uint64) (juce::uint32) c * 0x165667B19E3779F9ULL;
        x ^= x >> 33; x *= 0xff51afd7ed558ccdULL; x ^= x >> 33; x *= 0xc4ceb9fe1a85ec53ULL; x ^= x >> 33;
        return (float) ((double) (x >> 11) * (1.0 / 9007199254740992.0));
    }
};

struct Avail
{
    std::array<int, 64> note {};
    std::array<bool, 64> chord {};
    int count = 0;

    void build (int scaleMask, int key, int chordMask, int low, int high)
    {
        // A chord may borrow notes from outside the scale. Where it does, drop the scale notes
        // that would grind against them (B natural in a V chord pushes out B flat, and so on).
        const int sc = theory::rotateMask (scaleMask, key);
        const int foreign = chordMask & ~sc;
        const int clash = (theory::rotateMask (foreign, 1) | theory::rotateMask (foreign, 11)) & ~chordMask;
        const int pool = (sc & ~clash) | chordMask;
        count = 0;
        for (int p = low; p <= high && count < 64; ++p)
            if ((pool >> (p % 12)) & 1)
            {
                note[(size_t) count] = p;
                chord[(size_t) count] = ((chordMask >> (p % 12)) & 1) != 0;
                ++count;
            }
    }
    int nearest (int pitch) const
    {
        int best = 0, bd = 999;
        for (int i = 0; i < count; ++i) { const int d = std::abs (note[(size_t) i] - pitch); if (d < bd) { bd = d; best = i; } }
        return best;
    }
    int nearestChord (int from, int maxDist, int dir = 1) const
    {
        for (int d = 0; d <= maxDist; ++d)
            for (int s : { dir, -dir })
            {
                const int i = from + d * s;
                if (i >= 0 && i < count && chord[(size_t) i]) return i;
            }
        return -1;
    }
};
}

const juce::StringArray& chordStyles()
{
    static const juce::StringArray s { "Held", "Strum", "Pulse", "Offbeat", "Stabs", "3-3-2", "Up", "Up-down", "Down", "Broken", "Guitar", "Shuffle", "Reggaeton", "Bossa nova", "Country", "Funk", "Travis picking" };
    return s;
}

const std::vector<Genre>& genres()
{
    //                                     scl den lep gat swg rep hum oct rng sty  tags          rich sty trip sw8
    static const std::vector<Genre> g =
    {
        { "Pop",        "100-125 BPM",      0, 60, 25, 80,  0, 75, 15, 5, 2, 12, PO|GR,          0, 0, .00f, false, {{ 1,.15f,.5f,.15f, .8f,.15f,.5f,.25f, .9f,.15f,.5f,.15f, .8f,.2f,.55f,.3f }} },
        { "Hip hop",    "80-95 BPM",        5, 45, 20, 60, 12, 80, 30, 5, 2, 25, HH|RB,          1, 0, .05f, false, {{ 1,0,.2f,.35f, .3f,0,.5f,0, .8f,0,.25f,.4f, .3f,0,.55f,.2f }} },
        { "Trap",       "130-170 BPM",      1, 45, 20, 50,  0, 88,  8, 5, 2, 30, HH|CI,          0, 0, .30f, false, {{ 1,0,0,.35f, 0,0,.55f,0, .75f,0,0,.35f, .3f,.2f,.2f,.5f }} },
        { "R&B",        "60-90 BPM",        2, 55, 30, 95, 10, 60, 35, 5, 2,  8, RB,             2, 1, .12f, false, {{ 1,.2f,.3f,.5f, .35f,.2f,.55f,.3f, .7f,.25f,.4f,.5f, .3f,.3f,.6f,.4f }} },
        { "Reggaeton",  "90-100 BPM",       1, 55, 20, 55,  0, 85, 10, 5, 2, 15, LA,             0, 5, .00f, false, {{ 1,0,.2f,.9f, 0,.2f,.85f,0, .7f,0,.2f,.9f, 0,.2f,.85f,.1f }} },
        { "Lo-fi",      "70-90 BPM",        2, 40, 18, 85, 18, 65, 45, 5, 2, 12, LF|JZ,          2, 1, .05f, false, {{ 1,0,.25f,0, .4f,0,.45f,.2f, .8f,0,.3f,0, .4f,.15f,.5f,.2f }} },
        { "EDM",        "120-130 BPM",      1, 65, 30, 70,  0, 90,  0, 5, 2, 20, EL|PO,          0, 0, .00f, false, {{ 1,0,.6f,0, .9f,0,.6f,.1f, .95f,0,.6f,0, .9f,.1f,.6f,.3f }} },
        { "Afrobeats",  "95-115 BPM",       4, 55, 25, 60,  6, 80, 20, 5, 2, 12, LA|PO,          1, 5, .00f, false, {{ 1,0,.25f,.8f, .3f,.2f,.75f,0, .6f,0,.3f,.8f, .3f,.2f,.7f,.35f }} },
        { "Drill",      "138-145 BPM",      6, 45, 35, 45,  0, 82,  8, 5, 2, 18, HH|CI,          0, 0, .45f, false, {{ 1,0,0,.6f, 0,0,.7f,0, 0,.3f,.5f,0, .6f,0,.2f,.4f }} },
        { "Boom bap",   "85-95 BPM",        5, 48, 25, 65, 24, 80, 35, 5, 2, 18, HH|JZ,          2, 4, .08f, false, {{ 1,0,.35f,.4f, .3f,0,.6f,.2f, .5f,.2f,.6f,0, .5f,0,.4f,.4f }} },
        { "Plugg",      "140-160 BPM",      0, 45, 30, 75,  0, 78, 12, 5, 2, 15, LF|RB,          2, 0, .10f, false, {{ 1,0,.4f,0, .3f,0,.7f,0, .4f,0,.6f,0, .5f,0,.4f,.1f }} },
        { "Jersey club","130-140 BPM",      1, 58, 25, 50,  0, 88,  5, 5, 2, 22, EL|RB,          1, 4, .00f, false, {{ 1,0,0,0, .8f,0,0,.3f, .8f,0,0,.7f, 0,0,.8f,0 }} },
        { "House",      "120-128 BPM",      2, 50, 22, 55,  6, 88,  5, 5, 2, 22, EL|JZ,          1, 3, .00f, false, {{ .8f,0,.6f,.2f, .2f,0,.8f,.2f, .3f,.4f,.6f,0, .3f,.2f,.8f,0 }} },
        { "Synthwave",  "85-115 BPM",       1, 50, 28, 90,  0, 78,  5, 5, 2, 10, EL|CI,          0, 6, .00f, false, {{ 1,0,.4f,0, .5f,0,.5f,0, .8f,0,.4f,0, .5f,0,.5f,0 }} },
        { "Neo-soul",   "70-95 BPM",        2, 60, 35, 85, 20, 55, 50, 5, 2,  8, RB|JZ,          3, 1, .18f, false, {{ 1,.3f,.3f,.5f, .3f,.4f,.5f,.4f, .5f,.3f,.5f,.5f, .3f,.4f,.6f,.4f }} },
        { "Gospel",     "65-120 BPM",       0, 58, 25, 90, 10, 60, 30, 5, 2, 10, GO,             2, 0, .20f, false, {{ 1,.1f,.4f,.2f, .7f,.1f,.5f,.3f, .8f,.1f,.5f,.2f, .6f,.2f,.6f,.4f }} },
        { "Jazz",       "110-200 BPM",     44, 70, 35, 85, 60, 35, 35, 5, 2,  5, JZ,             2, 4, .22f, true,  {{ .7f,0,.8f,0, .7f,0,.85f,0, .7f,0,.8f,0, .7f,0,.85f,0 }} },
        { "Blues",      "70-130 BPM",       7, 50, 25, 80, 60, 78, 35, 5, 2, 15, BL,             1, 2, .25f, true,  {{ .8f,0,.5f,0, .7f,0,.7f,0, .5f,0,.6f,0, .4f,0,.4f,0 }} },
        { "Rock",       "100-150 BPM",      5, 55, 25, 75,  0, 82, 12, 5, 2, 15, RK,             0, 0, .00f, false, {{ 1,0,.6f,0, .7f,0,.7f,0, .7f,0,.6f,0, .7f,0,.6f,.15f }} },
        { "Country",    "80-120 BPM",       4, 56, 30, 70,  0, 80, 22, 5, 2, 30, PO|RK,          0, 1, .00f, false, {{ 1,0,.3f,.5f, .7f,0,.5f,.35f, .85f,0,.35f,.5f, .6f,0,.5f,.55f }} },
        { "Latin pop",  "90-130 BPM",       6, 60, 28, 65,  0, 80, 15, 5, 2, 12, LA|PO,          1, 5, .05f, false, {{ 1,0,.3f,.7f, .2f,0,.8f,.1f, .4f,0,.8f,0, .7f,0,.4f,.2f }} },
        { "Dancehall",  "90-110 BPM",       1, 50, 20, 50,  0, 86, 10, 5, 2, 20, LA|HH,          0, 5, .00f, false, {{ 1,0,0,.8f, .2f,0,.8f,0, .5f,0,0,.8f, .2f,0,.7f,0 }} },
        { "Cinematic",  "60-120 BPM",       1, 35, 35,100,  0, 85, 20, 5, 2,  8, CI|CL,          0, 0, .10f, false, {{ 1,0,.1f,0, .5f,0,.2f,0, .8f,0,.1f,0, .5f,0,.3f,0 }} },
        { "Experimental","Any tempo",      10, 55, 55, 70,  0, 45, 30, 4, 3,  5, OD|JZ|CI,       1, 7, .25f, false, {{ .8f,.3f,.3f,.5f, .3f,.4f,.4f,.3f, .5f,.4f,.3f,.4f, .4f,.3f,.5f,.4f }} },
        { "Phonk",       "130-150 BPM",      8, 34, 15, 55,  0, 85, 10, 5, 2, 35, HH|CI,          0, 4, .12f, false, {{ 1,0,0,.4f, 0,0,.6f,0, .9f,0,0,.5f, 0,.2f,.55f,0 }} },
        { "Rage",        "140-155 BPM",      1, 58, 35, 45,  0, 80,  5, 5, 2, 10, EL|CI,          0, 6, .22f, false, {{ 1,.3f,.6f,.3f, .8f,.3f,.6f,.4f, .9f,.3f,.6f,.3f, .7f,.35f,.6f,.45f }} },
        { "Cloud rap",   "120-150 BPM",      2, 35, 20, 95,  0, 65, 30, 5, 2, 12, LF|CI,          2, 0, .05f, false, {{ 1,0,0,0, .35f,0,.4f,0, .7f,0,0,0, .3f,0,.4f,0 }} },
        { "G-funk",      "85-100 BPM",       2, 50, 20, 70, 28, 80, 25, 5, 2, 15, HH|JZ,          2, 15, .05f, false, {{ 1,0,.3f,.5f, .4f,0,.7f,.2f, .8f,0,.3f,.5f, .3f,.3f,.6f,.3f }} },
        { "Soul sample", "85-98 BPM",        0, 50, 25, 85, 30, 70, 35, 5, 2, 12, RB|GO|HH,      2, 4, .05f, false, {{ 1,0,.25f,.4f, .5f,0,.55f,.3f, .8f,0,.3f,.45f, .4f,0,.5f,.4f }} },
        { "Melodic trap","135-160 BPM",      1, 55, 30, 72,  0, 82,  8, 5, 2, 15, HH|CI|EL,       1, 0, .30f, false, {{ 1,0,.3f,.4f, .5f,0,.6f,.2f, .8f,0,.3f,.4f, .4f,.2f,.6f,.4f }} },
        { "Amapiano",    "108-115 BPM",      2, 45, 25, 65,  0, 80, 25, 5, 2, 15, JZ|RB,          2, 4, .05f, false, {{ 1,0,0,.6f, 0,0,.8f,0, .5f,0,0,.7f, 0,.3f,.6f,0 }} },
        { "Trap soul",   "65-80 BPM",        1, 45, 25, 90, 10, 65, 30, 5, 2, 10, RB|HH,          2, 1, .20f, false, {{ 1,.15f,.3f,.45f, .4f,.2f,.55f,.3f, .7f,.2f,.4f,.5f, .3f,.3f,.55f,.4f }} },
    };
    return g;
}

// ===================================================================== melody
// What each kind of player does: a comfortable span of notes, and how busy, leapy and short its lines are.
namespace
{
struct Player { int lo, hi; float density, leap, gate, repeat; };
const Player& playerFor (int instrument)
{
    //                                    lo  hi  dens  leap  gate  repeat
    static const Player p[] = { { 0, 127, 1.00f,  0.00f, 1.00f,  0.00f },    // anything
                                { 48,  84, 1.00f,  0.00f, 1.00f,  0.00f },    // piano
                                { 52,  79, 1.00f, -0.05f, 0.80f,  0.10f },    // guitar
                                { 60,  91, 1.10f,  0.10f, 1.10f,  0.05f },    // synth lead
                                { 60,  88, 1.15f,  0.05f, 0.55f,  0.00f },    // pluck
                                { 72, 100, 0.70f,  0.10f, 1.30f,  0.00f },    // bells
                                { 28,  55, 0.60f, -0.10f, 0.90f,  0.15f },    // bass
                                { 55,  84, 0.50f, -0.10f, 1.25f,  0.00f },    // strings
                                { 67,  96, 0.80f, -0.05f, 1.00f,  0.00f } };  // flute
    return p[juce::jlimit (0, 8, instrument)];
}
}

// How each family of music wants its melody to behave. The hip-hop family keeps to short loops that sit still, with room to breathe;
// everything else is freer. Loop: the idea repeats as a hook. Span: the widest the tune strays, in semitones, when the range is two octaves.
namespace
{
struct Style { const char* name; float sparse; int span; bool loop; float momentum; float lay; bool penta, call, run; };
// sparse: how much of the genre's rhythm is used. span: the widest the tune strays. loop: one idea, repeated as a hook. lay: how far behind the beat it sits, in beats.
// penta: keep to the five-note scale (no 2nd or flat 6th in minor, no 4th or 7th in major) unless a chord needs them. call: a phrase, a gap, an answer. run: a quick run into the end of a phrase.
const Style& styleFor (const char* genre)
{
    static const Style table[] = {
        //  name            sparse span loop  mom   lay   penta call  run
        { "Pop",            0.78f, 14, true,  0.30f, 0.00f, false, false, false },
        { "Hip hop",        0.70f, 10, true,  0.35f, 0.03f, true,  false, false },
        { "Trap",           0.60f,  9, true,  0.35f, 0.00f, true,  false, false },
        { "R&B",            0.70f, 14, false, 0.35f, 0.04f, false, false, true  },
        { "Reggaeton",      0.64f,  9, true,  0.30f, 0.00f, true,  false, false },
        { "Lo-fi",          0.66f, 10, true,  0.30f, 0.05f, true,  false, false },
        { "EDM",            0.66f, 12, true,  0.28f, 0.00f, false, false, false },
        { "Afrobeats",      0.78f, 12, true,  0.30f, 0.02f, true,  true,  false },
        { "Drill",          0.58f,  8, true,  0.35f, 0.00f, true,  false, false },
        { "Boom bap",       0.70f, 11, true,  0.30f, 0.04f, true,  false, false },
        { "Plugg",          0.62f,  9, true,  0.35f, 0.00f, true,  false, false },
        { "Jersey club",    0.82f, 10, true,  0.30f, 0.00f, false, false, false },
        { "House",          0.72f, 12, true,  0.30f, 0.00f, false, false, false },
        { "Synthwave",      0.80f, 12, true,  0.30f, 0.00f, false, false, false },
        { "Neo-soul",       0.64f, 14, false, 0.35f, 0.06f, false, false, true  },
        { "Gospel",         0.84f, 14, false, 0.30f, 0.02f, true,  true,  true  },
        { "Jazz",           0.90f, 0,  false, 0.30f, 0.02f, false, false, false },
        { "Blues",          0.70f, 14, false, 0.30f, 0.03f, true,  true,  false },
        { "Rock",           0.82f, 12, true,  0.30f, 0.00f, true,  false, false },
        { "Country",        0.80f, 11, true,  0.15f, 0.00f, true,  true,  false },
        { "Latin pop",      0.80f, 13, true,  0.30f, 0.00f, false, false, false },
        { "Dancehall",      0.70f, 10, true,  0.30f, 0.00f, true,  false, false },
        { "Cinematic",      0.80f, 14, false, 0.40f, 0.00f, false, false, false },
        { "Phonk",          0.48f,  7, true,  0.20f, 0.00f, false, false, false },
        { "Rage",           0.78f, 12, true,  0.30f, 0.00f, false, false, false },
        { "Cloud rap",      0.50f, 10, true,  0.30f, 0.05f, false, false, false },
        { "G-funk",         0.70f,  9, true,  0.30f, 0.04f, true,  true,  false },
        { "Soul sample",    0.72f, 12, true,  0.30f, 0.04f, false, true,  false },
        { "Melodic trap",   0.70f, 12, true,  0.30f, 0.00f, false, false, true  },
        { "Amapiano",       0.62f, 11, true,  0.25f, 0.00f, true,  true,  false },
        { "Trap soul",      0.66f, 12, false, 0.35f, 0.05f, false, false, true  } };
    static const Style open { "", 0.88f, 0, false, 0.30f, 0.0f, false, false, false };
    for (const auto& t : table) if (std::strcmp (t.name, genre) == 0) return t;
    return open;
}
}

// The little extras each genre likes. flair: how often a run or flourish turns up when Runs is on Auto. kind: 0 quick scale runs, 1 bell trills and turns, 2 both.
// arp: how often the tune hops to the next chord note instead of stepping, the way a pluck or an arpeggio does.
namespace
{
struct Flavor { const char* name; float flair; int kind; float arp; };
const Flavor& flavorFor (const char* genre)
{
    static const Flavor table[] = {
        { "Pop", 0.14f, 0, 0.10f },      { "Hip hop", 0.12f, 2, 0.00f },   { "Trap", 0.12f, 1, 0.00f },     { "R&B", 0.50f, 0, 0.00f },
        { "Reggaeton", 0.12f, 0, 0.10f }, { "Lo-fi", 0.20f, 0, 0.00f },     { "EDM", 0.16f, 0, 0.35f },      { "Afrobeats", 0.16f, 0, 0.08f },
        { "Drill", 0.24f, 1, 0.00f },    { "Boom bap", 0.10f, 0, 0.00f },  { "Plugg", 0.18f, 1, 0.12f },    { "Jersey club", 0.12f, 1, 0.20f },
        { "House", 0.14f, 0, 0.30f },    { "Synthwave", 0.14f, 0, 0.35f }, { "Neo-soul", 0.55f, 0, 0.00f }, { "Gospel", 0.50f, 0, 0.00f },
        { "Jazz", 0.42f, 0, 0.20f },     { "Blues", 0.34f, 0, 0.00f },     { "Rock", 0.28f, 0, 0.00f },     { "Country", 0.18f, 0, 0.08f },
        { "Latin pop", 0.20f, 0, 0.12f }, { "Dancehall", 0.14f, 0, 0.00f }, { "Cinematic", 0.16f, 0, 0.15f },
        { "Phonk", 0.10f, 1, 0.00f }, { "Rage", 0.16f, 0, 0.30f }, { "Cloud rap", 0.12f, 1, 0.00f }, { "G-funk", 0.18f, 0, 0.00f },
        { "Soul sample", 0.22f, 0, 0.00f }, { "Melodic trap", 0.18f, 2, 0.10f }, { "Amapiano", 0.12f, 0, 0.00f }, { "Trap soul", 0.40f, 0, 0.00f } };
    static const Flavor open { "", 0.20f, 0, 0.0f };
    for (const auto& t : table) if (std::strcmp (t.name, genre) == 0) return t;
    return open;
}
}

// What each mood does to the tune itself, on top of how busy it is: which way it leans, how much it breathes, whether each phrase sighs down or lifts at its end.
// arc: -1 any, 0 an arch, 1 a climb, 2 a fall, 3 level. up: a push towards rising notes. keep: a push towards keeping on in the same direction.
namespace
{
struct MoodShape { float sparse, up, keep; int arc; int end; };        // end: -1 each phrase sighs down, 0 free, 1 each phrase lifts
const MoodShape& moodShape (int mood)
{
    static const MoodShape m[] = {
        { 1.00f,  0.00f, 0.00f, -1,  0 },     // natural
        { 1.05f,  0.12f, 0.00f,  1,  1 },     // happy: bright, climbing
        { 0.92f, -0.02f, 0.10f, -1, -1 },     // soulful: loose, leaning, sighing
        { 0.95f,  0.00f, 0.00f,  0,  0 },     // dramatic: one big arch
        { 0.78f,  0.02f, 0.15f,  3, -1 },     // dreamy: level, floating
        { 0.82f, -0.16f, 0.10f,  2, -1 },     // dark: low, falling, heavy
        { 0.95f,  0.14f, 0.05f,  1,  1 },     // hopeful: rising, lifting
        { 1.10f,  0.04f, -0.05f, -1, 0 },     // playful: bouncing
        { 0.72f,  0.00f, 0.15f,  3, -1 },     // calm: level, few notes
        { 1.00f, -0.06f, -0.10f, -1, 0 },     // tense: restless
        { 0.88f, -0.06f, 0.10f,  2, -1 },     // nostalgic: familiar, gently falling
        { 0.90f,  0.10f, 0.15f,  1,  1 } };   // epic: broad and rising
    return m[juce::jlimit (0, 11, mood)];
}
}

static void generateMelodyOnce (const GenSettings& given, Clip& clip)
{
    clip.numMelody = 0;
    if (clip.numProg == 0) return;

    GenSettings s = given;
    const Player& player = playerFor (s.instrument);
    if (s.instrument > 0)
    {
        s.density = juce::jlimit (0.0f, 1.0f, s.density * player.density);
        s.leap    = juce::jlimit (0.0f, 1.0f, s.leap + player.leap);
        s.gate    = juce::jlimit (0.1f, 1.0f, s.gate * player.gate);
        s.repeat  = juce::jlimit (0.0f, 1.0f, s.repeat + player.repeat);
    }

    const auto& gs = genres();
    const Genre& g = gs[(size_t) juce::jlimit (0, (int) gs.size() - 1, s.genre)];
    Style style = styleFor (g.name);
    const Flavor& flavor = flavorFor (g.name);
    const MoodShape& ms = moodShape (s.mood);
    style.sparse *= ms.sparse; style.momentum = juce::jlimit (0.0f, 0.9f, style.momentum + ms.keep);
    if (s.spicy)                                                  // one idea in four breaks the mould: busier, wider, leapier, and not always a loop
    {
        style.sparse *= 1.18f; style.span = style.span > 0 ? style.span * 4 / 3 : 0; style.momentum *= 0.6f;
        if (juce::Random (s.seed + 11).nextFloat() < 0.5f) style.loop = false;
        s.leap = juce::jmin (1.0f, s.leap + 0.15f);
    }
    const Dice dice { (juce::uint64) s.seed * 1000003ULL + (juce::uint64) s.genre * 7919ULL + 17ULL };
    int low = juce::jlimit (0, 108, 12 * s.lowOct), high = juce::jmin (127, low + 12 * s.range);
    if (s.instrument > 0)       // keep to the instrument's own span, as close to the chosen octave as it allows
    {
        low = juce::jlimit (player.lo, player.hi - 12, low);
        high = juce::jlimit (low + 12, player.hi, juce::jmax (low + 12, high));
    }
    if (style.span > 0)          // loops stay close to home: a hook that wanders over two octaves is not a loop
    {
        const int total = juce::jmax (7, (style.span * (s.range + 1)) / 3), centre = (low + high) / 2;
        const int lo2 = juce::jmax (low, centre - total / 2), hi2 = juce::jmin (high, lo2 + total);
        low = lo2; high = hi2;
        if (s.leap > 0.15f) s.leap = juce::jmax (0.15f, s.leap * 0.6f);
    }
    const double clipEnd = clip.beats;
    const int bars = juce::jlimit (1, 16, (int) std::ceil (clipEnd / 4.0 - 1e-6));
    const float factor = 0.3f + 1.4f * s.density;

    auto chordAt = [&] (double beat) -> const ClipChord&
    {
        int k = 0;
        while (k + 1 < clip.numProg && clip.prog[(size_t) (k + 1)].start <= beat + 1e-6) ++k;
        return clip.prog[(size_t) k];
    };

    // ---- form: which musical idea each bar uses. Letters repeat, so the tune has a hook.
    static const int forms[6][4] = { { 0, 1, 0, 2 }, { 0, 0, 1, 2 }, { 0, 0, 0, 1 }, { 0, 1, 0, 1 }, { 0, 1, 2, 1 }, { 0, 0, 1, 0 } };
    static const int loopForms[4][4] = { { 0, 1, 0, 1 }, { 0, 0, 0, 1 }, { 0, 0, 1, 0 }, { 0, 1, 0, 2 } };
    const int* form = style.loop ? loopForms[juce::jlimit (0, 3, (int) (dice (900, 0, 0) * 4.0f))] : forms[juce::jlimit (0, 5, (int) (dice (900, 0, 0) * 6.0f))];
    const int arc = ms.arc >= 0 && dice (901, 1, 0) < 0.8f ? ms.arc : (int) (dice (901, 0, 0) * 3.999f);            // shape of the whole phrase: the mood usually decides it

    struct Onset { double t; int pitch, vel; bool tail; };
    std::array<Onset, maxMelody> ons;
    int n = 0;
    std::array<int, 24> motifAnchor; motifAnchor.fill (-1);
    std::array<std::array<int, 20>, 24> motifMove; for (auto& m : motifMove) m.fill (INT_MIN);      // how each motif moves, step by step, so a repeat is the same tune and not a cousin
    int lastDir = 0;

    Avail av;
    int lastPitch = -1, idx = 0;
    const ClipChord* cur = nullptr;

    for (int bar = 0; bar < bars; ++bar)
    {
        const double barStart = bar * 4.0;
        const bool fresh = dice (902, bar, 0) > (style.loop ? juce::jmax (s.repeat, 0.93f) : s.repeat) && bar > 0;
        const int motif = fresh ? 4 + bar : form[bar % 4];
        const bool phraseEnd = (bar % 4 == 3) || bar == bars - 1;

        // ---- rhythm
        struct Hit { double pos; bool strong; int id; };
        std::array<Hit, 24> hits;
        int nh = 0;
        const bool trip = dice (903, motif, 0) < g.triplet * (0.4f + s.density);
        const int tripBeat = dice (903, motif, 1) < 0.5f ? 3 : (dice (903, motif, 2) < 0.5f ? 1 : 2);
        const int breathe = phraseEnd && dice (904, bar, 0) > s.density * 0.8f ? 10 + (int) (dice (904, bar, 1) * 4.0f) : 16;

        auto place = [&] (int st) -> Hit
        {
            double sw = 0.0;
            if (g.swing8)            sw = s.swing * (st % 4 == 2 ? 0.28 : (st % 2 ? 0.14 : 0.0));
            else if (st & 1)         sw = s.swing * 0.16;
            return { st * 0.25 + sw, st % 8 == 0, st };
        };

        for (int st = 0; st < 16; ++st)
        {
            if (trip && st / 4 == tripBeat)
            {
                if (st % 4 == 0 && st < breathe)
                    for (int k = 0; k < 3; ++k) hits[(size_t) nh++] = { tripBeat + k / 3.0, false, 40 + k };
                continue;
            }
            const float w = g.rhythm[(size_t) st];
            const float p = style.sparse * (w <= 0.0f ? juce::jmax (0.0f, s.density - 0.8f) * 1.2f : w * factor + juce::jmax (0.0f, s.density - 0.7f) * 0.8f);
            bool on = dice (1 + motif, st, 0) < p && st < breathe;
            if (style.call && ((bar % 2 == 0 && st >= 10) || (bar % 2 == 1 && st < 4))) on = false;      // a phrase, a gap, the answer
            if (bar == 0 && st == 0) on = true;
            if (! on) continue;
            hits[(size_t) nh++] = place (st);
        }

        // A bar with one lonely note sounds like a mistake: fill up to two on the genre's strongest free steps.
        while (nh < (s.density < 0.1f ? 1 : 2))
        {
            int best = -1;
            for (int st = 0; st < breathe; ++st)
            {
                if (trip && st / 4 == tripBeat) continue;
                bool used = false;
                for (int k = 0; k < nh; ++k) used = used || hits[(size_t) k].id == st;
                if (! used && (best < 0 || g.rhythm[(size_t) st] > g.rhythm[(size_t) best])) best = st;
            }
            if (best < 0) break;
            int at = nh++;
            for (; at > 0 && hits[(size_t) (at - 1)].id > best; --at) hits[(size_t) at] = hits[(size_t) (at - 1)];
            hits[(size_t) at] = place (best);
        }

        // ---- where this bar sits: phrase arc plus the motif's own starting note
        const float pos = bars > 1 ? (float) (bar % 4) / 3.0f : 0.5f;
        float lift = arc == 0 ? std::sin (pos * juce::MathConstants<float>::pi) : arc == 1 ? pos : arc == 2 ? 1.0f - pos : 0.5f;
        lift = (lift - 0.5f) * 0.45f;
        const int shape = (int) (dice (905, motif, 0) * 3.999f);

        for (int h = 0; h < nh && n < maxMelody; ++h)
        {
            const auto& hit = hits[(size_t) h];
            const double t = barStart + hit.pos;
            if (t >= clipEnd - 0.05) break;

            const ClipChord& c = chordAt (t + 0.13);               // a pushed note belongs to the next chord
            if (&c != cur)
            {
                cur = &c;
                av.build (s.scaleMask, s.key, c.mask, low, high);
                if (av.count == 0) return;
                idx = lastPitch >= 0 ? av.nearest (lastPitch) : av.count / 2;
            }

            const double next = h + 1 < nh ? hits[(size_t) (h + 1)].pos : 4.0;
            const bool longNote = next - hit.pos >= 0.74;
            const int centre = juce::jlimit (0, av.count - 1, (int) std::lround ((0.5f + lift) * (float) (av.count - 1)));

            if (h == 0)
            {
                auto& anchor = motifAnchor[(size_t) motif];
                if (anchor < 0)
                {
                    const int want = centre + (int) std::lround ((dice (906, motif, 0) - 0.5f) * 3.0f);
                    const int close = lastPitch >= 0 ? (av.nearest (lastPitch) + want) / 2 : want;
                    const int k = av.nearestChord (juce::jlimit (0, av.count - 1, close), av.count);
                    idx = k < 0 ? centre : k;
                    anchor = av.note[(size_t) idx];
                }
                else
                {
                    const int k = av.nearestChord (av.nearest (anchor), av.count, dice (907, bar, 0) < 0.5f ? 1 : -1);
                    idx = k < 0 ? idx : k;
                }
            }
            else
            {
                const float x = (float) hit.pos / 4.0f;
                float up = shape == 0 ? 0.78f : shape == 1 ? 0.22f : shape == 2 ? (x < 0.5f ? 0.8f : 0.2f) : (x < 0.5f ? 0.2f : 0.8f);
                const float off = (float) (idx - centre) / (float) juce::jmax (1, av.count);
                up = juce::jlimit (0.04f, 0.96f, up - off * 1.5f + ms.up);
                int dir = dice (1 + motif, hit.id, 1) < up ? 1 : -1;
                if (lastDir != 0 && dice (911, bar * 32 + hit.id, 0) < style.momentum) dir = lastDir;      // lines keep going the way they were going

                // After a jump, melodies want to fill the gap back in.
                const int prev2 = n >= 2 ? ons[(size_t) (n - 2)].pitch : lastPitch;
                const int jump = lastPitch - prev2;
                const bool leapt = std::abs (jump) >= 5;
                if (leapt) dir = jump > 0 ? -1 : 1;

                const float r = dice (1 + motif, hit.id, 2), stay = (float) g.stay / 100.0f;
                int move = dir;
                if (r < stay)                                move = 0;
                else if (! leapt && r < stay + s.leap * 0.85f) move = dir * (2 + (int) (dice (1 + motif, hit.id, 3) * 2.99f));
                if (hit.id >= 40 && move == 0)               move = dir;
                const int before = idx, key = hit.id >= 40 ? 16 + juce::jmin (3, hit.id - 40) : hit.id;
                int& memo = motifMove[(size_t) juce::jmin (23, motif)][(size_t) juce::jlimit (0, 19, key)];
                if (memo != INT_MIN)                          // the idea has been played already: play it again, with a twist on the last note now and then
                {
                    move = memo;
                    if (h == nh - 1 && dice (912, bar, 0) < (style.loop ? 0.55f : 0.35f)) move += dice (913, bar, 0) < 0.5f ? 1 : -1;
                }
                int ni = idx + move;
                if (ni < 0 || ni >= av.count) ni = idx - move;
                idx = juce::jlimit (0, av.count - 1, ni);
                if (memo == INT_MIN) memo = idx - before;

                if (flavor.arp > 0.0f && (s.spicy || flavor.arp >= 0.3f) && ! leapt && dice (931, bar, hit.id) < flavor.arp * (s.spicy ? 1.4f : 1.0f))      // a pluck or an arpeggio hops from chord note to chord note
                {
                    const int k = av.nearestChord (juce::jlimit (0, av.count - 1, idx + dir), 3, dir);
                    if (k >= 0 && k != before && ((theory::rotateMask (s.scaleMask, s.key) >> (av.note[(size_t) k] % 12)) & 1)) idx = k;
                }
                if (hit.strong || longNote)
                {
                    const int k = av.nearestChord (idx, 2, dir);
                    if (k >= 0) idx = k;
                }
            }

            // each phrase ends the way the mood ends it: a sigh down a step, or a lift up one
            if (ms.end != 0 && h == nh - 1 && phraseEnd && bar != bars - 1 && dice (922, bar, 0) < 0.6f)
            {
                const int j = idx + (ms.end < 0 ? -1 : 1);
                if (j >= 0 && j < av.count) idx = j;
            }

            // five-note scales keep a tune plain: a passing 2nd or flat 6th is moved to its neighbour unless the chord holds it
            if (style.penta && ! av.chord[(size_t) idx] && dice (921, bar, hit.id) < 0.85f)
            {
                const bool minor = ((s.scaleMask >> 3) & 1) != 0;
                auto odd = [&] (int i) { const int rel = ((av.note[(size_t) i] - s.key) % 12 + 12) % 12; return minor ? (rel == 2 || rel == 8) : (rel == 5 || rel == 11); };
                if (odd (idx))
                {
                    const int first = lastDir >= 0 ? 1 : -1;
                    for (int d : { first, -first })
                    {
                        const int j = idx + d;
                        if (j >= 0 && j < av.count && ! odd (j)) { idx = j; break; }
                    }
                }
            }

            // Land the plane: the very last note is the most settled chord tone in reach.
            if (bar == bars - 1 && h == nh - 1)
            {
                int best = -1, bestScore = 999;
                for (int i = 0; i < av.count; ++i)
                {
                    if (! av.chord[(size_t) i]) continue;
                    const int pc = av.note[(size_t) i] % 12;
                    const int score = std::abs (i - idx) * 2 + (pc == s.key ? 0 : pc == c.root ? 1 : 3);
                    if (score < bestScore) { bestScore = score; best = i; }
                }
                if (best >= 0) idx = best;
            }

            int vel = hit.strong ? 106 : (hit.id % 4 == 0 && hit.id < 16 ? 96 : 84);
            vel += (int) std::lround ((dice (908, bar, hit.id) - 0.5f) * (4.0f + 34.0f * s.human));
            const double late = (dice (909, bar, hit.id) - 0.5) * 0.07 * s.human + (hit.id >= 40 ? 0.0 : style.lay);

            ons[(size_t) n++] = { juce::jmax (0.0, t + late), av.note[(size_t) idx], juce::jlimit (20, 127, vel), h == nh - 1 };
            if (lastPitch >= 0 && av.note[(size_t) idx] != lastPitch) lastDir = av.note[(size_t) idx] > lastPitch ? 1 : -1;
            lastPitch = av.note[(size_t) idx];
        }
    }

    // how often a flourish turns up: the genre's habit, or the Runs setting. A wild-card spin gets more, a calm mood fewer, and strings and bass hardly any.
    float flairP = 0.0f;
    const float endP = s.noFlair ? 0.0f : s.endings == 1 ? 0.35f : s.endings == 2 ? 0.75f : 0.0f;       // the chance that the end of a phrase gets a fill of its own
    const bool legacy = s.flair == 0 && style.run && ! s.noFlair;       // R&B, Neo-soul and Gospel have always turned a quick run into the end of a phrase
    if (legacy) flairP = 0.3f;
    else if (s.flair == 0 && s.spicy && ! s.noFlair) flairP = flavor.flair * 0.8f;        // Off keeps the tune plain, except that a wild-card spin may still go off a little
    if (! s.noFlair && s.flair != 0)
    {
        flairP = s.flair == 2 ? 0.35f : s.flair == 3 ? 0.7f : flavor.flair;
        if (s.flair == 1) { flairP *= s.spicy ? 1.6f : 1.0f; if (s.mood == 8 || s.mood == 4) flairP *= 0.6f; if (s.mood == 7 || s.mood == 3 || s.mood == 11) flairP *= 1.3f; }
        if (s.instrument == 6) flairP *= 0.3f;
        flairP = juce::jlimit (0.0f, 0.9f, flairP);
    }
    int lastFlair = -9;
    auto prevPitchAt = [&] (int i) { return i > 0 ? ons[(size_t) (i - 1)].pitch : ons[(size_t) i].pitch; };

    for (int i = 0; i < n; ++i)
    {
        const auto& o = ons[(size_t) i];
        const double gap = juce::jmax (0.06, (i + 1 < n ? ons[(size_t) (i + 1)].t : clipEnd) - o.t);
        // ---- flair: a quick run or a little turn into this note, the way a pianist or guitarist goes off a little
        if ((flairP > 0.0f || endP > 0.0f) && i >= 1 && clip.numMelody > 0 && i - lastFlair >= 3 && o.t >= 1.0)
        {
            const double prevT = ons[(size_t) (i - 1)].t, room = o.t - prevT;
            const bool phraseTail = o.tail || ((int) (o.t / 4.0 + 0.01)) % 4 == 3 || i == n - 1;
            const bool strings = s.instrument == 7 || s.instrument == 6;
            const double step = strings ? 0.5 : 0.25;
            const float chance = phraseTail ? juce::jmax (flairP * 1.7f, endP) : flairP * 0.8f;
            if (room >= 1.0 && (! legacy || phraseTail) && chance > 0.0f && dice (952, i, 0) < chance)
            {
                const int sc = theory::rotateMask (s.scaleMask, s.key);
                auto inSc = [&] (int p) { return ((sc >> (p % 12 + 12) % 12) & 1) != 0; };
                auto move = [&] (int p, int d) { for (int q = p + d, k = 0; k < 4; q += d, ++k) if (q >= low && q <= high && inSc (q)) return q; return p; };
                bool trill = flavor.kind == 1 || (flavor.kind == 2 && dice (953, i, 0) < 0.4f) || s.instrument == 5;
                if (s.instrument == 2 && dice (953, i, 1) < 0.5f) trill = true;       // a guitarist hammers on rather than runs
                const int fromAbove = prevPitchAt (i) > o.pitch ? 1 : (prevPitchAt (i) < o.pitch ? -1 : (dice (954, i, 0) < 0.5f ? 1 : -1));
                std::array<int, 5> pit {}; int cnt = 0;
                if (trill && ! inSc (o.pitch)) trill = false;                     // a turn on a note that is not in the key would clash: run into it instead
                if (trill)
                {
                    const int nb = move (o.pitch, dice (955, i, 0) < 0.7f ? 1 : -1);
                    if (nb != o.pitch) { pit[0] = o.pitch; pit[1] = nb; cnt = 2; }
                }
                else
                {
                    const int len = legacy ? 2 : 2 + (int) (dice (956, i, 0) * (s.spicy ? 3.99f : 2.99f)) - (s.instrument == 2 ? 1 : 0);       // 2 to 4 notes, 1 or 2 on a guitar
                    int p = o.pitch;
                    for (int k = 0; k < len; ++k) { const int q = move (p, fromAbove); if (q == p) break; p = q; pit[(size_t) (len - 1 - k)] = p; ++cnt; }
                    if (cnt < len) { for (int k = 0; k < cnt; ++k) pit[(size_t) k] = pit[(size_t) (len - cnt + k)]; }
                }
                const double span = cnt * step;
                if (cnt >= 1 && o.t - span > prevT + 0.45 && clip.numMelody + cnt + 2 < maxMelody)
                {
                    for (int k = clip.numMelody - 1; k >= 0 && clip.melody[(size_t) k].start >= prevT - 0.12; --k)      // the note before gives way
                        clip.melody[(size_t) k].length = juce::jmax (0.06, juce::jmin (clip.melody[(size_t) k].length, o.t - span - clip.melody[(size_t) k].start - 0.02));
                    for (int k = 0; k < cnt; ++k)
                    {
                        Note a; a.pitch = pit[(size_t) k]; a.start = o.t - span + k * step; a.length = step * 0.9;
                        a.velocity = juce::jlimit (20, 127, o.vel - 16 + k * 3 + (int) ((dice (957, i, k) - 0.5f) * 8.0f));
                        clip.melody[(size_t) clip.numMelody++] = a;
                    }
                    lastFlair = i;
                }
            }
        }
        Note nt;
        nt.pitch = o.pitch;
        nt.start = o.t;
        nt.length = juce::jmin (gap, juce::jlimit (0.08, 3.0, gap * (double) s.gate));
        nt.velocity = o.vel;
        clip.melody[(size_t) clip.numMelody++] = nt;

        // ---- playing habits: a guitarist picks two strings at once, a flautist ornaments, a pianist adds a third
        const int ins = s.instrument;
        if (ins == 2 || ins == 1 || ins == 8)
        {
            const int sc = theory::rotateMask (s.scaleMask, s.key);
            auto inScale = [&] (int p) { return ((sc >> (p % 12)) & 1) != 0; };
            if ((ins == 2 || ins == 1) && gap >= 1.0 && dice (950, i, 0) < (ins == 2 ? 0.30f : 0.15f) && clip.numMelody < maxMelody)
            {
                int low2 = o.pitch - 3;
                while (low2 > o.pitch - 6 && ! inScale (low2)) --low2;
                const std::array<int, 2> pair { low2, o.pitch };
                if (inScale (low2) && low2 >= 28 && (ins != 2 || guitar::playable (pair.data(), 2))) { Note d = nt; d.pitch = low2; d.velocity = juce::jmax (20, nt.velocity - 14); clip.melody[(size_t) clip.numMelody++] = d; }
            }
            if (ins == 8 && o.t > 0.2 && gap >= 0.5 && dice (951, i, 0) < 0.18f && clip.numMelody < maxMelody)
            {
                int up = o.pitch + 1;
                while (up < o.pitch + 4 && ! inScale (up)) ++up;
                if (inScale (up)) { Note gr; gr.pitch = up; gr.start = o.t - 0.07; gr.length = 0.07; gr.velocity = juce::jmax (20, nt.velocity - 24); clip.melody[(size_t) clip.numMelody++] = gr; }
            }
        }
    }
    std::stable_sort (clip.melody.begin(), clip.melody.begin() + clip.numMelody, [] (const Note& a, const Note& b) { return a.start < b.start; });
}

// ---- choosing the best of several tunes
// A melody is written several times with different dice and the one that sounds most like a tune is kept: mostly small steps,
// leaps that come back, one high point, a hook that comes round again, a calm ending. It is a judge, not a rule, so spins still differ.
namespace
{
float judgeMelody (const Clip& c, const GenSettings& s, const Style& st)
{
    const int n = c.numMelody;
    if (n < 3) return -1e6f;
    const int bars = juce::jmax (1, (int) std::ceil (c.beats / 4.0 - 1e-6));
    float sc = 0.0f;
    int moves = 0, steps = 0, leaps = 0, big = 0, tri = 0, turns = 0, prevDir = 0, runs = 0, run = 1, lo = 999, hi = 0, top = 0;
    std::vector<std::vector<int>> rhy ((size_t) bars), con ((size_t) bars);
    for (int i = 0; i < n; ++i)
    {
        const auto& x = c.melody[(size_t) i];
        lo = juce::jmin (lo, x.pitch); hi = juce::jmax (hi, x.pitch);
        const int b = juce::jmin (bars - 1, (int) (x.start / 4.0));
        rhy[(size_t) b].push_back ((int) std::lround ((x.start - b * 4.0) * 4.0));
        if (i == 0) continue;
        const int d = x.pitch - c.melody[(size_t) i - 1].pitch, a = std::abs (d);
        ++moves; steps += (a > 0 && a <= 2); leaps += (a >= 5); big += (a >= 9); tri += (a == 6);
        con[(size_t) b].push_back (d);
        if (a == 0) { if (++run == 4) ++runs; } else run = 1;
        const int dir = d > 0 ? 1 : d < 0 ? -1 : 0;
        if (dir) { if (prevDir && dir != prevDir) ++turns; prevDir = dir; }
    }
    for (int i = 0; i < n; ++i) top += c.melody[(size_t) i].pitch == hi;
    const float m = (float) juce::jmax (1, moves);
    sc += 4.0f * juce::jmin ((float) steps / m, 0.55f);
    sc -= 7.0f * juce::jmax (0.0f, (float) leaps / m - (st.loop ? 0.10f : 0.17f));
    sc -= 9.0f * (float) big / m + 6.0f * (float) tri / m;
    sc -= 6.0f * juce::jmax (0.0f, (float) turns / m - (st.loop ? 0.30f : 0.38f));
    sc -= 1.0f * (float) runs;
    int same = 0, sameCon = 0, compared = 0;
    for (int b = 1; b < bars; ++b)
        for (int a = 0; a < b; ++a)
            if (rhy[(size_t) a] == rhy[(size_t) b]) { ++same; sameCon += con[(size_t) a] == con[(size_t) b]; break; }
    for (int b = 1; b < bars; ++b) ++compared;
    const float simR = compared ? (float) same / (float) compared : 0.0f, simC = compared ? (float) sameCon / (float) compared : 0.0f;
    sc += (st.loop ? 5.0f : 2.5f) * simR + (st.loop ? 4.0f : 2.0f) * simC;
    if (st.span > 0) sc -= 0.6f * (float) juce::jmax (0, (hi - lo) - (st.span * (s.range + 1)) / 3 - 2);
    else             sc -= 0.3f * (float) juce::jmax (0, (hi - lo) - 12 * s.range + 2);
    sc += top <= 2 ? 1.5f : 0.0f;
    const float per = (float) n / (float) bars;
    if (per < 1.8f) sc -= 3.0f * (1.8f - per);
    if (per > 10.0f) sc -= 1.0f * (per - 10.0f);
    // the ending: home if it can be, and a tune that begins on a chord tone
    const auto& last = c.melody[(size_t) n - 1];
    int k = c.numProg - 1; while (k > 0 && c.prog[(size_t) k].start > last.start + 0.1) --k;
    sc += (last.pitch % 12 == s.key % 12) ? 2.0f : (last.pitch % 12 == c.prog[(size_t) juce::jmax (0, k)].root % 12) ? 1.0f : 0.0f;
    return sc;
}
}

void generateMelody (const GenSettings& given, Clip& clip)
{
    const auto& gs = genres();
    const Style& st0 = styleFor (gs[(size_t) juce::jlimit (0, (int) gs.size() - 1, given.genre)].name);
    // About one spin in four is a wild card: still in the key and over the chords, but looser and more surprising. The other three stay on the well-trodden road.
    const bool spicy = (((unsigned) given.seed * 2654435761u) >> 20) % 4 == 3;
    const Style st = spicy ? styleFor ("") : st0;
    constexpr int tries = 16;
    std::array<float, tries> score {};
    for (int k = 0; k < tries; ++k)
    {
        GenSettings s = given; s.seed = given.seed + k * 7919; s.spicy = spicy; s.noFlair = true;
        generateMelodyOnce (s, clip);
        score[(size_t) k] = judgeMelody (clip, given, st) + 0.15f * (float) ((k * 37 + given.seed) % 5);        // a little luck, so the first is not always the winner
    }
    std::array<int, tries> order; for (int k = 0; k < tries; ++k) order[(size_t) k] = k;
    std::sort (order.begin(), order.end(), [&] (int a, int b) { return score[(size_t) a] > score[(size_t) b]; });
    const int top = spicy ? 4 : 1;                                   // a wild card is any of the better ones, not only the best
    const int pick = order[(size_t) ((((unsigned) given.seed * 40503u) >> 8) % (unsigned) top)];
    GenSettings s = given; s.seed = given.seed + pick * 7919; s.spicy = spicy;
    generateMelodyOnce (s, clip);
}

// ===================================================================== chords
void voiceChords (const GenSettings& s, Clip& clip)
{
    clip.numChords = 0;
    auto push = [&] (int pitch, double start, double len, int vel)
    {
        if (clip.numChords >= maxChordNotes || start >= clip.beats - 0.01) return;
        len = juce::jmin (len, clip.beats - start);
        clip.chords[(size_t) clip.numChords++] = { juce::jlimit (0, 127, pitch), start, juce::jmax (0.05, len), vel };
    };

    float prevCentre = 60.0f, handAt = 0.0f;
    const int ruleStart = 0;
    (void) ruleStart;
    std::array<int, 8> prev {}; int nPrev = 0;
    const bool onGuitar = s.voicing == 1;

    for (int i = 0; i < clip.numProg; ++i)
    {
        auto& c = clip.prog[(size_t) i];

        // ---- pick the pitch classes for the right hand
        std::array<int, 8> pcs {}; int np = 0;
        if (c.type >= 0)
        {
            const auto& t = theory::chordType (c.type);
            for (int k = 0; k < t.count; ++k)
            {
                if (s.bass && t.count >= 5 && (t.iv[k] == 0 || t.iv[k] == 7)) continue;   // the bass has the root, the fifth can go
                pcs[(size_t) np++] = (c.root + t.iv[k]) % 12;
            }
        }
        else
            for (int k = 0; k < 12 && np < 6; ++k) if ((c.mask >> k) & 1) pcs[(size_t) np++] = k;
        std::sort (pcs.begin(), pcs.begin() + np);

        // ---- nearest inversion to the previous chord
        std::array<int, 8> best {}; float bestCost = 1e9f;
        if (c.hand) { np = c.numNotes; best = c.notes; }
        for (int rot = 0; rot < np && ! c.hand; ++rot)
            for (int base = 48; base <= 60; base += 12)
            {
                std::array<int, 8> v {};
                int last = -1; float sum = 0;
                for (int k = 0; k < np; ++k)
                {
                    int p = base + pcs[(size_t) ((rot + k) % np)];
                    while (p <= last) p += 12;
                    v[(size_t) k] = last = p;
                    sum += (float) p;
                }
                const float centre = sum / (float) np;
                float cost = std::abs (centre - 61.0f) * 0.9f + std::abs (centre - prevCentre) * 0.8f;
                if (last > 76) cost += 20.0f;
                for (int k = 0; k + 1 < np; ++k) if (v[(size_t) (k + 1)] - v[(size_t) k] == 1) cost += 1.5f;
                for (int k = 0; k < np && nPrev > 0; ++k)
                {
                    int d = 99;
                    for (int q = 0; q < nPrev; ++q) d = juce::jmin (d, std::abs (prev[(size_t) q] - v[(size_t) k]));
                    cost += (float) d * 0.7f;
                }
                if (cost < bestCost) { bestCost = cost; best = v; prevCentre = prevCentre * 0.999f; }
            }
        if (onGuitar && ! c.hand && c.type >= 0)           // swap in a shape a hand can really hold on the neck
        {
            const auto& t = theory::chordType (c.type);
            guitar::Want w; w.root = c.root % 12; w.fifth = -1;
            bool hasSeventh = false;
            for (int k = 0; k < t.count; ++k) { const int iv = t.iv[k] % 12; w.mask |= 1 << ((c.root + t.iv[k]) % 12); if (iv == 10 || iv == 11) hasSeventh = true; }
            const bool hasThird = (w.mask & ((1 << ((c.root + 3) % 12)) | (1 << ((c.root + 4) % 12)))) != 0;
            for (int k = 0; k < t.count; ++k)
            {
                const int iv = t.iv[k], pc = (c.root + iv) % 12;
                if (iv == 3 || iv == 4 || ((iv == 2 || iv == 5) && ! hasThird)) w.must |= 1 << pc;
                if (iv == 10 || iv == 11) w.must |= 1 << pc;
                if (iv == 9 && ! hasSeventh && t.count <= 4) w.must |= 1 << pc;
                if (iv == 6 || iv == 7 || iv == 8) w.fifth = pc;
                if (iv >= 13 && k == t.count - 1) w.top = pc;
            }
            const auto sh = guitar::find (w, handAt);
            if (sh.count >= 3 && sh.cost < 40.0f)
            {
                std::array<int, 8> v {}; int n = 0;
                for (int k = 0; k < 6; ++k) if (sh.fret[(size_t) k] >= 0) v[(size_t) n++] = guitar::open[(size_t) k] + sh.fret[(size_t) k];
                std::sort (v.begin(), v.begin() + n);
                best = v; np = n; handAt = sh.position;
            }
        }
        float sum = 0;
        for (int k = 0; k < np; ++k) sum += (float) best[(size_t) k];
        if (np > 0) prevCentre = sum / (float) np;
        prev = best; nPrev = np;
        c.notes = best; c.numNotes = np;

        // ---- rhythm
        const int firstNote = clip.numChords;
        const double b0 = c.start, len = c.beats;
        auto block = [&] (double at, double l, int vel)
        {
            if (at >= len - 0.01) return;
            for (int k = 0; k < np; ++k) push (best[(size_t) k], b0 + at, juce::jmin (l, len - at) , vel);
        };
        static const double steps[] = { 1.0, 0.5, 1.0 / 3.0, 0.25 }, strums[] = { 0.13, 0.065, 0.045, 0.025 };
        const double step = steps[juce::jlimit (0, 3, s.rate)], drag = strums[juce::jlimit (0, 3, s.rate)];
        auto strum = [&] (double at, double l, int vel, bool up)
        {
            for (int k = 0; k < np; ++k)
            {
                const double d = k * drag;
                if (at + d < len - 0.05) push (best[(size_t) (up ? np - 1 - k : k)], b0 + at + d, juce::jmin (l, len - at) - d - 0.03, vel + (up ? -k : k) * 2);
            }
        };
        switch (s.chordStyle)
        {
            case 1: strum (0, len, 80, false); break;
            case 2: for (double t = 0; t < len - 0.01; t += step) block (t, step * 0.82, std::fmod (t + 0.01, 2.0) < 0.05 ? 90 : 78); break;
            case 3: for (double t = 0.5; t < len; t += 1.0) block (t, 0.38, 86); break;
            case 4: for (double t = 0; t < len; t += 4.0) { block (t, 0.6, 90); block (t + 1.5, 0.4, 80); block (t + 2.75, 0.5, 84); } break;
            case 5: for (double t = 0; t < len; t += 2.0) { block (t, 0.68, 90); block (t + 0.75, 0.68, 80); block (t + 1.5, 0.45, 84); } break;
            case 10:                                                   // down, down-up, up-down-up
                for (double t = 0; t < len; t += 4.0)
                {
                    strum (t, 0.95, 92, false); strum (t + 1.0, 0.5, 80, false); strum (t + 1.5, 0.95, 74, true);
                    strum (t + 2.5, 0.5, 78, true); strum (t + 3.0, 0.5, 84, false); strum (t + 3.5, 0.5, 72, true);
                }
                break;
            case 6: case 7: case 8: case 9: case 11:                   // one note at a time
            {
                const int top = np;                                    // an octave above the lowest note
                auto tone = [&] (int q) { return q >= top ? best[0] + 12 : best[(size_t) q]; };
                int k = 0, last = -1;
                for (double t = 0; t < len - 0.01 && np > 0; t += step, ++k)
                {
                    int q = 0;
                    if (s.chordStyle == 6)      q = k % (np + 1);
                    else if (s.chordStyle == 8) q = np - k % (np + 1);
                    else if (s.chordStyle == 7) { q = k % juce::jmax (1, 2 * np); if (q > np) q = 2 * np - q; }
                    else if (s.chordStyle == 9) { const int pat[4] = { 0, np - 1, juce::jmin (1, np - 1), np - 1 }; q = pat[k % 4]; }
                    else
                    {
                        const Dice dice { (juce::uint64) s.seed * 77777ULL + (juce::uint64) i * 131ULL };
                        q = (int) (dice (1, k, 0) * ((float) np + 0.999f));
                        if (q == last) q = (q + 1) % (np + 1);
                    }
                    last = q;
                    push (tone (q), b0 + t, juce::jmin (step * 0.96, len - t), k % 4 == 0 ? 92 : 78);
                }
                break;
            }
            case 12:                                                   // dembow: the tresillo stabs of reggaeton
                for (double t = 0; t < len; t += 4.0) for (double o : { 0.0, 0.75, 1.5, 2.0, 2.75, 3.5 }) block (t + o, 0.34, o == 0.0 || o == 2.0 ? 92 : 80);
                break;
            case 13:                                                   // bossa nova comping
                for (double t = 0; t < len; t += 4.0) { block (t, 1.1, 84); block (t + 1.5, 0.4, 72); block (t + 2.0, 0.4, 76); block (t + 3.5, 0.45, 72); }
                break;
            case 14:                                                   // country boom-chick: the bass note, then the rest of the chord
                for (double t = 0; t < len - 0.01; t += 2.0)
                {
                    if (np > 0) push (best[0], b0 + t, 0.9, 92);
                    if (t + 1.0 < len - 0.01) for (int k = 1; k < np; ++k) push (best[(size_t) k], b0 + t + 1.0, 0.8, 76);
                }
                break;
            case 15:                                                   // funk: short, tight sixteenths
                for (double t = 0; t < len; t += 4.0) for (double o : { 0.0, 0.5, 0.75, 1.5, 1.75, 2.5, 3.0, 3.25, 3.75 }) block (t + o, 0.2, o == 0.0 || o == 3.0 ? 90 : 70);
                break;
            case 16:                                                   // Travis picking: the thumb keeps a bass going while the fingers play above
            {
                int k = 0;
                for (double t = 0; t < len - 0.01 && np > 0; t += 0.5, ++k)
                {
                    static const int pat[8] = { -1, 2, 1, 2, -2, 2, 1, 2 };
                    const int q = pat[k % 8];
                    const int idx = q == -1 ? 0 : q == -2 ? juce::jmin (1, np - 1) : juce::jmin (q, np - 1);
                    push (best[(size_t) idx], b0 + t, juce::jmin (q < 0 ? 1.4 : 0.9, len - t), q < 0 ? 90 : 72);
                }
                break;
            }
            default: block (0, len - 0.04, 84); break;
        }

        // ---- strum and humanize: spread the notes that start together, then loosen everything a little
        if ((s.strum > 0 || s.chordHuman > 0) && clip.numChords > firstNote)
        {
            const double spread = 0.075 * s.strum / 100.0, loose = s.chordHuman / 100.0;
            const Dice dice { (juce::uint64) s.seed * 4093ULL + (juce::uint64) s.chordSeed * 131ULL + (juce::uint64) i * 977ULL };
            int a = firstNote;
            while (a < clip.numChords)
            {
                int b = a + 1;
                while (b < clip.numChords && std::abs (clip.chords[(size_t) b].start - clip.chords[(size_t) a].start) < 1e-6) ++b;
                std::vector<int> idx; for (int q = a; q < b; ++q) idx.push_back (q);
                std::sort (idx.begin(), idx.end(), [&] (int x, int y) { return clip.chords[(size_t) x].pitch < clip.chords[(size_t) y].pitch; });
                const bool up = std::fmod (clip.chords[(size_t) a].start - b0, 1.0) > 0.25 && std::fmod (clip.chords[(size_t) a].start - b0, 1.0) < 0.75 && idx.size() > 2;
                const float groupT = (dice (7, a, 0) - 0.5f) * 2.0f, groupV = (dice (8, a, 0) - 0.5f) * 2.0f;
                for (size_t k = 0; k < idx.size(); ++k)
                {
                    auto& n = clip.chords[(size_t) idx[k]];
                    const size_t order = up ? idx.size() - 1 - k : k;
                    double d = idx.size() > 1 ? (double) order * spread : 0.0;
                    d += loose * (0.030 * groupT + 0.012 * ((double) dice (9, idx[k], 1) - 0.5) * 2.0);
                    const double was = n.start;
                    n.start = juce::jmax (b0 - 0.02, was + d);
                    if (n.start < 0) n.start = 0;
                    n.length = juce::jmax (0.05, n.length - (n.start - was) * 0.6);
                    n.velocity = juce::jlimit (30, 127, n.velocity + (int) std::lround ((idx.size() > 1 && spread > 0 ? (double) order * 2.0 : 0.0) * (up ? -1.0 : 1.0) + loose * (7.0 * groupV + 9.0 * ((double) dice (10, idx[k], 2) - 0.5) * 2.0)));
                    if (n.start + n.length > clip.beats) n.length = juce::jmax (0.05, clip.beats - n.start);
                }
                a = b;
            }
        }
        if (s.bass && ! s.bassLine && ! onGuitar)
        {
            const int r = 36 + c.root;
            if (s.chordStyle == 5)
                for (double t = 0; t < len - 0.01; t += 2.0)
                    for (double o : { 0.0, 0.75, 1.5 }) { if (t + o < len - 0.01) push (r, b0 + t + o, o < 1.0 ? 0.7 : 0.45, 92); }
            else
                push (r, b0, len - 0.04, 92);
        }
    }
    if (s.strum > 0 || s.chordHuman > 0)
        std::stable_sort (clip.chords.begin(), clip.chords.begin() + clip.numChords, [] (const Note& x, const Note& y) { return x.start < y.start; });
    clip.numBass = 0;
    if (s.bassLine) writeBass (s, clip);
}

// ======================================================================= mood
float moodOf (const Clip& c, int scaleMask, int key, bool withMelody, double beat)
{
    auto feel = [] (int type)
    {
        if (type < 0) return 0.0f;
        const auto& t = theory::chordType (type);
        bool b3 = false, n3 = false, b5 = false, s5 = false, n7 = false, b7 = false, rub = false, sweet = false;
        for (int i = 0; i < t.count; ++i)
        {
            const int v = t.iv[i];
            b3 |= v == 3; n3 |= v == 4; b5 |= v == 6; s5 |= v == 8; n7 |= v == 11; b7 |= v == 10;
            rub |= v == 13 || v == 15 || v == 20; sweet |= v == 14 || v == 9 || v == 21;
        }
        float f = n3 ? 0.62f : b3 ? -0.55f : 0.12f;
        if (b3 && b5) f = -0.95f;
        if (s5) f -= 0.35f;
        if (n7) f += n3 ? 0.10f : -0.25f;
        if (b7 && n3) f -= 0.12f;
        if (sweet) f += 0.08f;
        if (rub) f -= 0.35f;
        return f;
    };
    if (c.numProg == 0) return 0.0f;

    float sum = 0, weight = 0, now = 0;
    for (int i = 0; i < c.numProg; ++i)
    {
        const auto& p = c.prog[(size_t) i];
        const float w = (float) p.beats * (p.semi == 0 ? 1.5f : 1.0f);
        sum += feel (p.type) * w; weight += w;
        if (beat >= p.start && beat < p.start + p.beats) now = feel (p.type);
    }
    float home = feel (c.prog[0].type);
    for (int i = 0; i < c.numProg; ++i) if (c.prog[(size_t) i].semi == 0) { home = feel (c.prog[(size_t) i].type); break; }

    // each lowered degree in the scale pulls it down a little
    auto deg = [scaleMask] (int lowered, int natural, float w) { const bool l = (scaleMask >> lowered) & 1, n = (scaleMask >> natural) & 1; return l == n ? 0.0f : l ? -w : w; };
    const float mode = (deg (3, 4, 0.5f) + deg (1, 2, 0.35f) + deg (8, 9, 0.35f) + deg (10, 11, 0.15f) + deg (5, 6, -0.2f)) / 1.35f;
    float m = 0.4f * sum / juce::jmax (0.001f, weight) + 0.3f * home + 0.3f * mode - 0.08f;

    if (withMelody && c.numMelody > 0)
    {
        float pitch = 0;
        for (int i = 0; i < c.numMelody; ++i) pitch += (float) c.melody[(size_t) i].pitch;
        m += juce::jlimit (-0.2f, 0.2f, (pitch / (float) c.numMelody - 74.0f) / 12.0f * 0.14f);
    }
    juce::ignoreUnused (key);
    if (beat >= 0.0) m = m * 0.62f + now * 0.38f;
    return juce::jlimit (-1.0f, 1.0f, m * 1.25f);
}

const std::vector<juce::String>& moodNames()
{
    static const std::vector<juce::String> n { "Natural", "Happy", "Soulful", "Dramatic", "Dreamy", "Dark", "Hopeful", "Playful", "Calm", "Tense", "Nostalgic", "Epic" };
    return n;
}

void applyMood (GenSettings& s, int mood)
{
    struct M { float dens, leap, gate, swing, human, repeat; int octShift; };
    static const M m[] = {
        {  0.00f,  0.00f,  0.00f, 0.00f, 0.00f,  0.00f, 0 },     // natural
        {  0.10f,  0.05f, -0.15f, 0.00f, 0.05f,  0.10f, 0 },     // happy: bouncy and short
        { -0.05f, -0.05f,  0.12f, 0.08f, 0.22f,  0.00f, 0 },     // soulful: loose and sung
        { -0.05f,  0.25f,  0.10f, 0.00f, 0.08f, -0.05f, 0 },     // dramatic: big leaps
        { -0.15f, -0.10f,  0.20f, 0.05f, 0.10f,  0.05f, 0 },     // dreamy: sparse and long
        { -0.05f,  0.05f,  0.05f, 0.00f, 0.00f,  0.10f, -1 },    // dark: low
        {  0.00f,  0.10f,  0.05f, 0.00f, 0.05f,  0.05f, 0 },     // hopeful: rising
        {  0.15f,  0.15f, -0.25f, 0.12f, 0.10f,  0.00f, 0 },     // playful: staccato and swung
        { -0.20f, -0.15f,  0.18f, 0.00f, 0.05f,  0.10f, 0 },     // calm
        {  0.10f,  0.20f, -0.20f, 0.00f, 0.00f, -0.10f, 0 },     // tense: jumpy and short
        { -0.05f, -0.05f,  0.10f, 0.06f, 0.15f,  0.15f, 0 },     // nostalgic: familiar, repeating
        {  0.00f,  0.15f,  0.15f, 0.00f, 0.03f,  0.15f, 0 },     // epic: broad and repeated
    };
    const M& x = m[juce::jlimit (0, (int) (sizeof (m) / sizeof (m[0])) - 1, mood)];
    auto add = [] (float& v, float d) { v = juce::jlimit (0.0f, 1.0f, v + d); };
    const float k = 1.5f;                                   // a mood has to be heard, not just measured
    add (s.density, x.dens * k); add (s.leap, x.leap * k); add (s.gate, x.gate * k); add (s.swing, x.swing); add (s.human, x.human); add (s.repeat, x.repeat * k);
    s.lowOct = juce::jlimit (2, 7, s.lowOct + x.octShift);
}

void addHarmony (const Clip& c, int mode, int scaleMask, int key, std::vector<Note>& out)
{
    if (mode <= 0 || c.numMelody <= 0) return;
    const int sc = theory::rotateMask (scaleMask, key);
    auto inSc = [&] (int p) { return ((sc >> ((p % 12) + 12) % 12) & 1) != 0; };
    auto steps = [&] (int p, int count)               // walk through the scale, a note at a time
    {
        const int d = count > 0 ? 1 : -1;
        for (int k = 0, left = std::abs (count); left > 0 && k < 40; ++k) { p += d; if (inSc (p)) --left; }
        return p;
    };
    for (int i = 0; i < c.numMelody; ++i)
    {
        Note n = c.melody[(size_t) i];
        const int p = mode == 3 ? n.pitch + 12 : mode == 2 ? steps (n.pitch, -5) : steps (n.pitch, 2);
        if (p < 24 || p > 104 || ! (mode == 3 || inSc (n.pitch) || true)) continue;
        n.pitch = p; n.velocity = std::max (20, n.velocity - 18);
        out.push_back (n);
    }
}

std::vector<Note> harmonyFor (const Clip& c, int mode, int scaleMask, int key)
{
    std::vector<Note> out;
    addHarmony (c, mode, scaleMask, key, out);
    return out;
}
