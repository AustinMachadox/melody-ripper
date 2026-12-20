#include "Piano.h"
#include "BinaryData.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <mutex>

std::shared_ptr<const Piano> Piano::get()
{
    static std::mutex m;
    static std::weak_ptr<const Piano> shared;
    const std::lock_guard<std::mutex> lock (m);
    if (auto p = shared.lock()) return p;

    auto piano = std::make_shared<Piano>();
    juce::OggVorbisAudioFormat ogg;
    auto load = [&] (const char* prefix, int from, int to, std::vector<PianoNote>& into)
    {
    for (int n = from; n <= to; ++n)
    {
        const auto name = juce::String (prefix) + juce::String (n).paddedLeft ('0', 3) + "_ogg";
        int size = 0;
        const char* data = BinaryData::getNamedResource (name.toRawUTF8(), size);
        if (data == nullptr) continue;
        std::unique_ptr<juce::AudioFormatReader> r (ogg.createReaderFor (new juce::MemoryInputStream (data, (size_t) size, false), true));
        if (r == nullptr) continue;
        juce::AudioBuffer<float> b (2, (int) r->lengthInSamples);
        r->read (&b, 0, b.getNumSamples(), 0, true, true);
        PianoNote out;
        out.note = n; out.frames = b.getNumSamples();
        out.lr.resize ((size_t) out.frames * 2);
        for (int i = 0; i < out.frames; ++i)
            for (int c = 0; c < 2; ++c)
                out.lr[(size_t) (i * 2 + c)] = (short) juce::roundToInt (juce::jlimit (-1.0f, 1.0f, b.getSample (c, i)) * 32767.0f);
        into.push_back (std::move (out));
    }
    };
    load ("p", 24, 108, piano->notes);
    load ("f", 26, 52, piano->finger);
    load ("u", 26, 52, piano->upright);
    load ("s", 40, 83, piano->steel);
    load ("e", 37, 86, piano->electricSoft);
    load ("h", 37, 86, piano->electricHard);
    shared = piano;
    return piano;
}
