#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace
{
    struct ChordType { const char* name; int mask; };

    int maskOf (std::initializer_list<int> intervals)
    {
        int m = 0;
        for (int i : intervals) m |= (1 << i);
        return m;
    }

    const std::vector<ChordType>& chordTypes()
    {
        static const std::vector<ChordType> types = {
            { "",     maskOf ({ 0, 4, 7 }) },
            { "m",    maskOf ({ 0, 3, 7 }) },
            { "dim",  maskOf ({ 0, 3, 6 }) },
            { "aug",  maskOf ({ 0, 4, 8 }) },
            { "sus2", maskOf ({ 0, 2, 7 }) },
            { "sus4", maskOf ({ 0, 5, 7 }) },
            { "7",    maskOf ({ 0, 4, 7, 10 }) },
            { "maj7", maskOf ({ 0, 4, 7, 11 }) },
            { "m7",   maskOf ({ 0, 3, 7, 10 }) },
        };
        return types;
    }

    const char* noteNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

    constexpr double stepLengthBeats = 0.5;   // 8th notes
}

MelodyRipperProcessor::MelodyRipperProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
}

void MelodyRipperProcessor::prepareToPlay (double sr, int)
{
    sampleRate = sr;
    freeRunPpq = 0.0;
    lastNote = -1;
}

bool MelodyRipperProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        || layouts.getMainOutputChannelSet() == juce::AudioChannelSet::mono();
}

void MelodyRipperProcessor::detectChord()
{
    chordRoot = -1;
    chordType = -1;
    if (held.empty()) return;

    int mask = 0;
    for (int n : held) mask |= (1 << (n % 12));

    const int bass = *held.begin() % 12;
    std::vector<int> candidates { bass };
    for (int r = 0; r < 12; ++r)
        if (r != bass && (mask >> r) & 1) candidates.push_back (r);

    const auto& types = chordTypes();
    for (int r : candidates)
    {
        int rel = 0;
        for (int i = 0; i < 12; ++i)
            if ((mask >> ((r + i) % 12)) & 1) rel |= (1 << i);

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
    if (r >= 0 && t >= 0)
        return juce::String (noteNames[r]) + chordTypes()[(size_t) t].name;
    if (! held.empty())
        return "?";
    return "-";
}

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
        if (msg.isNoteOn())                 { held.insert (msg.getNoteNumber()); changed = true; }
        else if (msg.isNoteOff())           { held.erase (msg.getNoteNumber());  changed = true; }
        else if (msg.isAllNotesOff() || msg.isAllSoundOff()) { held.clear(); changed = true; }
    }
    if (changed) detectChord();

    // Input chords are consumed, not passed through. Only our melody goes out.
    midi.clear();

    // 2. If no chord is held, end any sounding note
    if (held.empty())
    {
        if (lastNote >= 0)
        {
            midi.addEvent (juce::MidiMessage::noteOff (1, lastNote), 0);
            lastNote = -1;
        }
        return;
    }

    // 3. Work out where we are in the song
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

    const double ppqPerSample = bpm / 60.0 / sampleRate;
    const double ppqEnd = ppqStart + numSamples * ppqPerSample;
    if (! playing) freeRunPpq = ppqEnd;

    // 4. Build a simple up-and-down arpeggio from the held chord (placeholder melody)
    std::vector<int> pcs;
    for (int n : held) pcs.push_back (n % 12);
    std::sort (pcs.begin(), pcs.end());
    pcs.erase (std::unique (pcs.begin(), pcs.end()), pcs.end());

    const int root = chordRoot.load() >= 0 ? chordRoot.load() : pcs.front();
    const int base = 60 + ((root + 6) % 12) - 6;

    std::vector<int> tones;
    for (int pc : pcs) tones.push_back (base + ((pc - root + 12) % 12));
    std::sort (tones.begin(), tones.end());
    const size_t k = tones.size();
    for (size_t i = 0; i < k; ++i) tones.push_back (tones[i] + 12);

    const int period = tones.size() > 1 ? 2 * ((int) tones.size() - 1) : 1;

    // 5. Fire any step boundaries that fall inside this block
    long long step = (long long) std::ceil (ppqStart / stepLengthBeats - 1.0e-9);
    for (;; ++step)
    {
        const double stepPpq = step * stepLengthBeats;
        if (stepPpq >= ppqEnd) break;

        int offset = (int) ((stepPpq - ppqStart) / ppqPerSample);
        offset = juce::jlimit (0, numSamples - 1, offset);

        if (lastNote >= 0)
            midi.addEvent (juce::MidiMessage::noteOff (1, lastNote), offset);

        int idx = (int) (((step % period) + period) % period);
        if (idx >= (int) tones.size()) idx = period - idx;   // ping-pong back down
        const int note = juce::jlimit (0, 127, tones[(size_t) idx]);

        midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), offset);
        lastNote = note;
    }
}

juce::AudioProcessorEditor* MelodyRipperProcessor::createEditor()
{
    return new MelodyRipperEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MelodyRipperProcessor();
}
