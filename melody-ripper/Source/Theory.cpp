#include "Theory.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <iterator>
#include <map>

namespace theory
{
// ===================================================================== chords
static const ChordType types[] =
{
    // The first nine keep their v0.3 positions so old projects still load.
    { "",        "Major",              "",        false, 3, { 0, 4, 7 } },
    { "m",       "Minor",              "",        true,  3, { 0, 3, 7 } },
    { "dim",     "Diminished",         "dim",     true,  3, { 0, 3, 6 } },
    { "aug",     "Augmented",          "+",       false, 3, { 0, 4, 8 } },
    { "sus2",    "Suspended 2",        "sus2",    false, 3, { 0, 2, 7 } },
    { "sus4",    "Suspended 4",        "sus4",    false, 3, { 0, 5, 7 } },
    { "7",       "Dominant 7",         "7",       false, 4, { 0, 4, 7, 10 } },
    { "maj7",    "Major 7",            "maj7",    false, 4, { 0, 4, 7, 11 } },
    { "m7",      "Minor 7",            "7",       true,  4, { 0, 3, 7, 10 } },
    { "6",       "Major 6",            "6",       false, 4, { 0, 4, 7, 9 } },
    { "m6",      "Minor 6",            "6",       true,  4, { 0, 3, 7, 9 } },
    { "dim7",    "Diminished 7",       "dim7",    true,  4, { 0, 3, 6, 9 } },
    { "m7b5",    "Half-diminished",    "7b5",     true,  4, { 0, 3, 6, 10 } },
    { "mMaj7",   "Minor major 7",      "maj7",    true,  4, { 0, 3, 7, 11 } },
    { "9",       "Dominant 9",         "9",       false, 5, { 0, 4, 7, 10, 14 } },
    { "maj9",    "Major 9",            "maj9",    false, 5, { 0, 4, 7, 11, 14 } },
    { "m9",      "Minor 9",            "9",       true,  5, { 0, 3, 7, 10, 14 } },
    { "add9",    "Major add 9",        "add9",    false, 4, { 0, 4, 7, 14 } },
    { "madd9",   "Minor add 9",        "add9",    true,  4, { 0, 3, 7, 14 } },
    { "11",      "Dominant 11",        "11",      false, 5, { 0, 7, 10, 14, 17 } },
    { "m11",     "Minor 11",           "11",      true,  6, { 0, 3, 7, 10, 14, 17 } },
    { "maj7#11", "Major 7 sharp 11",   "maj7#11", false, 5, { 0, 4, 7, 11, 18 } },
    { "13",      "Dominant 13",        "13",      false, 6, { 0, 4, 7, 10, 14, 21 } },
    { "maj13",   "Major 13",           "maj13",   false, 6, { 0, 4, 7, 11, 14, 21 } },
    { "m13",     "Minor 13",           "13",      true,  6, { 0, 3, 7, 10, 14, 21 } },
    { "7b9",     "Dominant 7 flat 9",  "7b9",     false, 5, { 0, 4, 7, 10, 13 } },
    { "7#9",     "Dominant 7 sharp 9", "7#9",     false, 5, { 0, 4, 7, 10, 15 } },
    { "7sus4",   "Dominant 7 sus 4",   "7sus4",   false, 4, { 0, 5, 7, 10 } },
    { "9sus4",   "Dominant 9 sus 4",   "9sus4",   false, 5, { 0, 5, 7, 10, 14 } },
    { "5",       "Power chord",        "5",       false, 2, { 0, 7 } },
    { "6/9",     "Major 6/9",          "6/9",     false, 5, { 0, 4, 7, 9, 14 } },
    { "7#5",     "Dominant 7 sharp 5", "7#5",     false, 4, { 0, 4, 8, 10 } },
    { "7b5",     "Dominant 7 flat 5",  "7b5",     false, 4, { 0, 4, 6, 10 } },
    { "maj9#11", "Major 9 sharp 11",   "maj9#11", false, 6, { 0, 4, 7, 11, 14, 18 } },
    { "maj7#5",  "Major 7 sharp 5",    "maj7#5",  false, 4, { 0, 4, 8, 11 } },
    { "m7b9",    "Minor 7 flat 9",     "7b9",     true,  5, { 0, 3, 7, 10, 13 } },
    { "7b13",    "Dominant 7 flat 13", "7b13",    false, 5, { 0, 4, 7, 10, 20 } },
    { "7alt",    "Altered dominant",   "7alt",    false, 5, { 0, 4, 10, 15, 20 } },
};

int numChordTypes()                         { return (int) std::size (types); }
const ChordType& chordType (int i)          { return types[(size_t) juce::jlimit (0, numChordTypes() - 1, i)]; }

int rotateMask (int mask, int by)
{
    by = ((by % 12) + 12) % 12;
    return ((mask << by) | (mask >> (12 - by))) & 0xfff;
}

int chordMask (int root, int type)
{
    if (type < 0) return 1 << (((root % 12) + 12) % 12);
    const auto& t = chordType (type);
    int m = 0;
    for (int i = 0; i < t.count; ++i) m |= 1 << (t.iv[i] % 12);
    return rotateMask (m, root);
}

int findType (const char* suffix)
{
    for (int i = 0; i < numChordTypes(); ++i)
        if (std::strcmp (types[i].suffix, suffix) == 0) return i;
    return -1;
}

static constexpr int majorMask = 0b101010110101, minorMask = 0b010110101101;

int enrich (int type, int semi, bool minorKey, int level)
{
    const int parent = minorKey ? minorMask : majorMask;
    auto has = [&] (int offset) { return ((parent >> ((semi + offset) % 12)) & 1) != 0; };

    if (level >= 1)
    {
        if (type == 0)      type = (semi == 7 || ! has (11)) ? 6 : 7;
        else if (type == 1) type = 8;
        else if (type == 2) type = 12;
        else if (type == 3) type = 31;
        else if (type == 5) type = 27;
        else if (type == 4) type = 17;
    }
    if (level >= 2)
    {
        if (type == 7)                       type = 15;
        else if (type == 8 && has (14))      type = 16;
        else if (type == 6)                  type = has (14) ? 14 : 25;
        else if (type == 27)                 type = 28;
    }
    if (level >= 3)
    {
        if (type == 15)                 type = has (18) ? 33 : 23;
        else if (type == 16)            type = 20;
        else if (type == 14)            type = 22;
    }
    return type;
}

// ===================================================================== scales
static int maskOf (std::initializer_list<int> v) { int m = 0; for (int i : v) m |= 1 << i; return m; }

const juce::StringArray& scaleGroups()
{
    static const juce::StringArray g { "Essentials", "Modes", "Minor colours", "Pentatonic and blues", "Jazz",
                                       "Around the world", "Symmetric and strange", "Indian melakarta" };
    return g;
}

const std::vector<Scale>& scales()
{
    static const std::vector<Scale> all = []
    {
        std::vector<Scale> s;
        auto add = [&] (const char* n, int g, std::initializer_list<int> v) { s.push_back ({ n, g, maskOf (v) }); };

        // v0.3 order, then Custom: positions 0-8 never move.
        add ("Major", 0, { 0, 2, 4, 5, 7, 9, 11 });
        add ("Minor", 0, { 0, 2, 3, 5, 7, 8, 10 });
        add ("Dorian", 0, { 0, 2, 3, 5, 7, 9, 10 });
        add ("Mixolydian", 0, { 0, 2, 4, 5, 7, 9, 10 });
        add ("Major pentatonic", 0, { 0, 2, 4, 7, 9 });
        add ("Minor pentatonic", 0, { 0, 3, 5, 7, 10 });
        add ("Harmonic minor", 0, { 0, 2, 3, 5, 7, 8, 11 });
        add ("Blues", 0, { 0, 3, 5, 6, 7, 10 });
        s.push_back ({ "Custom", 0, majorMask });
        add ("Phrygian", 0, { 0, 1, 3, 5, 7, 8, 10 });
        add ("Lydian", 0, { 0, 2, 4, 6, 7, 9, 11 });
        add ("Melodic minor", 0, { 0, 2, 3, 5, 7, 9, 11 });

        add ("Locrian", 1, { 0, 1, 3, 5, 6, 8, 10 });
        add ("Locrian natural 6", 1, { 0, 1, 3, 5, 6, 9, 10 });
        add ("Ionian sharp 5", 1, { 0, 2, 4, 5, 8, 9, 11 });
        add ("Dorian sharp 4", 1, { 0, 2, 3, 6, 7, 9, 10 });
        add ("Phrygian dominant", 1, { 0, 1, 4, 5, 7, 8, 10 });
        add ("Lydian sharp 2", 1, { 0, 3, 4, 6, 7, 9, 11 });
        add ("Super Locrian double flat 7", 1, { 0, 1, 3, 4, 6, 8, 9 });
        add ("Dorian flat 2", 1, { 0, 1, 3, 5, 7, 9, 10 });
        add ("Lydian augmented", 1, { 0, 2, 4, 6, 8, 9, 11 });
        add ("Lydian dominant", 1, { 0, 2, 4, 6, 7, 9, 10 });
        add ("Mixolydian flat 6", 1, { 0, 2, 4, 5, 7, 8, 10 });
        add ("Half diminished", 1, { 0, 2, 3, 5, 6, 8, 10 });
        add ("Altered", 1, { 0, 1, 3, 4, 6, 8, 10 });

        add ("Harmonic major", 2, { 0, 2, 4, 5, 7, 8, 11 });
        add ("Hungarian minor", 2, { 0, 2, 3, 6, 7, 8, 11 });
        add ("Neapolitan minor", 2, { 0, 1, 3, 5, 7, 8, 11 });
        add ("Neapolitan major", 2, { 0, 1, 3, 5, 7, 9, 11 });
        add ("Dorian flat 5", 2, { 0, 2, 3, 5, 6, 9, 10 });
        add ("Phrygian flat 4", 2, { 0, 1, 3, 4, 7, 8, 10 });
        add ("Lydian minor third", 2, { 0, 2, 3, 6, 7, 9, 11 });
        add ("Mixolydian flat 2", 2, { 0, 1, 4, 5, 7, 9, 10 });

        add ("Major blues", 3, { 0, 2, 3, 4, 7, 9 });
        add ("Blues with major third", 3, { 0, 3, 4, 5, 6, 7, 10 });
        add ("Suspended pentatonic", 3, { 0, 2, 5, 7, 10 });
        add ("Man gong", 3, { 0, 3, 5, 8, 10 });
        add ("Ritusen", 3, { 0, 2, 5, 7, 9 });
        add ("Dorian pentatonic", 3, { 0, 2, 3, 7, 9 });
        add ("Minor 6 pentatonic", 3, { 0, 3, 5, 7, 9 });
        add ("Dominant pentatonic", 3, { 0, 2, 4, 7, 10 });
        add ("Minor hexatonic", 3, { 0, 2, 3, 5, 7, 10 });
        add ("Major hexatonic", 3, { 0, 2, 4, 5, 7, 9 });

        add ("Bebop dominant", 4, { 0, 2, 4, 5, 7, 9, 10, 11 });
        add ("Bebop major", 4, { 0, 2, 4, 5, 7, 8, 9, 11 });
        add ("Bebop Dorian", 4, { 0, 2, 3, 4, 5, 7, 9, 10 });
        add ("Bebop melodic minor", 4, { 0, 2, 3, 5, 7, 8, 9, 11 });
        add ("Bebop harmonic minor", 4, { 0, 2, 3, 5, 7, 8, 10, 11 });
        add ("Diminished half-whole", 4, { 0, 1, 3, 4, 6, 7, 9, 10 });
        add ("Diminished whole-half", 4, { 0, 2, 3, 5, 6, 8, 9, 11 });

        add ("Double harmonic", 5, { 0, 1, 4, 5, 7, 8, 11 });
        add ("Persian", 5, { 0, 1, 4, 5, 6, 8, 11 });
        add ("Oriental", 5, { 0, 1, 4, 5, 6, 9, 10 });
        add ("Algerian", 5, { 0, 2, 3, 6, 7, 8, 10, 11 });
        add ("Spanish eight-tone", 5, { 0, 1, 3, 4, 5, 6, 8, 10 });
        add ("Flamenco", 5, { 0, 1, 3, 4, 5, 7, 8, 10 });
        add ("Hungarian major", 5, { 0, 3, 4, 6, 7, 9, 10 });
        add ("Hirajoshi", 5, { 0, 2, 3, 7, 8 });
        add ("In (Sakura)", 5, { 0, 1, 5, 7, 8 });
        add ("Insen", 5, { 0, 1, 5, 7, 10 });
        add ("Iwato", 5, { 0, 1, 5, 6, 10 });
        add ("Ryukyu", 5, { 0, 4, 5, 7, 11 });
        add ("Pelog", 5, { 0, 1, 3, 7, 8 });
        add ("Chinese", 5, { 0, 4, 6, 7, 11 });
        add ("Istrian", 5, { 0, 1, 3, 4, 6, 7 });
        add ("Tizita minor", 5, { 0, 2, 3, 7, 8 });
        s.pop_back(); // same notes as Hirajoshi

        add ("Whole tone", 6, { 0, 2, 4, 6, 8, 10 });
        add ("Augmented", 6, { 0, 3, 4, 7, 8, 11 });
        add ("Inverted augmented", 6, { 0, 1, 4, 5, 8, 9 });
        add ("Tritone", 6, { 0, 1, 4, 6, 7, 10 });
        add ("Prometheus", 6, { 0, 2, 4, 6, 9, 10 });
        add ("Enigmatic", 6, { 0, 1, 4, 6, 8, 10, 11 });
        add ("Major Locrian", 6, { 0, 2, 4, 5, 6, 8, 10 });
        add ("Leading whole tone", 6, { 0, 2, 4, 6, 8, 10, 11 });
        add ("Messiaen mode 3", 6, { 0, 2, 3, 4, 6, 7, 8, 10, 11 });
        add ("Messiaen mode 4", 6, { 0, 1, 2, 5, 6, 7, 8, 11 });
        add ("Messiaen mode 5", 6, { 0, 1, 5, 6, 7, 11 });
        add ("Messiaen mode 6", 6, { 0, 2, 4, 5, 6, 8, 10, 11 });
        add ("Messiaen mode 7", 6, { 0, 1, 2, 3, 5, 6, 7, 8, 9, 11 });
        add ("Chromatic", 6, { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 });

        // The 72 parent scales of Carnatic music, built from their rule.
        static const char* mela[72] = {
            "Kanakangi","Ratnangi","Ganamurti","Vanaspati","Manavati","Tanarupi","Senavati","Hanumatodi","Dhenuka",
            "Natakapriya","Kokilapriya","Rupavati","Gayakapriya","Vakulabharanam","Mayamalavagowla","Chakravakam",
            "Suryakantam","Hatakambari","Jhankaradhwani","Natabhairavi","Keeravani","Kharaharapriya","Gourimanohari",
            "Varunapriya","Mararanjani","Charukesi","Sarasangi","Harikambhoji","Dheerasankarabharanam","Naganandini",
            "Yagapriya","Ragavardhini","Gangeyabhushani","Vagadheeswari","Shulini","Chalanata","Salagam","Jalarnavam",
            "Jhalavarali","Navaneetam","Pavani","Raghupriya","Gavambhodi","Bhavapriya","Shubhapantuvarali",
            "Shadvidamargini","Suvarnangi","Divyamani","Dhavalambari","Namanarayani","Kamavardhini","Ramapriya",
            "Gamanashrama","Vishwambari","Shamalangi","Shanmukhapriya","Simhendramadhyamam","Hemavati","Dharmavati",
            "Neetimati","Kantamani","Rishabhapriya","Latangi","Vachaspati","Mechakalyani","Chitrambari","Sucharitra",
            "Jyotiswarupini","Dhatuvardani","Nasikabhushani","Kosalam","Rasikapriya" };
        const int rg[6][2] = { { 1, 2 }, { 1, 3 }, { 1, 4 }, { 2, 3 }, { 2, 4 }, { 3, 4 } };
        for (int i = 0; i < 72; ++i)
        {
            const int ma = i < 36 ? 5 : 6, a = (i / 6) % 6, b = i % 6;
            s.push_back ({ mela[i], 7, maskOf ({ 0, rg[a][0], rg[a][1], ma, 7, rg[b][0] + 7, rg[b][1] + 7 }) });
        }
        return s;
    }();
    return all;
}

bool isMinorMask (int m) { return ((m >> 3) & 1) && ! ((m >> 4) & 1); }

// =================================================================== spelling
static const int letterPc[7] = { 0, 2, 4, 5, 7, 9, 11 };
static const char* letters = "CDEFGAB";

static void tonic (int key, bool minorKey, int& letter, int& acc)
{
    //                              C   Db  D   Eb  E   F   F#  G   Ab  A   Bb  B
    static const int majL[12] = {   0,  1,  1,  2,  2,  3,  3,  4,  5,  5,  6,  6 };
    static const int minL[12] = {   0,  0,  1,  2,  2,  3,  3,  4,  4,  5,  6,  6 };
    key = ((key % 12) + 12) % 12;
    letter = minorKey ? minL[key] : majL[key];
    acc = ((key - letterPc[letter] + 18) % 12) - 6;
}

static juce::String spell (int letter, int acc)
{
    juce::String s = juce::String::charToString ((juce::juce_wchar) letters[letter]);
    for (int i = 0; i < std::abs (acc); ++i) s << (acc > 0 ? "#" : "b");
    return s;
}

juce::String keyName (int key, bool minorKey)
{
    int l, a;
    tonic (key, minorKey, l, a);
    return spell (l, a);
}

juce::String noteNameInKey (int semi, int key, bool minorKey)
{
    static const int degree[12] = { 0, 1, 1, 2, 2, 3, 3, 4, 5, 5, 6, 6 };
    semi = ((semi % 12) + 12) % 12;
    int l, a;
    tonic (key, minorKey, l, a);
    const int pc = (((key + semi) % 12) + 12) % 12;
    const int letter = (l + degree[semi]) % 7;
    const int acc = ((pc - letterPc[letter] + 18) % 12) - 6;
    const bool awkward = std::abs (acc) > 1 || (acc == -1 && (letter == 0 || letter == 3)) || (acc == 1 && (letter == 2 || letter == 6));
    if (awkward)
    {
        static const char* plain[12] = { "C", "Db", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
        return plain[pc];
    }
    return spell (letter, acc);
}

juce::String chordNameInKey (int semi, int type, int key, bool minorKey)
{
    return noteNameInKey (semi, key, minorKey) + (type < 0 ? juce::String ("?") : juce::String (chordType (type).suffix));
}

juce::String romanFor (int semi, int type)
{
    static const char* up[12] = { "I", "bII", "II", "bIII", "III", "IV", "#IV", "V", "bVI", "VI", "bVII", "VII" };
    const auto& t = chordType (type);
    juce::String r (up[((semi % 12) + 12) % 12]);
    if (t.minorish) r = r.replace ("I", "i").replace ("V", "v");
    return r + t.roman;
}

int function (int semi, int type, bool minorKey)
{
    const int parent = minorKey ? minorMask : majorMask;
    const auto& t = chordType (type);
    const bool dim = t.count > 2 && t.iv[2] == 6 && t.iv[1] == 3;
    const int third = t.iv[1];
    const bool hasLeading = ((chordMask (semi, type) >> 11) & 1) != 0;

    if (semi == 7 || dim || semi == 11 || semi == 1 || semi == 6) return 2;
    if (semi == 0) return 0;
    if (minorKey) { if (semi == 3) return 0; if (semi == 10) return 2; }
    else          { if (semi == 9 && third == 3) return 0; if (semi == 4 && third == 3) return 0; }
    if (third == 4 && t.count > 3 && t.iv[3] == 10 && ! ((parent >> ((semi + 4) % 12)) & 1)) return 2;   // secondary dominant
    juce::ignoreUnused (hasLeading);
    return 1;
}

// ================================================================== flow model
static int cls (int type)
{
    const auto& t = chordType (type);
    if (t.count > 2 && t.iv[1] == 3) return t.iv[2] == 6 ? 2 : 1;
    if (t.count > 3 && t.iv[1] == 4 && (t.iv[3] == 10 || t.iv[2] == 10)) return 3;
    return 0;
}

struct FlowModel
{
    std::array<std::array<float, 48 * 48>, 2> w {};
    std::array<std::map<int, float>, 2> use;      // semi * 64 + type -> how often

    FlowModel()
    {
        for (const auto& p : library())
        {
            const size_t k = p.minor ? 1 : 0;
            const int n = (int) p.chords.size();
            for (int i = 0; i < n; ++i)
            {
                const auto& a = p.chords[(size_t) i];
                const auto& b = p.chords[(size_t) ((i + 1) % n)];
                w[k][(size_t) ((a.semi * 4 + cls (a.type)) * 48 + b.semi * 4 + cls (b.type))] += 1.0f;
                use[k][a.semi * 64 + a.type] += 1.0f;
            }
        }
    }
};

static const FlowModel& flowModel() { static const FlowModel m; return m; }

float flow (int sa, int ta, int sb, int tb, bool minorKey)
{
    const auto& w = flowModel().w[minorKey ? 1 : 0];
    return 0.15f + w[(size_t) ((sa * 4 + cls (ta)) * 48 + sb * 4 + cls (tb))];
}

std::vector<ProgChord> palette (bool minorKey)
{
    std::vector<std::pair<float, int>> v;
    for (const auto& [k, n] : flowModel().use[minorKey ? 1 : 0]) v.push_back ({ n, k });
    std::sort (v.begin(), v.end(), [] (auto& a, auto& b) { return a.first != b.first ? a.first > b.first : a.second < b.second; });
    std::vector<ProgChord> out;
    for (auto& p : v) out.push_back ({ p.second / 64, p.second % 64, 4.0 });
    return out;
}

// ================================================================ roman parser
bool parseRoman (const juce::String& text, std::vector<ProgChord>& out)
{
    out.clear();
    juce::StringArray tokens;
    tokens.addTokens (text, " ", "");
    tokens.removeEmptyStrings();

    for (auto tok : tokens)
    {
        double beats = 4.0;
        if (tok.containsChar (':'))
        {
            beats = tok.fromLastOccurrenceOf (":", false, false).getDoubleValue();
            tok = tok.upToLastOccurrenceOf (":", false, false);
        }
        int acc = 0, i = 0;
        while (i < tok.length() && (tok[i] == 'b' || tok[i] == '#')) { acc += tok[i] == 'b' ? -1 : 1; ++i; }
        int j = i;
        while (j < tok.length() && juce::String ("IViv").containsChar (tok[j])) ++j;
        const auto num = tok.substring (i, j);
        const auto suf = tok.substring (j);
        static const juce::StringArray deg { "I", "II", "III", "IV", "V", "VI", "VII" };
        const int d = deg.indexOf (num.toUpperCase());
        if (d < 0 || beats <= 0.0) return false;
        const bool lower = num == num.toLowerCase();

        int type = -1;
        for (int t = 0; t < numChordTypes(); ++t)
            if (types[t].minorish == lower && suf == types[t].roman) { type = t; break; }
        if (type < 0) return false;
        out.push_back ({ (letterPc[d] + acc + 12) % 12, type, beats });
    }
    return ! out.empty();
}
} // namespace theory
