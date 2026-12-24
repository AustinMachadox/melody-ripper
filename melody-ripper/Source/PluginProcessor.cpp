#include "PluginProcessor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include "ui/PluginEditor.h"
#include <cmath>

using namespace theory;

static int readInt (const std::atomic<float>* p) { return (int) std::lround (p->load()); }

// Parameters that undo restores. Finish, sound and window size are left alone.
static const char* const undoParams[] = { "genre", "source", "parts", "key", "scale", "custommask", "density", "leap", "gate", "swing",
                                          "repeat", "human", "lowoct", "range", "seed", "chords", "barsper", "progseed",
                                          "richness", "chordstyle", "rate", "bass", "basssound", "bassfeel", "instrument", "voicing", "bassseed", "strum", "chuman", "bassdrive", "mood", "basstreble", "bassoct", "chordmood", "flair" };

const std::array<FxDef, numFx>& fxDefs()
{
    static const std::array<FxDef, numFx> d { {
        { "atk", "Attack", 0 }, { "dec", "Decay", 50 }, { "sus", "Sustain", 100 }, { "rel", "Release", 100 },
        { "hpf", "High-pass", 0 }, { "lpf", "Low-pass", 100 }, { "res", "Resonance", 0 }, { "pan", "Pan", 50 },
        { "dlt", "Delay time", 40 }, { "dlm", "Delay mix", 0 }, { "rvb", "Reverb", 50 }, { "amr", "Amp rate", 30 },
        { "amd", "Amp depth", 0 }, { "wid", "Width", 50 }, { "vel", "Velocity", 50 } } };
    return d;
}

float MelodyRipperProcessor::velScale (int part) const { return 0.4f + 1.2f * fxP[(size_t) juce::jlimit (0, 2, part)][14]->load() / 100.0f; }

juce::AudioProcessorValueTreeState::ParameterLayout MelodyRipperProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto choice = [&] (const char* id, const char* name, StringArray items, int def)
    { l.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def)); };
    auto number = [&] (const char* id, const char* name, int lo, int hi, int def)
    { l.add (std::make_unique<AudioParameterInt> (ParameterID { id, 1 }, name, lo, hi, def)); };

    const StringArray soundNames { "Off", "Electric piano", "Pluck", "Bells", "Pad", "Grand piano", "Warm synth", "Lead synth", "Synth bass", "Finger bass", "Upright bass", "808", "Nylon guitar (modelled)", "Steel guitar (recorded)", "Electric guitar (recorded)", "Super saw", "Deep pad", "Organ", "Strings", "Chiptune", "Saw pluck" };
    StringArray genreNames, scaleNames, keys;
    for (const auto& g : genres()) genreNames.add (g.name);
    for (const auto& s : scales()) scaleNames.add (s.name);
    for (int i = 0; i < 12; ++i) keys.add (keyName (i, false));

    // Ids and the order of existing choices are the same as v0.3, so saved projects keep working.
    choice ("genre", "Genre", genreNames, 0);
    choice ("theme", "Finish", { "Ocean", "Purple", "Pink", "Red", "Orange", "Gold", "Green", "Teal", "Mono", "Follows the music" }, 9);
    choice ("source", "Chords from", { "Played chord", "Progression" }, 1);
    number ("parts", "Parts", 1, 7, Chords | Melody | Bass);
    choice ("key", "Key", keys, 0);
    choice ("scale", "Scale", scaleNames, 0);
    number ("density", "Notes", 0, 100, 60);
    number ("leap", "Jumps", 0, 100, 25);
    number ("gate", "Length", 10, 100, 80);
    number ("swing", "Swing", 0, 60, 0);
    number ("lowoct", "Octave", 2, 7, 5);
    number ("range", "Range", 1, 3, 1);
    number ("seed", "Melody seed", 0, 9999, 1);
    choice ("chords", "Number of chords", { "1", "2", "3", "4", "5", "6", "7", "8", "As written" }, 8);
    choice ("barsper", "Chord length", { "1 bar", "2 bars", "Half a bar" }, 0);
    number ("progseed", "Progression seed", 0, 9999, 1);
    // New in v0.4
    number ("repeat", "Repeat", 0, 100, 75);
    number ("human", "Feel", 0, 100, 15);
    choice ("richness", "Chord richness", { "Plain", "Sevenths", "Ninths", "Lush" }, 0);
    choice ("chordstyle", "Chord rhythm", chordStyles(), 0);
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bass", 1 }, "Bass note", true));
    number ("custommask", "Custom scale", 1, 4095, 0xab5);
    choice ("sound", "Built-in sound", soundNames, 5);
    StringArray own { "Same as chords" }; own.addArray (soundNames);
    choice ("melsound", "Melody sound", own, 0);
    choice ("basssound", "Bass", { "Fits the genre (auto)", "Fits the genre", "Finger bass", "Upright bass", "Synth bass", "808" }, 1);
    choice ("bassfeel", "Bass feel", bassFeels(), 0);
    choice ("rate", "Chord speed", { "1/4", "1/8", "1/8 triplet", "1/16" }, 1);
    number ("soundvol", "Sound level", 0, 100, 70);
    number ("chordvol", "Chords level", 0, 125, 100);
    number ("melvol", "Melody level", 0, 125, 100);
    number ("bassvol", "Bass level", 0, 125, 100);
    number ("tone", "Sound tone", 0, 100, 80);
    number ("bloom", "Sound bloom", 0, 100, 0);
    number ("space", "Sound space", 0, 100, 25);
    // New in v0.9: what kind of player the melody is written for
    choice ("instrument", "Melody plays like", { "Anything", "Piano", "Guitar", "Synth lead", "Pluck", "Bells", "Bass", "Strings", "Flute" }, 0);
    // New in v1.0: chord shapes that a guitarist can really hold
    choice ("voicing", "Chord voicing", { "Smooth", "Guitar shapes" }, 0);
    number ("strum", "Strum", 0, 100, 0);
    number ("chuman", "Chord humanize", 0, 100, 0);
    number ("bassdrive", "Bass drive", 0, 100, 30);
    number ("bassseed", "Bass pattern", 0, 9999, 0);
    {   // each part's own sound shaping, for the built-in sound (velocity also shapes the MIDI)
        static const char* const parts[] = { "Chords", "Melody", "Bass" };
        for (int k = 0; k < 3; ++k)
            for (int i = 0; i < numFx; ++i)
            {
                const auto& d = fxDefs()[(size_t) i];
                number ((juce::String ("fx") + "cmb"[k] + d.id).toRawUTF8(), (juce::String (parts[k]) + " " + d.name).toRawUTF8(), 0, 100, k == 2 && juce::String (d.id) == "rvb" ? 0 : d.def);
            }
    }
    choice ("mood", "Melody mood", StringArray (moodNames().data(), (int) moodNames().size()), 0);
    number ("basstreble", "Bass treble", 0, 100, 25);
    number ("bassoct", "Bass octave", 0, 2, 1);
    {   StringArray rolls { "Partner colour", "Same as the window" }; for (const auto& f : look::finishes()) rolls.add (f.name); choice ("rollcolour", "Piano roll colour", rolls, 0); }
    choice ("colourlevel", "How much colour", { "Full colour", "Balanced", "Minimal", "None" }, 0);
    {   // a colour for each genre, or leave it to follow the music
        StringArray tints { "Follow the music" }; for (const auto& f : look::finishes()) tints.add (f.name);
        for (size_t i = 0; i < 24; ++i) choice (("gc" + juce::String ((int) i)).toRawUTF8(), "Genre colour", tints, 0);
    }
    choice ("uimode", "Screen", { "Simple", "Detailed" }, 0);
    choice ("chordmood", "Chord mood", StringArray (moodNames().data(), (int) moodNames().size()), 0);
    choice ("flair", "Runs and flourishes", { "Off", "Auto", "Some", "Lots" }, 0);
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "mutechords", 1 }, "Mute chords", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "mutemelody", 1 }, "Mute melody", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "mutebass", 1 }, "Mute bass", false));
    choice ("genresounds", "Genre sounds", { "Pick for me", "Keep mine" }, 0);
    choice ("endings", "Endings", { "Off", "Sometimes", "Often" }, 0);
    choice ("harmony", "Harmony", { "Off", "3rd above", "6th below", "Octave" }, 0);
    {   // the colours for genres added later go here, at the end, so nothing saved moves
        StringArray tints { "Follow the music" }; for (const auto& f : look::finishes()) tints.add (f.name);
        for (size_t i = 24; i < genres().size(); ++i) choice (("gc" + juce::String ((int) i)).toRawUTF8(), "Genre colour", tints, 0);
    }
    return l;
}

MelodyRipperProcessor::MelodyRipperProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    auto get = [this] (const char* id) { auto* p = apvts.getRawParameterValue (id); jassert (p != nullptr); raw.push_back ({ id, p }); return p; };
    genreP = get ("genre"); sourceP = get ("source"); partsP = get ("parts"); levelP = { get ("chordvol"), get ("melvol"), get ("bassvol") }; soundP = get ("sound"); melSoundP = get ("melsound"); bassSoundP = get ("basssound"); bassFeelP = get ("bassfeel"); progSeedP = get ("progseed"); volP = get ("soundvol"); toneP = get ("tone"); bloomP = get ("bloom"); spaceP = get ("space"); instrumentP = get ("instrument"); voicingP = get ("voicing"); bassSeedP = get ("bassseed"); strumP = get ("strum"); chumanP = get ("chuman"); driveP = get ("bassdrive"); for (int k = 0; k < 3; ++k) for (int i = 0; i < numFx; ++i) fxP[(size_t) k][(size_t) i] = get ((juce::String ("fx") + "cmb"[k] + fxDefs()[(size_t) i].id).toRawUTF8()); moodP = get ("mood"); trebleP = get ("basstreble"); bassOctP = get ("bassoct");
    const char* ids[] = { "key", "scale", "custommask", "density", "leap", "gate", "swing", "repeat", "human", "lowoct", "range", "seed", "chordstyle", "bass", "rate" };
    for (size_t i = 0; i < genP.size(); ++i) genP[i] = get (ids[i]);
    for (auto* id : { "theme", "chords", "barsper", "richness", "uimode", "chordmood", "flair", "harmony", "key" }) get (id);
    muteP = { get ("mutechords"), get ("mutemelody"), get ("mutebass") };

    library(); flow (0, 0, 0, 0, false);       // build the tables now, not on the audio thread
    const juce::ScopedLock sl (modelLock);
    pickProgression();
    rebuild (true);
    syncSigs();
    startTimerHz (30);
}

int MelodyRipperProcessor::param (const char* id) const
{
    for (const auto& r : raw) if (std::strcmp (r.first, id) == 0) return readInt (r.second);
    if (auto* p = apvts.getRawParameterValue (id)) return readInt (p);       // colours, genre colours and the like are read straight from the tree
    jassertfalse;
    return 0;
}

void MelodyRipperProcessor::setParam (const char* id, float value)
{
    if (auto* p = apvts.getParameter (id))
    {
        const float v = p->convertTo0to1 (value);
        if (juce::approximatelyEqual (v, p->getValue())) return;
        p->beginChangeGesture();
        p->setValueNotifyingHost (v);
        p->endChangeGesture();
    }
}

int MelodyRipperProcessor::scaleMaskNow() const
{
    const int i = readInt (genP[1]);
    return (i == customScaleIndex ? readInt (genP[2]) : scales()[(size_t) juce::jlimit (0, (int) scales().size() - 1, i)].mask) | 1;
}

GenSettings MelodyRipperProcessor::settings() const
{
    GenSettings s;
    s.genre = readInt (genreP);
    s.key = readInt (genP[0]);
    s.scaleMask = scaleMaskNow();
    s.density = genP[3]->load() / 100.0f;
    s.leap = genP[4]->load() / 100.0f;
    s.gate = genP[5]->load() / 100.0f;
    s.swing = genP[6]->load() / 100.0f;
    s.repeat = genP[7]->load() / 100.0f;
    s.human = genP[8]->load() / 100.0f;
    s.lowOct = readInt (genP[9]);
    s.range = readInt (genP[10]);
    s.seed = readInt (genP[11]);
    s.chordStyle = readInt (genP[12]);
    s.bass = readInt (genP[13]) != 0;
    s.rate = readInt (genP[14]);
    s.instrument = readInt (instrumentP);
    s.voicing = readInt (voicingP);
    s.bassLine = (readInt (partsP) & Bass) != 0;
    s.bassFeel = readInt (bassFeelP);
    s.chordSeed = readInt (progSeedP);
    s.bassVariant = readInt (bassSeedP);
    s.strum = readInt (strumP); s.chordHuman = readInt (chumanP);
    s.bassOct = readInt (bassOctP) - 1;
    applyMood (s, readInt (moodP)); s.mood = readInt (moodP); s.flair = param ("flair"); s.endings = param ("endings");
    {   // the chords have a mood of their own: it loosens or tightens how the hand plays them
        static const int cm[][2] = { { 0, 0 }, { 8, 4 }, { 25, 20 }, { 18, 6 }, { 30, 14 }, { 12, 6 }, { 10, 6 }, { 14, 10 }, { 22, 8 }, { 4, 2 }, { 18, 14 }, { 12, 4 } };
        const int m = juce::jlimit (0, 11, param ("chordmood"));
        s.strum = juce::jmin (100, s.strum + cm[m][0]); s.chordHuman = juce::jmin (100, s.chordHuman + cm[m][1]);
    }
    const float more = (float) (s.range - 1);                      // a wider range asks for a busier, more wandering tune
    s.density = juce::jmin (1.0f, s.density + 0.07f * more); s.leap = juce::jmin (1.0f, s.leap + 0.10f * more);
    return s;
}

std::array<int, 5> MelodyRipperProcessor::progSig() const
{
    return { param ("genre"), param ("chords"), param ("progseed"), scaleIsMinor() ? 1 : 0, param ("chordmood") };
}

std::array<int, 24> MelodyRipperProcessor::partSig() const
{
    std::array<int, 24> s {};
    for (size_t i = 0; i < genP.size(); ++i) s[i] = readInt (genP[i]);
    s[15] = readInt (instrumentP);
    s[16] = readInt (partsP) & Bass;
    s[17] = readInt (bassFeelP);
    s[18] = readInt (voicingP);
    s[19] = readInt (bassSeedP);
    s[20] = readInt (strumP);
    s[21] = readInt (chumanP) * 16 + param ("chordmood");
    s[22] = readInt (moodP) * 8 + param ("flair") + 64 * param ("endings");
    s[23] = readInt (bassOctP);
    return s;
}

std::array<int, 24> MelodyRipperProcessor::melSig() const
{
    auto s = partSig();
    s[2] = scaleMaskNow();
    s[18] = readInt (genreP) * 2 + readInt (voicingP);
    s[19] = param ("richness") * 10 + param ("barsper");
    return s;
}

// ================================================================= progression
int MelodyRipperProcessor::effectiveType (int semi, int type) const { return enrich (type, semi, model.minorKey, param ("richness")); }

static int plainType (int type)      // strip a chord back to its family
{
    const auto& t = chordType (type);
    if (t.iv[1] == 3) return t.iv[2] == 6 ? 2 : 1;
    if (t.iv[1] == 4 && t.count > 3 && t.iv[3] == 10) return 6;
    return 0;
}

void MelodyRipperProcessor::fillByFlow (std::vector<Slot>& slots, juce::Random& rng, bool minorKey, bool onlyUnlocked) const
{
    std::vector<ProgChord> pool;
    for (const auto& c : palette (minorKey))
    {
        const int t = plainType (c.type);
        bool dup = false;
        for (const auto& q : pool) dup |= q.semi == c.semi && q.type == t;
        if (! dup) pool.push_back ({ c.semi, t, 4.0 });
        if (pool.size() >= 22) break;
    }
    const size_t n = slots.size();
    for (size_t i = 0; i < n; ++i)
    {
        if (onlyUnlocked && slots[i].locked) continue;
        const bool first = i == 0 && ! (onlyUnlocked && n > 1 && slots[n - 1].locked);
        std::vector<float> w (pool.size());
        float total = 0;
        for (size_t k = 0; k < pool.size(); ++k)
        {
            float x = 1.0f / std::sqrt (1.0f + (float) k);
            if (first) x *= pool[k].semi == 0 ? 6.0f : 1.0f;
            else
            {
                const auto& a = slots[(i + n - 1) % n];
                x *= flow (a.semi, a.type, pool[k].semi, pool[k].type, minorKey);
                if (a.semi == pool[k].semi) x *= 0.05f;
            }
            const auto& b = slots[(i + 1) % n];
            if ((onlyUnlocked && b.locked) || i == n - 1) x *= flow (pool[k].semi, pool[k].type, b.semi, b.type, minorKey);
            total += (w[k] = x);
        }
        float r = rng.nextFloat() * total;
        size_t k = 0;
        while (k + 1 < pool.size() && (r -= w[k]) > 0) ++k;
        slots[i].semi = pool[k].semi;
        slots[i].type = pool[k].type;
        slots[i].voicing.clear(); slots[i].chordHand.clear(); slots[i].bassHand.clear(); slots[i].bassByHand = false;
    }
}

void MelodyRipperProcessor::pickProgression()
{
    juce::Random rng ((juce::int64) param ("progseed") * 7919LL + param ("genre") * 101 + 5);
    rng.nextInt(); rng.nextInt();
    const bool minorKey = scaleIsMinor();
    const bool blues = param ("scale") == 7;

    bool anyLocked = false;
    for (const auto& s : model.slots) anyLocked |= s.locked;
    if (anyLocked)
    {
        fillByFlow (model.slots, rng, model.minorKey, true);
        model.name = "Your own blend"; model.note = {};
        return;
    }

    const int want = param ("chords");          // 0-7 = fixed count, 8 = as written
    const int cmood = param ("chordmood");
    if (rng.nextFloat() < 0.28f && ! blues && cmood == 0)
    {
        model.minorKey = minorKey;
        model.slots.assign ((size_t) (want < 8 ? want + 1 : (rng.nextFloat() < 0.6f ? 4 : 8)), Slot {});
        fillByFlow (model.slots, rng, minorKey, false);
        model.name = "Fresh blend"; model.note = "Invented just now";
        return;
    }

    const auto& lib = library();
    const int tags = genres()[(size_t) juce::jlimit (0, (int) genres().size() - 1, param ("genre"))].tags;
    std::vector<int> pool;
    for (int pass = 0; pass < 2 && pool.empty(); ++pass)
        for (int i = 0; i < (int) lib.size(); ++i)
        {
            const auto& p = lib[(size_t) i];
            const bool modeOk = blues ? (p.scale == 7 || p.minor) : p.minor == minorKey;
            if (modeOk && (pass == 1 || (p.tags & tags) != 0) && p.name != model.name) pool.push_back (i);
        }
    int pick = rng.nextInt ((int) pool.size());
    if (cmood != 0 && pool.size() > 1)
    {
        // The chord mood steers which progression is chosen: bright moods favour sunny, open chords, dark ones favour minor, heavy, tense chords.
        static const float target[] = { 0.0f, 0.55f, -0.10f, -0.55f, 0.10f, -0.85f, 0.40f, 0.55f, 0.20f, -0.65f, -0.10f, -0.25f };
        auto bright = [] (const theory::Progression& q)
        {
            float sum = 0, w = 0;
            for (const auto& c : q.chords)
            {
                float f = 0.12f;
                if (c.type >= 0)
                {
                    const auto& t = theory::chordType (c.type);
                    bool b3 = false, n3 = false, b5 = false, n7 = false, rub = false;
                    for (int i = 0; i < t.count; ++i) { const int v = t.iv[i]; b3 |= v == 3; n3 |= v == 4; b5 |= v == 6; n7 |= v == 11; rub |= v == 13 || v == 15 || v == 20; }
                    f = n3 ? 0.62f : b3 ? -0.55f : 0.12f;
                    if (b3 && b5) f = -0.95f;
                    if (n7) f += n3 ? 0.10f : -0.25f;
                    if (rub) f -= 0.35f;
                }
                sum += f * (float) c.beats; w += (float) c.beats;
            }
            return w > 0 ? sum / w : 0.0f;
        };
        const float want = target[juce::jlimit (0, 11, cmood)];
        std::vector<std::pair<float, int>> ranked;
        for (int i : pool) ranked.push_back ({ std::abs (bright (lib[(size_t) i]) - want), i });
        std::sort (ranked.begin(), ranked.end());
        pick = -1;
        const int top = juce::jmin ((int) ranked.size(), 4);
        const int chosen = ranked[(size_t) rng.nextInt (top)].second;
        for (size_t k = 0; k < pool.size(); ++k) if (pool[k] == chosen) pick = (int) k;
        if (pick < 0) pick = 0;
    }
    const auto& p = lib[(size_t) pool[(size_t) pick]];
    model.minorKey = p.minor;
    model.name = p.name; model.note = p.note;
    model.slots.clear();
    const int count = want < 8 ? want + 1 : (int) p.chords.size();
    for (int i = 0; i < count; ++i)
    {
        const auto& c = p.chords[(size_t) i % p.chords.size()];
        model.slots.push_back ({ c.semi, c.type, want < 8 ? 4.0 : c.beats, false, {} });
    }
}

void MelodyRipperProcessor::fitSlots()
{
    if (model.slots.size() > (size_t) maxSlots) model.slots.resize ((size_t) maxSlots);
    double total = 0;
    for (size_t i = 0; i < model.slots.size(); ++i)
    {
        if (total + model.slots[i].beats > maxBeats + 1e-6) { model.slots.resize (juce::jmax<size_t> (1, i)); break; }
        total += model.slots[i].beats;
    }
    if (model.slots.empty()) model.slots.push_back ({});
}

void MelodyRipperProcessor::rebuild (bool melodyToo)
{
    const double beatsBefore = clip.beats;      // how long the loop was, so a kept melody can follow a change of length
    fitSlots();
    const auto s = settings();
    double total = 0;
    for (const auto& sl : model.slots) total += sl.beats;
    const int bp = param ("barsper");
    double f = bp == 1 ? 2.0 : bp == 2 ? 0.5 : 1.0;
    if (total * f > maxBeats) f = 1.0;

    clip.numProg = (int) model.slots.size();
    double at = 0;
    for (int i = 0; i < clip.numProg; ++i)
    {
        const auto& sl = model.slots[(size_t) i];
        ClipChord c;
        c.semi = sl.semi;
        c.type = effectiveType (sl.semi, sl.type);
        c.root = (s.key + sl.semi) % 12;
        c.mask = chordMask (c.root, c.type);
        c.start = at;
        c.beats = sl.beats * f;
        if (! sl.voicing.empty())
        {
            c.hand = true;
            int mask = 0;
            for (int v : sl.voicing)
                if (c.numNotes < (int) c.notes.size())
                {
                    const int pitch = juce::jlimit (48, 96, v + keyShift());
                    c.notes[(size_t) c.numNotes++] = pitch;
                    mask |= 1 << (pitch % 12);
                }
            std::sort (c.notes.begin(), c.notes.begin() + c.numNotes);
            if (s.bass || s.bassLine) mask |= 1 << c.root;
            for (int t = 0; t < numChordTypes(); ++t) if (chordMask (c.root, t) == mask) { c.type = t; break; }
            c.mask = mask;
        }
        at += c.beats;
        clip.prog[(size_t) i] = c;
    }
    clip.beats = at;
    voiceChords (s, clip);
    applyHands (s);
    if (melodyToo && ! model.keep) generateMelody (s, clip);
    else if (clip.numMelody > 0 && beatsBefore > 0.5 && std::abs (clip.beats - beatsBefore) > 1e-6)
    {
        // The chords changed length but the melody stays: bars that are gone lose their notes, and bars that are new get a fresh tune
        if (clip.beats < beatsBefore)
        {
            int n = 0;
            for (int i = 0; i < clip.numMelody; ++i)
                if (clip.melody[(size_t) i].start < clip.beats - 1e-6)
                {
                    auto note = clip.melody[(size_t) i];
                    note.length = juce::jmin (note.length, clip.beats - note.start);
                    clip.melody[(size_t) n++] = note;
                }
            clip.numMelody = n;
        }
        else
        {
            auto fresh = std::make_unique<Clip> (clip);
            generateMelody (s, *fresh);
            for (int i = 0; i < fresh->numMelody && clip.numMelody < (int) clip.melody.size(); ++i)
                if (fresh->melody[(size_t) i].start >= beatsBefore - 1e-6) clip.melody[(size_t) clip.numMelody++] = fresh->melody[(size_t) i];
            std::stable_sort (clip.melody.begin(), clip.melody.begin() + clip.numMelody, [] (const Note& x, const Note& y) { return x.start < y.start; });
        }
    }
    publish();
}

// Swap the pattern for the notes placed by hand, chord by chord.
void MelodyRipperProcessor::applyHands (const GenSettings& s)
{
    auto swap = [&] (auto& notes, int& count, bool bass)
    {
        const std::vector<Note> made (notes.begin(), notes.begin() + count);
        count = 0;
        auto put = [&] (const Note& n) { if (count < (int) notes.size()) notes[(size_t) count++] = n; };
        for (int i = 0; i < clip.numProg; ++i)
        {
            const auto& sl = model.slots[(size_t) i];
            const auto& c = clip.prog[(size_t) i];
            const bool own = bass ? sl.bassByHand : ! sl.chordHand.empty();
            const double f = c.beats / sl.beats;
            bool root = false;
            if (own)
                for (auto n : bass ? sl.bassHand : sl.chordHand)
                {
                    n.start *= f; n.length *= f; n.pitch += keyShift();
                    if (n.start > c.beats - 0.01) continue;
                    if (bass) { while (n.pitch < 24) n.pitch += 12; while (n.pitch > 52) n.pitch -= 12; }
                    else if (n.length < 0) { n.length = -n.length; n.pitch = 36 + c.root; root = true; if (! s.bass || s.bassLine) continue; }        // the root row
                    else n.pitch = juce::jlimit (48, 96, n.pitch);
                    n.start += c.start;
                    n.length = juce::jlimit (0.05, juce::jmax (0.05, clip.beats - n.start), n.length);
                    put (n);
                }
            for (const auto& n : made)
                if (n.start >= c.start - 1e-6 && n.start < c.start + c.beats - 1e-6 && (! own || (! bass && ! root && n.pitch < 48))) put (n);
        }
    };
    bool chords = false, bass = false;
    for (const auto& sl : model.slots) { chords |= ! sl.chordHand.empty(); bass |= sl.bassByHand; }
    if (chords) swap (clip.chords, clip.numChords, false);
    if (! bass || ! s.bassLine) return;
    swap (clip.bass, clip.numBass, true);
    std::stable_sort (clip.bass.begin(), clip.bass.begin() + clip.numBass, [] (const Note& a, const Note& b) { return a.start < b.start; });
    for (int i = 0; i + 1 < clip.numBass; ++i)             // one string: a note ends when the next begins. The slight overlap of a slide is kept
    {
        auto& n = clip.bass[(size_t) i];
        const double gap = clip.bass[(size_t) i + 1].start - n.start;
        if (std::abs (n.length - gap - 0.04) > 0.011) n.length = juce::jlimit (0.03, juce::jmax (0.03, gap), n.length);
    }
}

void MelodyRipperProcessor::setHand (int i, bool bass, std::vector<Note> notes)
{
    const juce::ScopedLock sl (modelLock);
    if (i < 0 || i >= (int) model.slots.size() || i >= clip.numProg) return;
    auto& s = model.slots[(size_t) i];
    const double f = clip.prog[(size_t) i].beats / s.beats;
    std::vector<int> pitches;
    if (notes.size() > 128) notes.resize (128);
    for (auto& n : notes)
    {
        if (! bass && n.pitch >= 48) pitches.push_back (n.pitch - keyShift());
        else if (! bass) n.length = -n.length;             // marks the root, which follows the chord and not the key
        n.pitch -= keyShift(); n.start /= f; n.length /= f;
    }
    s.locked = true;
    if (bass) { s.bassHand = std::move (notes); s.bassByHand = true; rebuild (false); return; }
    if (pitches.empty()) return;
    std::sort (pitches.begin(), pitches.end());
    pitches.erase (std::unique (pitches.begin(), pitches.end()), pitches.end());
    if (pitches.size() > 8) pitches.resize (8);
    s.chordHand = std::move (notes);
    bool same = s.voicing == pitches;
    if (s.voicing.empty())                                 // only the timing changed so far: the tune above can stay
    {
        const auto& c = clip.prog[(size_t) i];
        same = (int) pitches.size() == c.numNotes;
        for (int k = 0; same && k < c.numNotes; ++k) same = pitches[(size_t) k] + keyShift() == c.notes[(size_t) k];
    }
    s.voicing = std::move (pitches);
    rebuild (! same);
}

void MelodyRipperProcessor::choose (const char* id, int value)
{
    pushUndo();
    const juce::ScopedLock sl (modelLock);
    const bool bass = juce::String (id) == "bassfeel";
    bool had = false;
    for (auto& s : model.slots)
    {
        if (bass) { had |= s.bassByHand; s.bassHand.clear(); s.bassByHand = false; }
        else      { had |= ! s.chordHand.empty(); s.chordHand.clear(); }
    }
    setParam (id, (float) value);
    if (had) { syncSigs(); rebuild (true); }
    else regenerateIfNeeded();
}

void MelodyRipperProcessor::publish()
{
    {
        const juce::SpinLock::ScopedLockType sl (handover);
        shared = clip;
        ++sharedVersion;
    }
    ++version;
}

void MelodyRipperProcessor::regenerateIfNeeded()
{
    const juce::ScopedLock sl (modelLock);
    const auto ps = progSig();
    const auto ms = melSig();
    if (ps == lastProg && ms == lastMel) return;

    const int key = param ("key");
    if (key != lastKey && model.keep)          // a kept tune follows the key
    {
        int d = key - lastKey;
        if (d > 6) d -= 12;
        if (d < -5) d += 12;
        for (int i = 0; i < clip.numMelody; ++i)
            clip.melody[(size_t) i].pitch = juce::jlimit (0, 127, clip.melody[(size_t) i].pitch + d);
    }
    if (ps != lastProg) pickProgression();
    syncSigs();
    rebuild (true);
}

// ====================================================================== actions
void MelodyRipperProcessor::clearMelody()
{
    pushUndo();
    const juce::ScopedLock sl (modelLock);
    clip.numMelody = 0;
    model.keep = true;              // an empty lane stays empty until you ask for a tune
    publish();
}

void MelodyRipperProcessor::spin()
{
    if (! spinsChords()) { newMelody(); return; }
    pushUndo();
    const juce::ScopedLock sl (modelLock);
    auto& r = juce::Random::getSystemRandom();
    setParam ("progseed", (float) ((param ("progseed") + 1 + r.nextInt (9998)) % 10000));
    if (! model.keep) setParam ("seed", (float) ((param ("seed") + 1 + r.nextInt (9998)) % 10000));
    pickProgression();
    rebuild (true);
    syncSigs();
}

void MelodyRipperProcessor::newMelody()
{
    pushUndo();
    const juce::ScopedLock sl (modelLock);
    model.keep = false; model.userLock = false;
    setParam ("seed", (float) ((param ("seed") + 1 + juce::Random::getSystemRandom().nextInt (9998)) % 10000));
    rebuild (true);
    syncSigs();
}

void MelodyRipperProcessor::newBass()
{
    pushUndo();
    const juce::ScopedLock sl (modelLock);
    setParam ("bassseed", (float) ((param ("bassseed") + 1 + juce::Random::getSystemRandom().nextInt (9998)) % 10000));
    rebuild (false);                // a new bass never touches the melody
    syncSigs();
}

void MelodyRipperProcessor::spinPart (int part)
{
    if (part == Bass) newBass(); else if (part == Melody) newMelody(); else newChords (false);       // the dice on the chords lane spin only the chords
}

void MelodyRipperProcessor::newChords (bool melodyToo)
{
    pushUndo();
    const juce::ScopedLock sl (modelLock);
    setParam ("progseed", (float) ((param ("progseed") + 1 + juce::Random::getSystemRandom().nextInt (9998)) % 10000));
    pickProgression();
    rebuild (melodyToo);
    syncSigs();
}

void MelodyRipperProcessor::loadProgression (int index, bool append)
{
    pushUndo();
    const juce::ScopedLock sl (modelLock);
    const auto& p = library()[(size_t) juce::jlimit (0, (int) library().size() - 1, index)];
    if (! append)
    {
        const int cur = param ("scale");
        const bool scaleSuits = p.scale == 7 ? cur == 7 : (theory::isMinorMask (scaleMaskNow()) == p.minor && cur != 7);
        if (! scaleSuits) setParam ("scale", (float) p.scale);
        model.slots.clear();
        model.minorKey = p.minor;
        model.name = p.name; model.note = p.note;
    }
    else
    {
        model.name = model.name.containsIgnoreCase (" + ") ? "Your own chain" : model.name + " + " + p.name;
        model.note = {};
    }
    for (const auto& c : p.chords) model.slots.push_back ({ c.semi, c.type, c.beats, false, {} });
    rebuild (true);
    syncSigs();
}

void MelodyRipperProcessor::setGenre (int i)
{
    pushUndo();
    const juce::ScopedLock sl (modelLock);
    const auto& g = genres()[(size_t) juce::jlimit (0, (int) genres().size() - 1, i)];
    setParam ("genre", (float) i);
    setParam ("scale", (float) g.scale);
    setParam ("density", (float) g.density);
    setParam ("leap", (float) g.leap);
    setParam ("gate", (float) g.gate);
    setParam ("swing", (float) g.swing);
    setParam ("repeat", (float) g.repeat);
    setParam ("human", (float) g.human);
    setParam ("lowoct", (float) g.lowOct);
    setParam ("range", (float) g.range);
    setParam ("richness", (float) g.richness);
    setParam ("chordstyle", (float) g.chordStyle);
    // the sounds that suit the genre: { chords, melody } as built-in sound numbers (melody 0 = same as the chords). Experimental leaves yours alone
    static constexpr int fit[][2] = { { 5, 0 }, { 5, 0 }, { 6, 3 }, { 1, 0 }, { 6, 12 }, { 1, 0 }, { 6, 15 }, { 1, 2 }, { 5, 3 }, { 1, 0 }, { 6, 3 }, { 6, 7 },
                                      { 5, 17 }, { 6, 7 }, { 1, 0 }, { 5, 17 }, { 5, 0 }, { 5, 0 }, { 14, 0 }, { 13, 0 }, { 12, 0 }, { 6, 2 }, { 18, 5 }, { 0, 0 },
                                      { 6, 3 }, { 6, 15 }, { 16, 3 }, { 6, 7 }, { 1, 0 }, { 5, 3 }, { 1, 3 }, { 1, 0 } };
    if (param ("genresounds") == 0 && i >= 0 && i < (int) (sizeof (fit) / sizeof (fit[0])) && fit[i][0] != 0)
    {
        setParam ("sound", (float) fit[i][0]);
        setParam ("melsound", (float) (fit[i][1] == 0 ? 0 : fit[i][1] + 1));
    }
    pickProgression();
    rebuild (true);
    syncSigs();
}

void MelodyRipperProcessor::setKey (int k)        { pushUndo(); setParam ("key", (float) k); regenerateIfNeeded(); }
void MelodyRipperProcessor::setScale (int index)  { pushUndo(); setParam ("scale", (float) index); regenerateIfNeeded(); }

void MelodyRipperProcessor::setCustomScale (int mask)
{
    pushUndo();
    setParam ("custommask", (float) (mask | 1));
    setParam ("scale", (float) customScaleIndex);
    regenerateIfNeeded();
}

void MelodyRipperProcessor::setSlotChord (int i, int semi, int type, bool undoable)
{
    if (undoable) pushUndo();
    const juce::ScopedLock sl (modelLock);
    if (i < 0 || i >= (int) model.slots.size()) return;
    auto& s = model.slots[(size_t) i];
    if (s.semi == semi && s.type == type && ! s.edited()) return;
    s.semi = semi; s.type = type; s.voicing.clear(); s.chordHand.clear(); s.bassHand.clear(); s.bassByHand = false;
    if (! model.name.endsWith (", your way")) model.name = model.name.startsWith ("Your own") ? model.name : model.name + ", your way";
    rebuild (true);
}

void MelodyRipperProcessor::setVoicing (int i, std::vector<int> pitches)
{
    const juce::ScopedLock sl (modelLock);
    if (i < 0 || i >= (int) model.slots.size() || pitches.empty()) return;
    std::sort (pitches.begin(), pitches.end());
    pitches.erase (std::unique (pitches.begin(), pitches.end()), pitches.end());
    if (pitches.size() > 8) pitches.resize (8);
    for (auto& v : pitches) v -= keyShift();
    auto& s = model.slots[(size_t) i];
    s.voicing = std::move (pitches);
    s.locked = true;
    rebuild (true);
}

void MelodyRipperProcessor::resetVoicing (int i)
{
    pushUndo();
    const juce::ScopedLock sl (modelLock);
    if (i < 0 || i >= (int) model.slots.size()) return;
    auto& s = model.slots[(size_t) i];
    s.voicing.clear(); s.chordHand.clear(); s.bassHand.clear(); s.bassByHand = false; s.locked = false;
    rebuild (true);
}

void MelodyRipperProcessor::auditionSlot (int i)
{
    const juce::ScopedLock sl (modelLock);
    if (i < 0 || i >= clip.numProg) return;
    const auto& c = clip.prog[(size_t) i];
    if (hears (Bass)) queueAudition (36 + c.root - (c.root >= 4 ? 12 : 0), 95, 1.2f, 3);
    if (! hears (Chords) && hears (Bass)) return;
    for (int k = 0; k < c.numNotes; ++k) queueAudition (c.notes[(size_t) k], 84, 1.2f, 1);
    if (param ("bass") != 0 && ! hears (Bass)) queueAudition (36 + c.root, 88, 1.2f, 1);
}

void MelodyRipperProcessor::setSlotBeats (int i, double beats)
{
    pushUndo();
    const juce::ScopedLock sl (modelLock);
    if (i < 0 || i >= (int) model.slots.size()) return;
    double others = 0;
    for (int k = 0; k < (int) model.slots.size(); ++k) if (k != i) others += model.slots[(size_t) k].beats;
    if (others + beats <= maxBeats) model.slots[(size_t) i].beats = beats;
    rebuild (true);
}

void MelodyRipperProcessor::addSlot()
{
    const juce::ScopedLock sl (modelLock);
    double total = 4;
    for (const auto& s : model.slots) total += s.beats;
    if ((int) model.slots.size() >= maxSlots || total > maxBeats) return;
    pushUndo();
    const auto last = model.slots.back(), first = model.slots.front();
    float best = -1; Slot pick;
    for (const auto& c : palette (model.minorKey))
    {
        const int t = plainType (c.type);
        if (c.semi == last.semi || c.semi == first.semi) continue;
        const float f = flow (last.semi, last.type, c.semi, t, model.minorKey) * flow (c.semi, t, first.semi, first.type, model.minorKey);
        if (f > best) { best = f; pick = { c.semi, t, 4.0, false, {} }; }
    }
    model.slots.push_back (pick);
    rebuild (true);
}

void MelodyRipperProcessor::removeSlot (int i)
{
    const juce::ScopedLock sl (modelLock);
    if (model.slots.size() < 2 || i < 0 || i >= (int) model.slots.size()) return;
    pushUndo();
    model.slots.erase (model.slots.begin() + i);
    rebuild (true);
}

void MelodyRipperProcessor::toggleLock (int i)
{
    const juce::ScopedLock sl (modelLock);
    if (i >= 0 && i < (int) model.slots.size()) model.slots[(size_t) i].locked = ! model.slots[(size_t) i].locked;
    ++version;
}

void MelodyRipperProcessor::setKeepMelody (bool k)
{
    const juce::ScopedLock sl (modelLock);
    model.keep = k; model.userLock = k;
    ++version;
}

void MelodyRipperProcessor::setMelody (const std::vector<Note>& notes)
{
    const juce::ScopedLock sl (modelLock);
    clip.numMelody = juce::jmin (maxMelody, (int) notes.size());
    for (int i = 0; i < clip.numMelody; ++i) clip.melody[(size_t) i] = notes[(size_t) i];
    model.keep = true;
    publish();
}

void MelodyRipperProcessor::respinBars (int firstBar, int lastBar)
{
    pushUndo();
    const juce::ScopedLock sl (modelLock);
    if (clip.numProg == 0) return;
    auto fresh = std::make_unique<Clip> (clip);
    auto s = settings();
    s.seed = 1 + juce::Random::getSystemRandom().nextInt (9999);
    generateMelody (s, *fresh);
    const double from = juce::jmin (firstBar, lastBar) * 4.0, to = juce::jmin (clip.beats, (juce::jmax (firstBar, lastBar) + 1) * 4.0);
    std::vector<Note> out;
    for (int i = 0; i < clip.numMelody; ++i)
    {
        const auto& n = clip.melody[(size_t) i];
        if (n.start < from - 1e-6 || n.start >= to - 1e-6) out.push_back (n);
    }
    for (int i = 0; i < fresh->numMelody; ++i)
    {
        Note n = fresh->melody[(size_t) i];
        if (n.start >= from - 1e-6 && n.start < to - 1e-6) { n.length = juce::jmin (n.length, to - n.start); if (n.length > 0.02 && (int) out.size() < maxMelody) out.push_back (n); }
    }
    std::stable_sort (out.begin(), out.end(), [] (const Note& x, const Note& y) { return x.start < y.start; });
    clip.numMelody = (int) out.size();
    for (int i = 0; i < clip.numMelody; ++i) clip.melody[(size_t) i] = out[(size_t) i];
    model.keep = true;
    publish();
}

// Fresh chord shapes or a fresh bass line for just these bars. The chords themselves and every other bar stay as they are
void MelodyRipperProcessor::respinPartBars (int part, int firstBar, int lastBar)
{
    if (part != Chords && part != Bass) return;
    pushUndo();
    const juce::ScopedLock sl (modelLock);
    if (clip.numProg == 0) return;
    auto fresh = std::make_unique<Clip> (clip);
    auto s = settings();
    auto& rng = juce::Random::getSystemRandom();
    if (part == Chords) s.chordSeed = 1 + rng.nextInt (9998); else s.bassVariant = 1 + rng.nextInt (9998);
    voiceChords (s, *fresh);
    const double from = juce::jmin (firstBar, lastBar) * 4.0, to = juce::jmin (clip.beats, (juce::jmax (firstBar, lastBar) + 1) * 4.0);
    auto splice = [&] (auto& dst, int& nDst, const auto& src, int nSrc, int cap)
    {
        std::vector<Note> out;
        for (int i = 0; i < nDst; ++i) { const auto& n = dst[(size_t) i]; if (n.start < from - 1e-6 || n.start >= to - 1e-6) out.push_back (n); }
        for (int i = 0; i < nSrc; ++i) { Note n = src[(size_t) i]; if (n.start >= from - 1e-6 && n.start < to - 1e-6) { n.length = juce::jmin (n.length, to - n.start); if (n.length > 0.02 && (int) out.size() < cap) out.push_back (n); } }
        std::stable_sort (out.begin(), out.end(), [] (const Note& x, const Note& y) { return x.start < y.start; });
        nDst = (int) out.size();
        for (int i = 0; i < nDst; ++i) dst[(size_t) i] = out[(size_t) i];
    };
    if (part == Chords) splice (clip.chords, clip.numChords, fresh->chords, fresh->numChords, (int) clip.chords.size());
    else                splice (clip.bass, clip.numBass, fresh->bass, fresh->numBass, (int) clip.bass.size());
    publish();
}

// ---- saved melodies: a heart keeps the one you are hearing, so a good one is never lost in the spinning
static juce::String melodyText (const Clip& c)
{
    juce::String s;
    for (int i = 0; i < c.numMelody; ++i) { const auto& n = c.melody[(size_t) i]; s << n.pitch << "," << juce::String (n.start, 4) << "," << juce::String (n.length, 4) << "," << n.velocity << ";"; }
    return s;
}
bool MelodyRipperProcessor::melodyIsSaved() const
{
    const juce::ScopedLock sl (modelLock);
    return clip.numMelody > 0 && favs.contains (melodyText (clip));
}
void MelodyRipperProcessor::toggleSavedMelody()
{
    const juce::ScopedLock sl (modelLock);
    if (clip.numMelody == 0) return;
    const auto t = melodyText (clip);
    while (favMeta.size() < favs.size()) favMeta.add ({});
    if (const int at = favs.indexOf (t); at >= 0) { favs.remove (at); favMeta.remove (at); }
    else
    {
        View v; getView (v);                                        // remember the genre and key it was made in, so the list can say so
        favs.add (t); favMeta.add (juce::String (param ("genre")) + "," + juce::String (param ("key")) + "," + (v.minorKey ? "1" : "0"));
        while (favs.size() > 40) { favs.remove (0); favMeta.remove (0); }
    }
}
void MelodyRipperProcessor::loadSavedMelody (int i)
{
    if (i < 0 || i >= favs.size()) return;
    pushUndo();
    const juce::ScopedLock sl (modelLock);
    clip.numMelody = 0;
    for (const auto& row : juce::StringArray::fromTokens (favs[i], ";", ""))
    {
        const auto f = juce::StringArray::fromTokens (row, ",", "");
        if (f.size() >= 4 && clip.numMelody < maxMelody)
            clip.melody[(size_t) clip.numMelody++] = { juce::jlimit (0, 127, f[0].getIntValue()), juce::jlimit (0.0, maxBeats, f[1].getDoubleValue()), juce::jlimit (0.05, maxBeats, f[2].getDoubleValue()), juce::jlimit (1, 127, f[3].getIntValue()) };
    }
    model.keep = true;
    publish();
}
void MelodyRipperProcessor::clearSavedMelodies() { const juce::ScopedLock sl (modelLock); favs.clear(); favMeta.clear(); }
juce::String MelodyRipperProcessor::savedMelodyName (int i) const
{
    const juce::ScopedLock sl (modelLock);
    if (i < 0 || i >= favs.size()) return {};
    const int notes = favs[i].retainCharacters (";").length();
    const auto f = juce::StringArray::fromTokens (i < favMeta.size() ? favMeta[i] : juce::String(), ",", "");
    if (f.size() < 3) return "Saved melody " + juce::String (i + 1) + " - " + juce::String (notes) + " notes";
    const int g = juce::jlimit (0, (int) genres().size() - 1, f[0].getIntValue());
    return juce::String (genres()[(size_t) g].name) + " - " + theory::keyName (juce::jlimit (0, 11, f[1].getIntValue()), f[2].getIntValue() != 0) + (f[2].getIntValue() != 0 ? " minor" : " major") + " - " + juce::String (notes) + " notes";
}

void MelodyRipperProcessor::varyMelody()
{
    pushUndo();
    const juce::ScopedLock sl (modelLock);
    if (clip.numMelody == 0) return;
    const int sc = theory::rotateMask (scaleMaskNow(), param ("key"));
    auto inSc = [&] (int p) { return ((sc >> ((p % 12) + 12) % 12) & 1) != 0; };
    auto walk = [&] (int p, int d) { for (int q = p + d, k = 0; k < 6; q += d, ++k) if (inSc (q)) return q; return p; };
    auto& rng = juce::Random::getSystemRandom();
    int changed = 0;
    for (int i = 1; i < clip.numMelody; ++i)                // the first note stays, so it is still the same tune
    {
        auto& n = clip.melody[(size_t) i];
        if (rng.nextFloat() >= 0.26f || n.pitch < 36) continue;
        const int d = rng.nextBool() ? 1 : -1;
        int q = walk (n.pitch, d);
        if (rng.nextFloat() < 0.25f) q = walk (q, d);
        if (std::abs (q - n.pitch) <= 5) { n.pitch = q; ++changed; }
    }
    if (changed == 0) { clip.melody[(size_t) (clip.numMelody - 1)].pitch = walk (clip.melody[(size_t) (clip.numMelody - 1)].pitch, rng.nextBool() ? 1 : -1); }
    model.keep = true;
    publish();
}

std::vector<ProgChord> MelodyRipperProcessor::alternatives (int i) const
{
    const juce::ScopedLock sl (modelLock);
    std::vector<ProgChord> out;
    const int n = (int) model.slots.size();
    if (i < 0 || i >= n) return out;
    const auto& me = model.slots[(size_t) i];
    const auto& a = model.slots[(size_t) ((i + n - 1) % n)];
    const auto& b = model.slots[(size_t) ((i + 1) % n)];

    int rich = 0;
    for (const auto& s : model.slots) rich += chordType (s.type).count > 3 ? 1 : -1;

    struct Cand { float score; ProgChord c; };
    std::vector<Cand> cand;
    for (const auto& c : palette (model.minorKey))
    {
        if (c.semi == me.semi && plainType (c.type) == plainType (me.type)) continue;
        if (chordType (c.type).count > 3 != (rich > 0) && plainType (c.type) != 6 && plainType (c.type) != 2) continue;
        if (chordType (c.type).count == 2) continue;
        bool dup = false;
        for (const auto& q : cand) dup |= q.c.semi == c.semi && plainType (q.c.type) == plainType (c.type);
        if (dup) continue;
        cand.push_back ({ flow (a.semi, a.type, c.semi, c.type, model.minorKey) * flow (c.semi, c.type, b.semi, b.type, model.minorKey), c });
    }
    std::stable_sort (cand.begin(), cand.end(), [] (const Cand& x, const Cand& y) { return x.score > y.score; });
    if (cand.size() > 15) cand.resize (15);

    // Best fits sit right next to the current chord, on either side.
    out.resize (cand.size() + 1);
    out[0] = { me.semi, me.type, me.beats };
    size_t up = 1, down = cand.size();
    for (size_t k = 0; k < cand.size(); ++k) out[k % 2 == 0 ? up++ : down--] = cand[k].c;
    return out;
}

// ========================================================================= undo
MelodyRipperProcessor::Memento MelodyRipperProcessor::capture() const
{
    const juce::ScopedLock sl (modelLock);
    Memento m;
    for (auto* id : undoParams) m.params.push_back ({ id, (float) param (id) });
    m.model = model;
    m.model.melody.assign (clip.melody.begin(), clip.melody.begin() + clip.numMelody);
    return m;
}

void MelodyRipperProcessor::restore (const Memento& m)
{
    const juce::ScopedLock sl (modelLock);
    for (const auto& p : m.params) setParam (p.first.toRawUTF8(), p.second);
    model = m.model;
    clip.numMelody = juce::jmin (maxMelody, (int) m.model.melody.size());
    for (int i = 0; i < clip.numMelody; ++i) clip.melody[(size_t) i] = m.model.melody[(size_t) i];
    rebuild (false);
    syncSigs();
}

void MelodyRipperProcessor::pushUndo()
{
    undoStack.push_back (capture());
    if (undoStack.size() > 100) undoStack.erase (undoStack.begin());
    redoStack.clear();
}
void MelodyRipperProcessor::undo()
{
    if (undoStack.empty()) return;
    redoStack.push_back (capture());
    const auto m = undoStack.back(); undoStack.pop_back();
    restore (m);
}
void MelodyRipperProcessor::redo()
{
    if (redoStack.empty()) return;
    undoStack.push_back (capture());
    const auto m = redoStack.back(); redoStack.pop_back();
    restore (m);
}

std::vector<Note> MelodyRipperProcessor::melodyWithHarmony (const Clip& c) const
{
    std::vector<Note> all (c.melody.begin(), c.melody.begin() + c.numMelody);
    const int mode = param ("harmony");
    if (mode > 0)
    {
        const auto extra = harmonyFor (c, mode, scaleMaskNow(), param ("key"));
        all.insert (all.end(), extra.begin(), extra.end());
        std::stable_sort (all.begin(), all.end(), [] (const Note& x, const Note& y) { return x.start < y.start; });
    }
    return all;
}

void MelodyRipperProcessor::getView (View& v) const
{
    const juce::ScopedLock sl (modelLock);
    v.live = param ("source") == 0;
    v.slots = model.slots;
    v.progName = model.name; v.progNote = model.note;
    v.keepMelody = model.userLock;                  // the padlock only shows what the person clicked
    v.melodyHeld = model.keep;
    v.key = param ("key");
    v.scaleMask = scaleMaskNow();
    v.minorKey = model.minorKey;
    if (v.live)
    {
        const juce::SpinLock::ScopedLockType hl (handover);
        v.clip = liveShared;
        v.minorKey = scaleIsMinor();
    }
    else v.clip = clip;
}

// ==================================================================== auditions
void MelodyRipperProcessor::queueAudition (int pitch, int vel, float seconds, int ch)
{
    const auto w = auditionFifo.write (1);
    if (w.blockSize1 > 0) auditions[(size_t) w.startIndex1] = { pitch, vel, seconds, ch };
}
void MelodyRipperProcessor::auditionNote (int pitch, int part) { queueAudition (pitch, 95, part == Bass ? 0.6f : 0.35f, part == Melody ? 2 : part == Bass ? 3 : 1); }
void MelodyRipperProcessor::auditionChord (int semi, int type)
{
    auto tmp = std::make_unique<Clip>();
    auto s = settings();
    s.chordStyle = 0;
    s.bassLine = false;
    tmp->numProg = 1; tmp->beats = 4;
    const int root = (s.key + semi) % 12, t = effectiveType (semi, type);
    tmp->prog[0] = { semi, root, t, chordMask (root, t), 0.0, 4.0 };
    if (hears (Bass) && ! hears (Chords)) { queueAudition (36 + root - (root >= 4 ? 12 : 0), 95, 1.2f, 3); return; }
    voiceChords (s, *tmp);
    for (int i = 0; i < tmp->numChords; ++i) queueAudition (tmp->chords[(size_t) i].pitch, 84, 1.2f, 1);
}

// ====================================================================== export
juce::File MelodyRipperProcessor::writeMidiFile (int which, const juce::File& folder)
{
    auto v = std::make_unique<View>();
    getView (*v);
    const auto& c = v->clip;

    constexpr int tpq = 480;
    const double bpm = juce::jlimit (30.0, 300.0, hostBpm.load());
    juce::MidiFile mf;
    mf.setTicksPerQuarterNote (tpq);
    juce::MidiMessageSequence meta;
    meta.addEvent (juce::MidiMessage::tempoMetaEvent ((int) (60000000.0 / bpm)), 0.0);
    meta.addEvent (juce::MidiMessage::timeSignatureMetaEvent (4, 4), 0.0);

    auto track = [&] (const Note* notes, int n, const char* name, int channel, int part)
    {
        const float lev = (float) level (part) / 100.0f * velScale (part);
        juce::MidiMessageSequence seq (meta);
        seq.addEvent (juce::MidiMessage::textMetaEvent (3, name), 0.0);
        int written = 0;
        for (int i = 0; i < n; ++i)
        {
            if (notes[i].start >= c.beats) continue;
            const double on = std::round (notes[i].start * tpq), off = std::round (juce::jmin (c.beats, notes[i].start + notes[i].length) * tpq);
            seq.addEvent (juce::MidiMessage::noteOn (channel, notes[i].pitch, (juce::uint8) juce::jlimit (1, 127, juce::roundToInt ((float) notes[i].velocity * lev))), on);
            seq.addEvent (juce::MidiMessage::noteOff (channel, notes[i].pitch), juce::jmax (on + 1, off));
            ++written;
        }
        seq.updateMatchedPairs();
        seq.sort();
        if (written > 0) mf.addTrack (seq);
        return written;
    };
    int total = 0;
    const bool many = which != Chords && which != Melody && which != Bass;       // one part alone goes on channel 1
    const auto mh = melodyWithHarmony (c);
    if (which & Melody) total += track (mh.data(), (int) mh.size(), "Melody", 1, 1);
    if (which & Chords) total += track (c.chords.data(), c.numChords, "Chords", many ? 2 : 1, 0);
    if (which & Bass)   total += track (c.bass.data(), c.numBass, "Bass", many ? 3 : 1, 2);
    if (total == 0 || ! folder.createDirectory()) return {};

    const auto scale = scales()[(size_t) juce::jlimit (0, (int) scales().size() - 1, param ("scale"))].name;
    juce::StringArray names;
    if (which & Chords) names.add ("Chords");
    if (which & Melody) names.add ("Melody");
    if (which & Bass)   names.add ("Bass");
    const auto name = names.joinIntoString (", ")
                    + " - " + genres()[(size_t) param ("genre")].name + " - " + keyName (v->key, v->minorKey) + " " + scale
                    + " " + juce::String (param ("seed")) + ".mid";
    const auto file = folder.getChildFile (juce::File::createLegalFileName (name));
    file.deleteFile();
    juce::FileOutputStream os (file);
    if (! os.openedOk() || ! mf.writeTo (os)) return {};
    os.flush();
    return file;
}

// A WAV of one loop, played by the built-in sounds exactly as they are set now, so it can be dropped straight into a song.
// The ring-out of the last notes is folded back onto the start, so the loop repeats without a gap or a click.
juce::File MelodyRipperProcessor::writeAudioFile (int which, const juce::File& folder)
{
    auto v = std::make_unique<View>();
    getView (*v);
    const auto& c = v->clip;
    const double sr = getSampleRate() > 0 ? getSampleRate() : 44100.0;
    const double spb = sr * 60.0 / juce::jlimit (30.0, 300.0, hostBpm.load());
    const int loopN = juce::jmax (1, (int) std::lround (c.beats * spb)), tail = (int) (sr * 3.0), total = loopN + tail;

    struct Ev { int at; juce::MidiMessage m; };
    std::vector<Ev> evs;
    auto add = [&] (const Note* notes, int n, int ch)
    {
        for (int i = 0; i < n; ++i)
        {
            if (notes[i].start >= c.beats) continue;
            const int vel = juce::jlimit (1, 127, juce::roundToInt ((float) notes[i].velocity * velScale (ch - 1)));
            const int on = (int) std::lround (notes[i].start * spb), off = (int) std::lround (juce::jmin (c.beats, notes[i].start + notes[i].length) * spb);
            evs.push_back ({ on, juce::MidiMessage::noteOn (ch, notes[i].pitch, (juce::uint8) vel) });
            evs.push_back ({ juce::jmax (on + 1, off), juce::MidiMessage::noteOff (ch, notes[i].pitch) });
        }
    };
    if (which & Chords) add (c.chords.data(), c.numChords, 1);
    const auto mh = melodyWithHarmony (c);
    if (which & Melody) add (mh.data(), (int) mh.size(), 2);
    if (which & Bass)   add (c.bass.data(), c.numBass, 3);
    if (evs.empty() || ! folder.createDirectory()) return {};
    std::stable_sort (evs.begin(), evs.end(), [] (const Ev& a, const Ev& b) { return a.at != b.at ? a.at < b.at : (a.m.isNoteOff() && ! b.m.isNoteOff()); });

    auto s = std::make_unique<PreviewSynth>();
    s->prepare (sr, 512);
    s->piano.store (piano.get(), std::memory_order_release);
    const int picked = readInt (soundP), chordSound = PreviewSynth::isBass (picked) ? (int) PreviewSynth::Grand : picked, own = readInt (melSoundP);
    static constexpr int basses[] = { PreviewSynth::Finger, PreviewSynth::Finger, PreviewSynth::Finger, PreviewSynth::Upright, PreviewSynth::Bass, PreviewSynth::Sub };
    const int pickB = juce::jlimit (0, 5, readInt (bassSoundP));
    const int bass = chordSound == 0 ? 0 : pickB <= 1 ? genreBassSound (readInt (genreP)) : basses[pickB];
    for (size_t k = 0; k < 3; ++k)
    {
        s->levels[k] = std::pow (levelP[k]->load() / 100.0f, 1.6f);
        auto& f = s->fx[k]; const auto& q = fxP[k]; auto val = [&q] (int i) { return q[(size_t) i]->load() / 100.0f; };
        f = { val (0), val (1), val (2), val (3), val (4), val (5), val (6), val (7), val (8), val (9), val (10), val (11), val (12), val (13) };
    }
    const PreviewSynth::Shape shape { toneP->load() / 100.0f, bloomP->load() / 100.0f, spaceP->load() / 100.0f, driveP->load() / 100.0f, trebleP->load() / 100.0f };

    juce::AudioBuffer<float> out (2, total); out.clear();
    juce::AudioBuffer<float> blk (2, 512);
    juce::MidiBuffer mb;
    size_t e = 0;
    for (int pos = 0; pos < total; pos += 512)
    {
        const int n = juce::jmin (512, total - pos);
        blk.setSize (2, n, false, false, true); blk.clear(); mb.clear();
        while (e < evs.size() && evs[e].at < pos + n) { mb.addEvent (evs[e].m, juce::jmax (0, evs[e].at - pos)); ++e; }
        s->render (blk, mb, chordSound, own > 0 ? own - 1 : chordSound, volP->load() / 100.0f, shape, bass);
        for (int ch = 0; ch < 2; ++ch) out.copyFrom (ch, pos, blk, ch, 0, n);
    }
    for (int ch = 0; ch < 2; ++ch)                              // the ring-out goes back to the start, so the loop is seamless
        for (int i = 0; i < tail && i < loopN; ++i) out.getWritePointer (ch)[i] += out.getReadPointer (ch)[loopN + i];
    const float peak = out.getMagnitude (0, loopN);
    if (peak > 0.97f) out.applyGain (0, loopN, 0.97f / peak);

    juce::StringArray names;
    if (which & Chords) names.add ("Chords");
    if (which & Melody) names.add ("Melody");
    if (which & Bass)   names.add ("Bass");
    const auto scale = scales()[(size_t) juce::jlimit (0, (int) scales().size() - 1, param ("scale"))].name;
    const auto file = folder.getChildFile (juce::File::createLegalFileName (names.joinIntoString (", ") + " - " + genres()[(size_t) param ("genre")].name + " - "
                                           + keyName (v->key, v->minorKey) + " " + scale + " " + juce::String (juce::roundToInt (hostBpm.load())) + " bpm.wav"));
    file.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::FileOutputStream> os (file.createOutputStream());
    if (os == nullptr) return {};
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), sr, 2, 24, {}, 0));
    if (w == nullptr) return {};
    os.release();
    w->writeFromAudioSampleBuffer (out, 0, loopN);
    w.reset();
    return file;
}

// ================================================================= audio thread
void MelodyRipperProcessor::prepareToPlay (double sr, int block)
{
    sampleRate = sr;
    hmBuf.reserve (2 * 512 + 16);
    freePpq = 0.0; expectedPpq = -1.0;
    for (auto& a : active) a.used = false;
    synth.prepare (sr, block);
    synthMidi.ensureSize (16384);
    if (piano == nullptr && ! loader.joinable())
        loader = std::thread ([this] { piano = Piano::get(); synth.piano.store (piano.get(), std::memory_order_release); });
}

bool MelodyRipperProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo() || l.getMainOutputChannelSet() == juce::AudioChannelSet::mono();
}

void MelodyRipperProcessor::buildLiveClip()
{
    int bass = -1, mask = 0;
    for (int n = 0; n < 128; ++n)
        if (held[(size_t) n]) { mask |= 1 << (n % 12); if (bass < 0) bass = n % 12; }
    if (bass < 0) return;

    int root = bass, type = -1;
    for (int c = 0; c < 12 && type < 0; ++c)
    {
        const int r = (bass + c) % 12;
        if (! ((mask >> r) & 1)) continue;
        for (int t = 0; t < numChordTypes(); ++t) if (chordMask (r, t) == mask) { root = r; type = t; break; }
    }
    const auto s = settings();
    liveClip.numProg = 1;
    liveClip.beats = 8.0;
    liveClip.prog[0] = { (root - s.key + 12) % 12, root, type, mask, 0.0, 8.0 };
    voiceChords (s, liveClip);
    generateMelody (s, liveClip);
    livePublishPending = true;
}

void MelodyRipperProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();
    const int numSamples = buffer.getNumSamples();
    if (numSamples == 0) { midi.clear(); return; }

    // ---- chords the user is holding
    bool changed = false;
    for (const auto md : midi)
    {
        const auto m = md.getMessage();
        if (m.isNoteOnOrOff())
        {
            auto& h = held[(size_t) m.getNoteNumber()];
            if (m.isNoteOn() != h) { h = m.isNoteOn(); heldCount += h ? 1 : -1; changed = true; }
        }
        else if (m.isAllNotesOff() || m.isAllSoundOff()) { held.fill (false); heldCount = 0; changed = true; }
    }
    midi.clear();

    const bool live = readInt (sourceP) == 0;
    if (live && heldCount > 0)
    {
        auto sig = partSig();
        sig[18] = readInt (genreP);
        if (changed || sig != liveSig) { liveSig = sig; buildLiveClip(); }
    }

    // ---- swap clips with the editor, only if nobody is in the way
    {
        const juce::SpinLock::ScopedTryLockType tl (handover);
        if (tl.isLocked())
        {
            if (playingVersion != sharedVersion.load()) { playing = shared; playingVersion = sharedVersion.load(); }
            if (livePublishPending) { liveShared = liveClip; livePublishPending = false; ++version; }
        }
    }

    synthMidi.clear();
    auto noteOn = [&] (int pitch, int vel, int at, int ch)
    {
        if (muted (juce::jlimit (0, 2, ch - 1))) return;                 // a muted part stays silent, here and in the other plugin
        const float lev = levelP[(size_t) juce::jlimit (0, 2, ch - 1)]->load() / 100.0f;        // what goes to other plugins carries the level as loudness
        vel = juce::jlimit (1, 127, juce::roundToInt ((float) vel * velScale (ch - 1)));
        midi.addEvent (juce::MidiMessage::noteOn (1, pitch, (juce::uint8) juce::jlimit (1, 127, juce::roundToInt ((float) vel * lev))), at);
        synthMidi.addEvent (juce::MidiMessage::noteOn (ch, pitch, (juce::uint8) juce::jlimit (1, 127, vel)), at);
    };
    auto noteOff = [&] (int pitch, int at, int ch)
    {
        midi.addEvent (juce::MidiMessage::noteOff (1, pitch), at);
        synthMidi.addEvent (juce::MidiMessage::noteOff (ch, pitch), at);
    };
    auto endAll = [&]
    {
        for (auto& a : active)
            if (a.used && a.samples < 0) { noteOff (a.pitch, 0, a.ch); a.used = false; }
    };

    // ---- where are we?
    double bpm = 120.0, ppqStart = freePpq;
    bool hostRuns = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            bpm = pos->getBpm().orFallback (120.0);
            if (bpm <= 1.0) bpm = 120.0;
            if (pos->getIsPlaying())
                if (auto ppq = pos->getPpqPosition()) { ppqStart = *ppq; hostRuns = true; }
        }
    hostBpm.store (bpm);
    hostPlaying.store (hostRuns);

    const bool preview = previewOn.load();
    if (preview && ! prevPreview && ! hostRuns) { freePpq = ppqStart = 0.0; expectedPpq = -1.0; }
    prevPreview = preview;
    if (live != prevLive) { endAll(); prevLive = live; }

    const double perSample = bpm / 60.0 / sampleRate;
    const double ppqEnd = ppqStart + numSamples * perSample;
    auto offsetOf = [&] (double ppq) { return juce::jlimit (0, numSamples - 1, (int) ((ppq - ppqStart) / perSample)); };

    // ---- notes clicked in the editor
    for (auto& a : active)
        if (a.used && a.samples >= 0)
        {
            if (a.samples < numSamples) { noteOff (a.pitch, a.samples, a.ch); a.used = false; }
            else a.samples -= numSamples;
        }
    {
        const auto r = auditionFifo.read (auditionFifo.getNumReady());
        r.forEach ([&] (int i)
        {
            const auto q = auditions[(size_t) i];
            for (auto& a : active) if (a.used && a.pitch == q.pitch) { noteOff (a.pitch, 0, a.ch); a.used = false; }
            for (auto& a : active)
                if (! a.used)
                {
                    a = { true, q.pitch, q.ch, 0.0, (int) (q.seconds * sampleRate) };
                    noteOn (q.pitch, q.vel, 0, q.ch);
                    break;
                }
        });
    }

    const bool run = live ? heldCount > 0 : (hostRuns || preview);
    if (! run)
    {
        endAll();
        running = false;
        expectedPpq = -1.0;
    }
    else
    {
        if (expectedPpq >= 0.0 && std::abs (ppqStart - expectedPpq) > 0.05) endAll();     // the song position jumped
        if (! hostRuns) freePpq = ppqEnd;
        expectedPpq = ppqEnd;
        running = true;

        const Clip& c = live ? liveClip : playing;
        const double loop = juce::jmax (1.0, c.beats);
        loopPosBeats = ppqStart - std::floor (ppqStart / loop) * loop;
        constexpr double eps = 1.0e-7;

        auto finish = [&] (double until)            // let go of everything that ends by then, at its own moment
        {
            for (auto& a : active)
                if (a.used && a.samples < 0 && a.offPpq < until)
                {
                    noteOff (a.pitch, offsetOf (juce::jmax (a.offPpq, a.onPpq, ppqStart)), a.ch);
                    a.used = false;
                }
        };

        auto scan = [&] (const Note* notes, int count, int ch)
        {
            for (int i = 0; i < count; ++i)
            {
                const Note& n = notes[i];
                if (n.start >= loop) continue;
                const double k0 = std::floor ((ppqStart - n.start) / loop);
                for (int k = 0; k < 2; ++k)
                {
                    const double t = (k0 + k) * loop + n.start;
                    if (t < ppqStart - eps || t >= ppqEnd - eps) continue;
                    const int off = offsetOf (t), pitch = juce::jlimit (0, 127, n.pitch);
                    finish (t + 1.0e-6);
                    bool taken = false;             // the same pitch from another part, a hair later in this block: one of them is enough
                    for (auto& a : active)
                        if (a.used && a.pitch == pitch)
                        {
                            if (a.samples < 0 && a.onPpq >= t - eps) { taken = true; continue; }
                            noteOff (pitch, off, a.ch); a.used = false;
                        }
                    if (taken) continue;
                    for (auto& a : active)
                        if (! a.used)
                        {
                            const double end = t + juce::jlimit (0.05, loop, n.length);
                            noteOn (pitch, n.velocity, off, ch);
                            a = { true, pitch, ch, end, -1, t };
                            break;
                        }
                }
            }
        };
        const int on = readInt (partsP);
        if (on & Chords) scan (c.chords.data(), c.numChords, 1);
        if (on & Bass)   scan (c.bass.data(), c.numBass, 3);
        if (on & Melody)
        {
            const int hm = param ("harmony");
            if (hm > 0) { hmBuf.assign (c.melody.begin(), c.melody.begin() + c.numMelody); addHarmony (c, hm, scaleMaskNow(), param ("key"), hmBuf); scan (hmBuf.data(), (int) hmBuf.size(), 2); }
            else scan (c.melody.data(), c.numMelody, 2);
        }
        finish (ppqEnd - eps);
    }

    const int picked = readInt (soundP), chordSound = PreviewSynth::isBass (picked) ? (int) PreviewSynth::Grand : picked, own = readInt (melSoundP);
    static constexpr int basses[] = { PreviewSynth::Finger, PreviewSynth::Finger, PreviewSynth::Finger, PreviewSynth::Upright, PreviewSynth::Bass, PreviewSynth::Sub };
    const int pickB = juce::jlimit (0, 5, readInt (bassSoundP));
    const int bass = chordSound == 0 ? 0 : pickB <= 1 ? genreBassSound (readInt (genreP)) : basses[pickB];
    for (size_t k = 0; k < 3; ++k)
    {
        synth.levels[k] = std::pow (levelP[k]->load() / 100.0f, 1.6f);       // an even fader to the ear
        auto& f = synth.fx[k]; const auto& q = fxP[k]; auto v = [&q] (int i) { return q[(size_t) i]->load() / 100.0f; };
        f = { v (0), v (1), v (2), v (3), v (4), v (5), v (6), v (7), v (8), v (9), v (10), v (11), v (12), v (13) };
    }       // an even fader to the ear
    synth.render (buffer, synthMidi, chordSound, own > 0 ? own - 1 : chordSound,
                  volP->load() / 100.0f,
                  { toneP->load() / 100.0f, bloomP->load() / 100.0f, spaceP->load() / 100.0f, driveP->load() / 100.0f, trebleP->load() / 100.0f }, bass);
}

// ========================================================================= state
void MelodyRipperProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto xml = apvts.copyState().createXml();
    if (xml == nullptr) return;
    xml->deleteAllChildElementsWithTagName ("CLIP");
    auto* c = xml->createNewChildElement ("CLIP");
    const auto m = capture();
    juce::String mel, sl;
    for (const auto& n : m.model.melody)
        mel << n.pitch << "," << juce::String (n.start, 5) << "," << juce::String (n.length, 5) << "," << n.velocity << ";";
    for (const auto& s : m.model.slots)
    {
        sl << s.semi << "," << s.type << "," << juce::String (s.beats, 3) << "," << (s.locked ? 1 : 0);
        if (s.edited()) sl << ",";
        if (! s.voicing.empty()) { for (size_t i = 0; i < s.voicing.size(); ++i) sl << (i ? "." : "") << s.voicing[i]; }
        auto hand = [&sl] (const std::vector<Note>& set) { for (const auto& n : set) sl << n.pitch << ":" << juce::String (n.start, 4) << ":" << juce::String (n.length, 4) << ":" << n.velocity << "/"; };
        if (! s.chordHand.empty() || s.bassByHand) { sl << ","; hand (s.chordHand); sl << "," << (s.bassByHand ? "=" : ""); hand (s.bassHand); }
        sl << ";";
    }
    c->setAttribute ("format", 6);
    c->setAttribute ("melody", mel);
    c->setAttribute ("favs", favs.joinIntoString ("|"));
    c->setAttribute ("favmeta", favMeta.joinIntoString ("|"));
    c->setAttribute ("slots", sl);
    c->setAttribute ("name", m.model.name);
    c->setAttribute ("note", m.model.note);
    c->setAttribute ("minor", m.model.minorKey);
    c->setAttribute ("keep", m.model.keep);
    c->setAttribute ("lock", m.model.userLock);
    c->setAttribute ("width", editorWidth.load());
    copyXmlToBinary (*xml, dest);
}

void MelodyRipperProcessor::setStateInformation (const void* data, int size)
{
    const auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;

    std::unique_ptr<juce::XmlElement> c;
    if (auto* e = xml->getChildByName ("CLIP")) c = std::make_unique<juce::XmlElement> (*e);
    xml->deleteAllChildElementsWithTagName ("CLIP");
    apvts.replaceState (juce::ValueTree::fromXml (*xml));

    if (c == nullptr || c->getIntAttribute ("format", 3) < 5)
    {
        // Projects from before the colour followed the music and the piano arrived
        setParam ("theme", 9);
        if (param ("sound") == 1) setParam ("sound", 5);
        if (param ("tone") == 55) setParam ("tone", 80);
    }

    if (c == nullptr || c->getIntAttribute ("format", 3) < 6)
    {
        // Before 0.7 there was one switch for melody, chords or both, and a bass could take the place of the chords
        auto was = [&] (const char* id, int other) { for (auto* e : xml->getChildIterator()) if (e->getStringAttribute ("id") == id) return juce::roundToInt (e->getDoubleAttribute ("value", other)); return other; };
        const int out = was ("output", c != nullptr && c->getIntAttribute ("format", 3) >= 5 ? 1 : 2), snd = was ("sound", 5), line = was ("basssound", 0);
        const bool only = PreviewSynth::isBass (snd);
        int on = out != 1 ? Melody : 0;
        if (out != 0) on |= only ? Bass : Chords | (was ("bass", 1) != 0 && line > 0 ? Bass : 0);
        setParam ("parts", (float) on);
        if (only) { setParam ("sound", 5); setParam ("basssound", snd == PreviewSynth::Bass ? 4.0f : snd == PreviewSynth::Finger ? 2.0f : snd == PreviewSynth::Upright ? 3.0f : 5.0f); }
        else if (line == 0) setParam ("basssound", 1);
    }

    const juce::ScopedLock sl (modelLock);
    undoStack.clear(); redoStack.clear();
    model = {};
    model.minorKey = scaleIsMinor();
    bool haveMelody = false;
    if (c != nullptr)
    {
        const bool old = c->getIntAttribute ("format", 3) < 4;       // v0.3 stored absolute roots
        for (const auto& row : juce::StringArray::fromTokens (c->getStringAttribute ("slots"), ";", ""))
        {
            const auto f = juce::StringArray::fromTokens (row, ",", "");
            if (f.size() < 2 || model.slots.size() >= (size_t) maxSlots) continue;
            Slot s;
            s.semi = ((f[0].getIntValue() - (old ? param ("key") : 0)) % 12 + 12) % 12;
            s.type = juce::jlimit (0, numChordTypes() - 1, f[1].getIntValue());
            if (f.size() > 3) { s.beats = juce::jlimit (1.0, maxBeats, f[2].getDoubleValue()); s.locked = f[3].getIntValue() != 0; }
            if (f.size() > 4)
                for (const auto& v : juce::StringArray::fromTokens (f[4], ".", ""))
                    if (v.isNotEmpty() && s.voicing.size() < 8) s.voicing.push_back (juce::jlimit (36, 108, v.getIntValue()));
            auto hand = [] (juce::String t, std::vector<Note>& into)
            {
                for (const auto& one : juce::StringArray::fromTokens (t, "/", ""))
                {
                    const auto v = juce::StringArray::fromTokens (one, ":", "");
                    if (v.size() != 4 || into.size() >= 128) continue;
                    const double len = v[2].getDoubleValue();
                    if (std::abs (len) > 0.01) into.push_back ({ juce::jlimit (0, 127, v[0].getIntValue()), juce::jlimit (0.0, maxBeats, v[1].getDoubleValue()), juce::jlimit (-maxBeats, maxBeats, len), juce::jlimit (1, 127, v[3].getIntValue()) });
                }
            };
            if (f.size() > 6) { if (! s.voicing.empty()) hand (f[5], s.chordHand); s.bassByHand = f[6].startsWithChar ('='); if (s.bassByHand) hand (f[6].substring (1), s.bassHand); }
            model.slots.push_back (s);
        }
        favs = juce::StringArray::fromTokens (c->getStringAttribute ("favs"), "|", ""); favs.removeEmptyStrings();
        favMeta = juce::StringArray::fromTokens (c->getStringAttribute ("favmeta"), "|", ""); while (favMeta.size() < favs.size()) favMeta.add ({}); while (favMeta.size() > favs.size()) favMeta.remove (favMeta.size() - 1);
        clip.numMelody = 0;
        for (const auto& row : juce::StringArray::fromTokens (c->getStringAttribute ("melody"), ";", ""))
        {
            const auto f = juce::StringArray::fromTokens (row, ",", "");
            if (f.size() != 4 || clip.numMelody >= maxMelody) continue;
            clip.melody[(size_t) clip.numMelody++] = { juce::jlimit (0, 127, f[0].getIntValue()), juce::jlimit (0.0, maxBeats, f[1].getDoubleValue()),
                                                       juce::jlimit (0.05, maxBeats, f[2].getDoubleValue()), juce::jlimit (1, 127, f[3].getIntValue()) };
            haveMelody = true;
        }
        model.name = c->getStringAttribute ("name", "From your project");
        model.note = c->getStringAttribute ("note");
        if (! old) model.minorKey = c->getBoolAttribute ("minor", model.minorKey);
        model.keep = c->getBoolAttribute ("keep", false);
        model.userLock = c->getBoolAttribute ("lock", false);
        editorWidth = c->getIntAttribute ("width", 0);
    }
    if (model.slots.empty()) pickProgression();
    clip.beats = 0.0;                                   // a loaded project keeps its melody exactly as saved
    rebuild (! haveMelody);
    syncSigs();
}

juce::AudioProcessorEditor* MelodyRipperProcessor::createEditor() { return new MelodyRipperEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    auto* p = new MelodyRipperProcessor();      // a brand new plugin opens on Plugg. A saved project loads its own state over this straight after
    p->setGenre (10);
    p->setParam ("gc10", 2.0f);              // a brand-new plugin opens in purple rather than the warm orange the music colour gives
    return p;
}
