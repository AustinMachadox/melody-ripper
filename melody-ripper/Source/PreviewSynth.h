#pragma once
#include "Piano.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include <cmath>

// The built-in sounds. Chords arrive on channel 1 and the melody on channel 2, and each can have its own sound.
class PreviewSynth
{
public:
    enum Sound { Off, Electric, Pluck, Bells, Pad, Grand, Warm, Lead, Bass, Finger, Upright, Sub, Guitar, SteelGtr, ElecGtr, numSounds };
    static bool isBass (int s) { return s >= Bass && s <= Sub; }
    struct Shape { float tone = 0.8f, bloom = 0.0f, space = 0.25f, drive = 0.0f; };

    std::atomic<const Piano*> piano { nullptr };       // null until the recordings are decoded

    void prepare (double rate, int block = 4096)
    {
        lowEnd.assign ((size_t) juce::jmax (4096, block), 0.0f); lowTone = 0;
        sr = rate; room.setSampleRate (rate); room.reset(); low[0] = low[1] = 0;
        for (auto& v : voices) v.on = false;
        level = 0.0f;
    }

    std::array<float, 3> levels { 1, 1, 1 };           // chords, melody, bass: set before each render

    void render (juce::AudioBuffer<float>& out, const juce::MidiBuffer& midi, int chordSound, int melodySound, float volume, Shape sh, int bassSound = Off)
    {
        shape = sh;
        const int n = out.getNumSamples();
        split = n <= (int) lowEnd.size();
        if (split) std::fill (lowEnd.begin(), lowEnd.begin() + n, 0.0f);
        int pos = 0;
        for (const auto m : midi)
        {
            const int at = juce::jlimit (0, n, m.samplePosition);
            renderSpan (out, pos, at - pos, volume);
            pos = at;
            const auto* d = m.data;
            if (m.numBytes < 3) continue;
            const int st = d[0] & 0xf0, ch = d[0] & 0x0f;
            const int sound = ch == 1 ? melodySound : ch == 2 ? bassSound : chordSound;
            if (st == 0x90 && d[2] > 0)            { if (sound != Off) start (d[1], (float) d[2] / 127.0f, sound, ch); }
            else if (st == 0x80 || st == 0x90)     stop (d[1], ch);
        }
        renderSpan (out, pos, n - pos, volume);

        juce::Reverb::Parameters rp;
        rp.roomSize = 0.45f + 0.45f * shape.space; rp.damping = 0.45f; rp.width = 1.0f;
        rp.wetLevel = 0.30f * shape.space; rp.dryLevel = 0.5f;          // the reverb doubles dry, so 0.5 leaves it alone
        room.setParameters (rp);
        if (out.getNumChannels() > 1) room.processStereo (out.getWritePointer (0), out.getWritePointer (1), n);
        else                          room.processMono (out.getWritePointer (0), n);
        for (int c = 0; c < juce::jmin (2, out.getNumChannels()); ++c)
        {
            auto* d = out.getWritePointer (c);
            if (split) for (int i = 0; i < n; ++i) d[i] += lowEnd[(size_t) i];     // the bass stays out of the reverb, so it never turns to mud
            for (int i = 0; i < n; ++i) d[i] = juce::jlimit (-1.0f, 1.0f, d[i]);
        }
    }

private:
    struct Voice
    {
        bool on = false, held = false;
        int note = 0, kind = 1, ch = 0;
        float vel = 0, env = 0, t = 0, pan = 0;
        double p1 = 0, p2 = 0, p3 = 0, inc = 0, goal = 0;
        bool choke = false;
        float ic1 = 0, ic2 = 0;                        // filter memory
        const PianoNote* rec = nullptr; double at = 0, speed = 1;
        float lp[2] {};
        // acoustic guitar: a plucked string (a delay line with loss) and the wooden body it rings
        std::array<float, 2048> ks {};
        int ksLen = 2, ksPos = 0; float ksApX = 0, ksApY = 0, ksApA = 0, loopGain = 0.99f;
        float bodyLow[2] {}, bodyBand[2] {};
    };
    std::array<Voice, 48> voices;
    std::array<float, 3> levelNow { 1, 1, 1 };         // glides to the level asked for, so moving a fader never clicks
    Shape shape;
    juce::Reverb room;
    float low[2] {}, lowTone = 0;
    std::vector<float> lowEnd; bool split = false;
    double sr = 44100.0;
    float level = 0.0f;

    static size_t part (const Voice& v) { return (size_t) juce::jlimit (0, 2, v.ch); }
    float easing() const { return 1.0f - std::exp ((float) (-1.0 / (sr * 0.012))); }

    void start (int note, float vel, int kind, int ch)
    {
        const Piano* p = piano.load (std::memory_order_acquire);
        if (kind == Grand && (p == nullptr || p->notes.empty())) kind = Electric;      // still loading

        if ((kind == Finger || kind == Upright) && (p == nullptr || p->finger.empty() || p->upright.empty())) kind = Bass;
        if (kind == SteelGtr && (p == nullptr || p->steel.empty())) kind = Guitar;                 // still loading: the modelled string stands in
        if (kind == ElecGtr && (p == nullptr || p->electricSoft.empty() || p->electricHard.empty())) kind = Guitar;
        const double inc = 440.0 * std::pow (2.0, (note - 69) / 12.0) / sr;
        if (ch == 2)                                                                   // one string: a new note takes over from the last
            for (auto& v : voices)
                if (v.on && v.ch == 2 && ! v.choke)
                {
                    if (v.held && v.kind == kind && (kind == Sub || kind == Bass)) { v.note = note; v.goal = inc; return; }   // still held: slide there
                    v.choke = true; v.held = false;
                }

        Voice* pick = &voices[0];
        for (auto& v : voices) { if (! v.on) { pick = &v; break; } if (v.env < pick->env) pick = &v; }
        *pick = {};
        pick->on = pick->held = true; pick->note = note; pick->kind = kind; pick->ch = ch; pick->vel = vel * vel;
        pick->inc = pick->goal = inc;
        pick->pan = juce::jlimit (-0.5f, 0.5f, (float) (note - 64) / 60.0f);
        if (isBass (kind)) pick->pan = 0;
        if (kind == Guitar)
        {
            const double f = 440.0 * std::pow (2.0, (note - 69) / 12.0);
            const double d = sr / f - 0.5;                                  // the two-point average delays by half a sample
            pick->ksLen = juce::jlimit (2, 2047, (int) std::floor (d));
            const double frac = d - (double) pick->ksLen;
            pick->ksApA = (float) ((1.0 - frac) / (1.0 + frac));
            const float t60 = juce::jlimit (1.1f, 4.2f, 4.6f - (float) note * 0.035f);        // low strings ring longer
            pick->loopGain = (float) std::pow (10.0, -3.0 / (t60 * f));
            // the pluck: noise shaped by how hard it is hit and where on the string, with the DC taken out
            juce::Random r ((juce::int64) (note * 7919 + (int) (vel * 1000.0f) + (int) (pick->t * 0) + 11));
            const int n = pick->ksLen;
            const float soft = 0.25f + 0.65f * (1.0f - std::sqrt (vel));       // 0 bright, 1 mellow
            float prev = 0, mean = 0;
            for (int i = 0; i < n; ++i) { const float x = r.nextFloat() * 2.0f - 1.0f; prev += (1.0f - soft) * (x - prev); pick->ks[(size_t) i] = prev; }
            const int at = juce::jmax (1, (int) ((0.12f + 0.08f * (float) (note % 5) / 4.0f) * (float) n));
            for (int i = n - 1; i >= 0; --i) pick->ks[(size_t) i] -= 0.7f * pick->ks[(size_t) ((i + n - at) % n)];
            for (int i = 0; i < n; ++i) mean += pick->ks[(size_t) i];
            mean /= (float) n;
            float peak = 0.001f;
            for (int i = 0; i < n; ++i) { pick->ks[(size_t) i] -= mean; peak = juce::jmax (peak, std::abs (pick->ks[(size_t) i])); }
            for (int i = 0; i < n; ++i) pick->ks[(size_t) i] /= peak;
            pick->env = 1.0f; pick->vel = vel;
        }
        if (kind == Grand || kind == Finger || kind == Upright || kind == SteelGtr || kind == ElecGtr)
        {
            const auto& set = kind == Grand ? p->notes : kind == Finger ? p->finger : kind == Upright ? p->upright : kind == SteelGtr ? p->steel : vel < 0.62f ? p->electricSoft : p->electricHard;
            pick->rec = Piano::nearest (set, note);
            pick->speed = std::pow (2.0, (note - pick->rec->note) / 12.0) * Piano::rate / sr;
            pick->env = 1.0f;
        }
    }
    void stop (int note, int ch) { for (auto& v : voices) if (v.on && v.held && v.note == note && v.ch == ch) { v.held = false; return; } }

    static float blep (double p, double inc)
    {
        if (p < inc)       { const auto x = (float) (p / inc);             return x + x - x * x - 1.0f; }
        if (p > 1.0 - inc) { const auto x = (float) ((p - 1.0) / inc);     return x * x + x + x + 1.0f; }
        return 0.0f;
    }
    static float saw (double p, double inc) { return (float) (2.0 * p - 1.0) - blep (p, inc); }
    static void turn (double& p, double inc) { p += inc; if (p >= 1.0) p -= std::floor (p); }

    void renderPiano (Voice& v, float* L, float* R, int num)
    {
        const float dt = (float) (1.0 / sr);
        const bool guitar = v.kind == SteelGtr || v.kind == ElecGtr;
        const bool bass = v.kind == Finger || v.kind == Upright;
        const float release = v.choke ? 0.012f : guitar ? 0.14f + shape.bloom * 0.6f : bass ? 0.07f + shape.bloom * 0.3f : v.note > 88 ? 0.8f : 0.22f + shape.bloom * 0.8f;
        const float relMul = std::exp (-dt / release);
        const float gain = (guitar ? (v.kind == ElecGtr ? 0.65f : 0.6f) : bass ? (v.kind == Finger ? 1.15f : 1.6f) : 1.35f) * (guitar ? 0.45f + 0.55f * v.vel : 0.30f + 0.70f * v.vel);
        const float cut = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * (guitar ? 2600.0f + 9000.0f * v.vel : bass ? 700.0f + 3600.0f * v.vel : 1800.0f + 15000.0f * v.vel) * dt);   // softer touch, softer tone
        const float rise = shape.bloom * shape.bloom * 0.9f, ease = easing(), want = levels[part (v)];
        float lev = levelNow[part (v)];
        for (int i = 0; i < num; ++i)
        {
            const int k = (int) v.at;
            if (k + 2 >= v.rec->frames || v.env < 0.0004f) { v.on = false; return; }
            const float f = (float) (v.at - k);
            const short* s = &v.rec->lr[(size_t) (juce::jmax (0, k - 1) * 2)];
            const int step = k > 0 ? 1 : 0;
            v.t += dt;
            if (! v.held) v.env *= relMul;
            const float e = v.env * gain * (rise > 0.0f ? juce::jmin (1.0f, v.t / rise) : 1.0f) / 32768.0f;
            float out[2];
            for (int c = 0; c < 2; ++c)
            {
                const float a = s[c], b = s[2 * step + c], d = s[2 * (step + 1) + c], h = s[2 * (step + 2) + c];
                const float y = b + 0.5f * f * (d - a + f * (2 * a - 5 * b + 4 * d - h + f * (3 * (b - d) + h - a)));     // Hermite
                v.lp[c] += cut * (y * e - v.lp[c]);
                out[c] = v.lp[c];
            }
            lev += (want - lev) * ease;
            L[i] += out[0] * lev; if (R) R[i] += out[1] * lev;
            v.at += v.speed;
        }
    }

    void renderGuitar (Voice& v, float* L, float* R, int num)
    {
        const float dt = (float) (1.0 / sr);
        const float release = v.choke ? 0.012f : 0.16f + shape.bloom * 0.6f;
        const float relMul = std::exp (-dt / release);
        const float gain = 0.62f * (0.35f + 0.65f * v.vel);
        const float ease = easing(), want = levels[part (v)];
        float lev = levelNow[part (v)];
        const float fa = 2.0f * std::sin (juce::MathConstants<float>::pi * 98.0f / (float) sr), fb = 2.0f * std::sin (juce::MathConstants<float>::pi * 205.0f / (float) sr);
        const float gl = 1.0f - v.pan * 0.6f, gr = 1.0f + v.pan * 0.6f;
        for (int i = 0; i < num; ++i)
        {
            v.t += dt;
            if (! v.held) v.env *= relMul;
            const int nx = v.ksPos + 1 == v.ksLen ? 0 : v.ksPos + 1;
            const float y = v.ks[(size_t) v.ksPos];
            const float avg = v.loopGain * 0.5f * (y + v.ks[(size_t) nx]);
            const float ap = v.ksApA * (avg - v.ksApY) + v.ksApX;           // tunes the string between whole samples
            v.ksApX = avg; v.ksApY = ap;
            v.ks[(size_t) v.ksPos] = ap;
            v.ksPos = nx;

            // the body: the air in the box and the top plate, two broad resonances
            float body = 0.0f;
            for (int k = 0; k < 2; ++k)
            {
                const float f = k == 0 ? fa : fb;
                v.bodyLow[k] += f * v.bodyBand[k];
                const float high = y - v.bodyLow[k] - 0.35f * v.bodyBand[k];
                v.bodyBand[k] += f * high;
                body += v.bodyBand[k] * (k == 0 ? 0.55f : 0.40f);
            }
            const float s = (y * 0.85f + body) * v.env * gain;
            lev += (want - lev) * ease;
            L[i] += s * lev * gl; if (R) R[i] += s * lev * gr;
        }
        if ((! v.held && v.env < 0.0004f) || v.t > 9.0f) v.on = false;
    }

    void renderSpan (juce::AudioBuffer<float>& out, int from, int num, float volume)
    {
        if (num <= 0) return;
        auto* L = out.getWritePointer (0, from);
        auto* R = out.getNumChannels() > 1 ? out.getWritePointer (1, from) : nullptr;
        constexpr float tau = juce::MathConstants<float>::twoPi;
        const float dt = (float) (1.0 / sr);

        for (auto& v : voices)
        {
            if (! v.on) continue;
            const bool dry = v.ch == 2 && split;                    // the bass part has its own path
            float* VL = dry ? lowEnd.data() + from : L; float* VR = dry ? nullptr : R;
            if (v.rec != nullptr) { renderPiano (v, VL, VR, num); continue; }
            if (v.kind == Guitar) { renderGuitar (v, VL, VR, num); continue; }

            float attack = 0.003f, decay = 1.1f, release = 0.13f;
            switch (v.kind)
            {
                case Pluck: decay = 0.45f; break;
                case Bells: decay = 3.2f; release = 0.7f; break;
                case Pad:   attack = 0.18f; decay = 9.0f; release = 0.5f; break;
                case Warm:  attack = 0.02f; decay = 6.0f; release = 0.28f; break;
                case Lead:  attack = 0.006f; decay = 5.0f; release = 0.10f; break;
                case Bass:  attack = 0.004f; decay = 1.6f; release = 0.09f; break;
                case Sub:   attack = 0.002f; decay = 1.9f; release = 0.06f; break;
                default: break;
            }
            if (v.choke) release = 0.012f;
            attack += shape.bloom * shape.bloom * 0.9f;
            release += shape.bloom * 0.8f;
            const float relMul = std::exp (-dt / release), decMul = std::exp (-dt / (decay * (v.note > 72 ? 0.75f : 1.15f)));
            const float gain = 0.15f * (0.25f + 0.75f * v.vel) * (v.kind == Sub ? 1.9f : v.kind == Bass ? 2.5f : v.note < 48 && v.kind != Bass ? 0.9f : 1.0f);
            const float gl = gain * (1.0f - v.pan * 0.6f), gr = gain * (1.0f + v.pan * 0.6f);
            const bool synth = v.kind >= Warm && v.kind != Sub;
            const double r2 = v.kind == Bells ? 6.97 : v.kind == Pad ? 1.004 : v.kind == Warm ? 1.006 : v.kind == Lead ? 1.003 : v.kind == Bass ? 0.5 : 1.0;
            const double glide = 1.0 - std::exp (-dt / 0.045);
            const double r3 = v.kind == Pad ? 0.997 : v.kind == Warm ? 0.9945 : v.kind == Bells ? 4.0 : 14.0;

            float a1 = 0, a2 = 0, a3 = 0;
            const float ease = easing(), want = levels[part (v)];
            float lev = levelNow[part (v)];
            for (int i = 0; i < num; ++i)
            {
                v.t += dt;
                v.inc += (v.goal - v.inc) * glide;
                if (v.held && v.t < attack) v.env = v.t / attack;
                else v.env *= v.held ? decMul : relMul;
                float s;
                if (synth)
                {
                    if ((i & 15) == 0)
                    {
                        const float f0 = (float) (v.inc * sr);
                        const float sweep = std::exp (-v.t / (v.kind == Bass ? 0.16f : 0.45f));
                        const float hz = v.kind == Bass ? f0 * 2.0f + 200.0f + 900.0f * sweep * v.vel
                                       : v.kind == Lead ? f0 * 3.5f + 900.0f + 2600.0f * sweep * v.vel
                                                        : f0 * 2.0f + 500.0f + 1900.0f * sweep * v.vel;
                        const float g = std::tan (juce::MathConstants<float>::pi * juce::jmin (0.45f, hz * dt)), k = v.kind == Bass ? 1.0f : 1.25f;
                        a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
                    }
                    if (v.kind == Warm)      s = 0.42f * (saw (v.p1, v.inc) + saw (v.p2, v.inc * r2) + saw (v.p3, v.inc * r3));
                    else if (v.kind == Lead) { double q = v.p1 + 0.36; if (q >= 1.0) q -= 1.0; s = 0.8f * (saw (v.p1, v.inc) - saw (q, v.inc)) + 0.25f * saw (v.p2, v.inc * r2); }
                    else                     s = 0.75f * saw (v.p1, v.inc) + 0.9f * std::sin ((float) v.p1 * tau) + 0.25f * std::sin ((float) v.p2 * tau);
                    const float v3 = s - v.ic2, v1 = a1 * v.ic1 + a2 * v3, v2 = v.ic2 + a2 * v.ic1 + a3 * v3;
                    v.ic1 = 2 * v1 - v.ic1; v.ic2 = 2 * v2 - v.ic2;
                    s = v2 * (v.kind == Bass ? 1.25f : 0.95f);
                }
                else
                {
                    const float a = (float) v.p1 * tau, b = (float) v.p2 * tau, c = (float) v.p3 * tau;
                    switch (v.kind)
                    {
                        case Sub:   { const float y = std::sin (a) * (1.15f + 0.9f * v.vel * std::exp (-v.t / 0.25f)); s = y - y * y * y * 0.10f; break; }     // a little warmth, so small speakers hear it
                        case Pluck: s = std::sin (a) + v.env * (0.5f * std::sin (2 * a) + 0.33f * v.env * std::sin (3 * a) + 0.2f * v.env * std::sin (5 * a)); break;
                        case Bells:     // measured from a real F4 bell: a strong fundamental, faint 2nd and 3rd partials and a bright ping near 7x that dies in a moment
                        {
                            const float soft = std::exp (-v.t / 1.1f), ping = std::exp (-v.t / 0.13f);
                            const bool room = v.inc * 6.97 < 0.45;
                            s = 0.9f * std::sin (a) + 0.17f * soft * std::sin (2 * a) + 0.22f * soft * std::sin (3 * a)
                              + (v.inc * 4.0 < 0.45 ? 0.16f * std::exp (-v.t / 0.5f) * std::sin (c) : 0.0f)
                              + (room ? (0.38f * ping + 0.06f * soft) * std::sin (b) * (0.5f + 0.5f * v.vel) : 0.0f);
                            break;
                        }
                        case Pad:   s = 0.5f * (std::sin (a + 0.35f * std::sin (a)) + std::sin (b + 0.35f * std::sin (b))) + 0.15f * std::sin (2 * c); break;
                        default:    s = std::sin (a + (0.35f + 1.3f * v.env * v.env * v.vel) * std::sin (b)) + 0.10f * v.env * v.env * v.env * std::sin (c); break;
                    }
                }
                turn (v.p1, v.kind == Sub ? v.inc * (1.0 + 1.6 * std::exp (-v.t / 0.016f)) : v.inc);
                turn (v.p2, v.inc * r2);
                if (v.inc * r3 < 0.45) turn (v.p3, v.inc * r3);
                lev += (want - lev) * ease;
                VL[i] += s * v.env * gl * lev;
                if (VR) VR[i] += s * v.env * gr * lev;
            }
            if (v.env < 0.0004f && v.t > attack) v.on = false;
        }

        for (size_t k = 0; k < 3; ++k) levelNow[k] = levels[k] + (levelNow[k] - levels[k]) * std::pow (1.0f - easing(), (float) num);

        const float cut = juce::jmin (0.995f, 1.0f - std::exp (-tau * 1000.0f * std::pow (20.0f, shape.tone) * dt));
        const float drive = 0.9f + 0.7f * shape.tone * shape.tone;
        for (int i = 0; i < num; ++i)
        {
            low[0] += cut * (L[i] - low[0]); L[i] = low[0];
            if (R) { low[1] += cut * (R[i] - low[1]); R[i] = low[1]; }
            if (split) { auto& d = lowEnd[(size_t) (from + i)]; lowTone += cut * (d - lowTone); d = std::tanh (lowTone * (1.15f + shape.drive * 5.0f)) * level / (1.0f + shape.drive * 0.9f); }
            level += 0.002f * (volume - level);
            L[i] = std::tanh (L[i] * drive) * level;
            if (R) R[i] = std::tanh (R[i] * drive) * level;
        }
    }
};
