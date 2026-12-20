#pragma once
#include <cstdlib>
#include <memory>
#include <vector>

// The grand piano: one recorded note every three semitones, shared by every copy of the plugin.
struct PianoNote { int note = 0; int frames = 0; std::vector<short> lr; };
struct Piano
{
    std::vector<PianoNote> notes, finger, upright;         // the two basses are recordings too
    std::vector<PianoNote> steel, electricSoft, electricHard;   // a Martin acoustic, and an electric played softly and hard
    const PianoNote* nearest (int note) const { return nearest (notes, note); }
    static const PianoNote* nearest (const std::vector<PianoNote>& set, int note)
    {
        const PianoNote* best = nullptr;
        for (auto& n : set) if (best == nullptr || std::abs (n.note - note) < std::abs (best->note - note)) best = &n;
        return best;
    }
    static constexpr double rate = 44100.0;
    static std::shared_ptr<const Piano> get();      // decodes the first time it is asked for, so call it off the audio thread
};
