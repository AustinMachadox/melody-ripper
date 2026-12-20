#pragma once
#include <juce_core/juce_core.h>
#include <vector>

// Everything the plugin knows about harmony: chords, scales, spelling and the progression library.
namespace theory
{
    // ---------------------------------------------------------------- chords
    struct ChordType
    {
        const char* suffix;      // "m7"
        const char* longName;    // "Minor 7"
        const char* roman;       // what follows the numeral, e.g. "7"
        bool minorish;           // lower-case numeral
        int count;
        int iv[7];               // intervals in stacking order (9 = 14, 13 = 21 ...)
    };

    int numChordTypes();
    const ChordType& chordType (int index);
    int chordMask (int root, int type);          // absolute pitch classes
    int findType (const char* suffix);
    int rotateMask (int mask, int by);

    // 0 as written, 1 sevenths, 2 ninths, 3 lush. semi = root relative to the key.
    int enrich (int type, int semi, bool minorKey, int level);

    // ---------------------------------------------------------------- scales
    struct Scale { juce::String name; int group; int mask; };
    constexpr int customScaleIndex = 8;          // "Custom": mask comes from the user
    const std::vector<Scale>& scales();
    const juce::StringArray& scaleGroups();
    bool isMinorMask (int mask);

    // -------------------------------------------------------------- spelling
    juce::String keyName (int key, bool minorKey);              // "Eb"
    juce::String noteNameInKey (int semi, int key, bool minorKey);
    juce::String chordNameInKey (int semi, int type, int key, bool minorKey);
    juce::String romanFor (int semi, int type);

    // 0 home, 1 lift, 2 tension: decides the colour of a chord
    int function (int semi, int type, bool minorKey);

    // ---------------------------------------------------- progression library
    struct ProgChord { int semi; int type; double beats; };
    struct Progression
    {
        juce::String name, roman, note;
        int tags;                // bit per collection
        bool minor;
        int scale;               // scale that suits it
        std::vector<ProgChord> chords;
    };

    const juce::StringArray& collections();
    const std::vector<Progression>& library();
    bool parseRoman (const juce::String& text, std::vector<ProgChord>& out);

    // How naturally chord b follows chord a, learned from the library.
    float flow (int semiA, int typeA, int semiB, int typeB, bool minorKey);

    // Chords worth trying in this key, most usual first.
    std::vector<ProgChord> palette (bool minorKey);
}
