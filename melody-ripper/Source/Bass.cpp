#include "Generator.h"
#include <cmath>

// Bass lines. Each genre has its own habits: how busy it is, whether it slides, how long notes ring, and which bass it starts on.
// One character per sixteenth, counted from the start of each chord:
//   R root   F fifth   O octave   T third   S seventh or sixth   A a step towards the next chord
//   Z slide up   Y slide back   - keep ringing   . silence
namespace
{
enum { Synth = 8, Finger = 9, Upright = 10, Sub = 11 };
struct Habit { int sound; float ring; std::array<const char*, 3> bars; };      // two everyday bars and one for the end of a phrase

const Habit habits[] =
{
    { Finger,  .95f, { "R-----R-R-------", "R-------R-----R-", "R-----R-F---A---" } },      // Pop
    { Finger,  .92f, { "R-----..R-R-....", "R-------..R-....", "R-----..R-F-..A-" } },      // Hip hop
    { Sub,    1.00f, { "R---------..R---", "R-----------....", "R-----R---------" } },      // Trap: sits still and lets the note ring
    { Finger,  .98f, { "R-------..R-F---", "R-----F-R-------", "R-------F---..A-" } },      // R&B
    { Synth,   .80f, { "R--R--R-R--R--R-", "R--R--R-R--R--F-", "R--R--R-R--F--A-" } },      // Reggaeton
    { Upright, .95f, { "R-------..R-F-..", "R-----..R-------", "R-------F-..A-.." } },      // Lo-fi
    { Synth,   .75f, { "..R-..R-..R-..R-", "..R-..R-..R-..R-", "..R-..R-..R-..F-" } },      // EDM
    { Finger,  .85f, { "R--R..F-..R--...", "R..R--..R-F-....", "R--R..F-..R-..A-" } },      // Afrobeats
    { Sub,    1.00f, { "R-----Z---R--Y--", "R--..R--Z---Y---", "R------R--Z--Y--" } },      // Drill: the one that swoops
    { Upright, .88f, { "R--.R-..F-R-....", "R---..R-..R-F-..", "R--.R-..F-..S-A-" } },      // Boom bap
    { Sub,    1.00f, { "R-------..R-----", "R-----R---------", "R-------..F-----" } },      // Plugg
    { Sub,     .85f, { "R---R---R--R--R-", "R---R---R--R--R-", "R---R---R--R--F-" } },      // Jersey club
    { Synth,   .70f, { "..R-..R-..R-..O-", "R-.R..R-..R-.F..", "..R-..R-..F-..A-" } },      // House
    { Synth,   .75f, { "R-R-R-R-R-R-R-R-", "R-R-O-R-R-R-O-R-", "R-R-R-R-F-F-A-A-" } },      // Synthwave
    { Finger,  .94f, { "R--.R-.F--R-....", "R-----.S-F------", "R--.R-.F--S-..A-" } },      // Neo-soul
    { Finger,  .96f, { "R-----R-F-------", "R-------F---O---", "R---F---S---A---" } },      // Gospel
    { Upright, .96f, { "R---T---F---A---", "R---F---S---A---", "R---T---S---A---" } },      // Jazz
    { Upright, .92f, { "R---T---F---S---", "R---R-T-F---F-S-", "R---T---F---A---" } },      // Blues
    { Finger,  .86f, { "R-R-R-R-R-R-R-R-", "R-R-R-R-R-R-R-R-", "R-R-R-R-R-R-F-A-" } },      // Rock
    { Upright, .80f, { "R-------F-------", "R-------F-------", "R-------F---A---" } },      // Country
    { Finger,  .88f, { "R-----F-----R---", "R--R--F-....R---", "R-----F-----A---" } },      // Latin pop
    { Sub,     .85f, { "R--R--..R--R--..", "R-----R--R------", "R--R--..R--F--.." } },      // Dancehall
    { Synth,  1.00f, { "R---------------", "R---------------", "R-----------F---" } },      // Cinematic
    { Synth,   .90f, { "R--O---..F--R---", "R-..F-.S---R-T--", "R--S---..F--A---" } },      // Experimental
    { Sub,    1.00f, { "R-------..R-....", "R---..R---------", "R-------..R---F-" } },      // Phonk: heavy 808, few notes
    { Sub,    1.00f, { "R---R-..R---R-..", "R-----R-R---..R-", "R---R-..R---F-A-" } },      // Rage
    { Sub,    1.00f, { "R---------------", "R-----------..R-", "R-----------F---" } },      // Cloud rap
    { Synth,   .85f, { "R--.R-..R--.F-..", "R-.R..R-..R-F-..", "R--.R-..R--.S-A-" } },      // G-funk: the rolling moog line
    { Upright, .90f, { "R--.R-..F-R-....", "R---..R-..R-F-..", "R--.R-..F-..S-A-" } },      // Soul sample
    { Sub,    1.00f, { "R-------..R-----", "R-----R---------", "R-------..F-A---" } },      // Melodic trap
    { Synth,   .70f, { "R--R--..R--R--..", "R--R-..R--R-F-..", "R--R--..R--R--A-" } },      // Amapiano: the log drum
    { Sub,    1.00f, { "R---------..R---", "R-----------....", "R-----R-----F---" } },      // Trap soul
};

// For when you would rather choose the feel yourself
const Habit feels[] =
{
    { 0, 1.00f, { "R---------------", "R---------------", "R---------------" } },
    { 0,  .92f, { "R-------F-------", "R-------F-------", "R-------F---A---" } },
    { 0,  .80f, { "R-O-R-O-R-O-R-O-", "R-O-R-O-R-O-R-O-", "R-O-R-O-R-O-F-A-" } },
    { 0,  .82f, { "R-R-R-R-R-R-R-R-", "R-R-R-R-R-R-R-R-", "R-R-R-R-R-R-F-A-" } },
    { 0,  .80f, { "..R-..R-..R-..R-", "..R-..R-..R-..R-", "..R-..R-..R-..F-" } },
    { 0,  .88f, { "R--R--R-R--R--F-", "R--R--R-R--R--R-", "R--R--R-R--F--A-" } },
    { 0,  .96f, { "R---T---F---A---", "R---F---S---A---", "R---T---S---A---" } },
    { 0, 1.00f, { "R-----Z---R--Y--", "R--..R--Z---Y---", "R------R--Z--Y--" } },
};

// Spinning the bass picks different rhythms from these banks. N is a step up in the scale, D a step down: the bass walks the scale as well as the chords.
const char* const sparseBank[8] = { "R-----------R---", "R-------..R-F---", "R---..R-----N...", "R-----R-----F---", "R--.R---R-------", "R-----..R---F-D-", "R-------R-----F-", "R-..R-----R-N---" };
const char* const midBank[8]    = { "R---R---R-F-R---", "R--R--R---R-F---", "R-R---R-R---F-N-", "R---..R-R-----F-", "R-----R-R-F-----", "R--R-R--R--R-F-", "R-R-R---R-R-F---", "R-----O-R---N-F-" };
const char* const busyBank[8]   = { "..R-..R-..R-..R-", "R-R-..R-R-R-..R-", "R-O-R-O-R-O-R-N-", "R-R-R-R-R-R-D-R-", "R..R..R-R..R..F-", "..R-R-..R-R-..F-", "R-RR..R-R-R-O...", "R---R-R-R-R-F-N-" };
const char* const closers[4]    = { "R-------F---A---", "R-----R-F-----A-", "R---------F-A---", "R-R-----F---N-A-" };
int bankClass (int g) { switch (g) { case 1: case 2: case 3: case 5: case 8: case 9: case 10: case 14: case 22: return 0; case 6: case 11: case 12: case 13: return 2; default: return 1; } }

float roll (int seed, int a, int b)
{
    juce::uint64 x = (juce::uint64) seed * 0x9E3779B97F4A7C15ULL + (juce::uint64) a * 0xC2B2AE3D27D4EB4FULL + (juce::uint64) b * 0x165667B19E3779F9ULL + 0x1234567ULL;
    x ^= x >> 31; x *= 0xBF58476D1CE4E5B9ULL; x ^= x >> 29; x *= 0x94D049BB133111EBULL; x ^= x >> 32;
    return (float) (x & 0xffffff) / 16777216.0f;
}
}

const juce::StringArray& bassFeels()
{
    static const juce::StringArray s { "Fits the genre", "Held", "Two-step", "Octaves", "Pulse", "Offbeat", "3-3-2", "Walking", "Slides" };
    return s;
}
int genreBassSound (int genre) { return habits[juce::jlimit (0, (int) std::size (habits) - 1, genre)].sound; }

void writeBass (const GenSettings& s, Clip& clip)
{
    clip.numBass = 0;
    if (clip.numProg == 0) return;
    const bool own = s.bassFeel > 0;
    const Habit& h = own ? feels[juce::jlimit (0, (int) std::size (feels) - 1, s.bassFeel - 1)] : habits[juce::jlimit (0, (int) std::size (habits) - 1, s.genre)];
    const bool swing8 = genres()[(size_t) juce::jlimit (0, (int) genres().size() - 1, s.genre)].swing8;
    const int seed = s.chordSeed + s.bassVariant * 104729;
    const int main = roll (seed, 1, s.genre) < 0.5f ? 0 : 1;
    const double lastBar = clip.beats - 4.01;
    // a spun bass (any seed but the first) plays rhythms from the bank, so spinning really does change how it moves
    const bool spun = s.bassVariant != 0 && ! own;
    const char* const* bank = bankClass (s.genre) == 0 ? sparseBank : bankClass (s.genre) == 2 ? busyBank : midBank;
    const int pa = (int) (roll (seed, 11, 0) * 8.0f) % 8, pb = (pa + 1 + (int) (roll (seed, 12, 0) * 7.0f)) % 8, pc = (int) (roll (seed, 13, 0) * 4.0f) % 4;

    int prev = -1;
    for (int i = 0; i < clip.numProg; ++i)
    {
        const auto& c = clip.prog[(size_t) i];
        const auto& nx = clip.prog[(size_t) ((i + 1) % clip.numProg)];
        auto home = [] (int pc) { return pc >= 4 ? 24 + pc : 36 + pc; };                  // E1 to D#2, where a real bass lives
        const int root = home (c.root), next = home (nx.root);

        auto has = [&] (int iv) { return (c.mask >> ((c.root + iv) % 12)) & 1; };
        auto first = [&] (std::initializer_list<int> ivs, int other) { for (int iv : ivs) if (has (iv)) return iv; return other; };
        const int fifth = first ({ 7, 6, 8 }, first ({ 5 }, 12)), third = first ({ 4, 3, 2, 5 }, fifth), seventh = first ({ 10, 11, 9 }, fifth);
        auto fit = [] (int p) { while (p > 47) p -= 12; while (p < 28) p += 12; return p; };
        auto scaleHas = [&] (int p) { return (s.scaleMask >> (((p - s.key) % 12 + 12) % 12)) & 1; };

        const int steps = (int) std::lround (c.beats * 4.0);
        int lastNote = -1;
        for (int st = 0; st < steps; ++st)
        {
            const int bar = st / 16, pos = st % 16;
            const double at = c.start + st * 0.25;
            const bool closing = c.start + bar * 4.0 >= lastBar || std::fmod (c.start + bar * 4.0 + 4.0, 16.0) < 0.01;
            const char* row = spun ? (closing ? closers[pc] : ((bar + i) % 2 == 1 ? bank[pb] : bank[pa])) : h.bars[(size_t) (closing ? 2 : (bar + i) % 2 == 1 && roll (seed, 2, s.bassVariant ? bar + i * 7 : 0) < 0.4f ? 1 - main : main)];
            char ch = row[pos];
            if (ch == '-' || ch == '.') continue;
            if (ch == 'A' && steps - st > 4 && i + 1 < clip.numProg) ch = 'F';            // only lean on the next chord when it is close
            if (ch == 'A' && nx.root == c.root) ch = 'F';

            int p = root; bool slide = false;
            switch (ch)
            {
                case 'F': p = fit (root + fifth); break;
                case 'T': p = fit (root + third); break;
                case 'S': p = fit (root + seventh); break;
                case 'N': { int q = root + 1; if (! scaleHas (q)) q = root + 2; p = scaleHas (q) ? q : fit (root + fifth); break; }
                case 'D': { int q = root - 2; if (! scaleHas (q)) q = root - 1; p = scaleHas (q) ? q : fit (root + fifth); p = fit (p); break; }
                case 'O': p = root + 12 <= 47 ? root + 12 : fit (root + fifth); break;
                case 'Z': p = root + 12 <= 47 ? root + 12 : fit (root + fifth); slide = true; break;
                case 'Y': p = roll (seed, 3, i) < 0.5f ? root : fit (root + fifth); slide = true; break;
                case 'A':
                {
                    const int from = prev >= 0 ? prev : root, dir = from < next ? -1 : 1;
                    p = next + dir;                                                      // a half step if the scale has it, or when walking
                    if (! scaleHas (p) && s.genre != 16 && s.bassFeel != 7) p = next + 2 * dir;
                    if (! scaleHas (p) && s.genre != 16 && s.bassFeel != 7) p = fit (root + fifth);
                    p = fit (p);
                    break;
                }
                default: break;
            }
            int len = 1;
            while (st + len < steps && len < 16 - pos && row[pos + len] == '-') ++len;

            double late = 0;
            if (swing8) late = s.swing * (st % 4 == 2 ? 0.28 : st % 2 ? 0.14 : 0.0);
            else if (st & 1) late = s.swing * 0.16;
            Note n;
            n.pitch = juce::jlimit (12, 96, p + 12 * s.bassOct);
            n.start = at + late;
            n.length = juce::jmin (len * 0.25 * (double) h.ring - late, clip.beats - n.start);
            n.velocity = juce::jlimit (40, 120, (pos == 0 ? 100 : pos % 4 == 0 ? 92 : 84) + (int) ((roll (seed, 4 + i, st) - 0.5f) * 10.0f));
            if (slide && lastNote >= 0 && p != clip.bass[(size_t) lastNote].pitch)          // overlap a touch, so the pitch glides
                clip.bass[(size_t) lastNote].length = n.start + 0.04 - clip.bass[(size_t) lastNote].start;
            else if (lastNote >= 0)
            {
                auto& q = clip.bass[(size_t) lastNote];
                q.length = juce::jmin (q.length, n.start - q.start);
            }
            if (clip.numBass >= maxBassNotes) return;
            lastNote = clip.numBass;
            clip.bass[(size_t) clip.numBass++] = n;
            prev = p;
        }
    }
}
