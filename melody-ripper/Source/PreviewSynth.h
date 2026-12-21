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
    enum Sound { Off, Electric, Pluck, Bells, Pad, Grand, Warm, Lead, Bass, Finger, Upright, Sub, Guitar, SteelGtr, ElecGtr, SuperSaw, DeepPad, Organ, Strings, Chiptune, SawPluck, numSounds };
    static bool isBass (int s) { return s >= Bass && s <= Sub; }
    struct Shape { float tone = 0.8f, bloom = 0.0f, space = 0.25f, drive = 0.0f, treble = 0.0f; };

    std::atomic<const Piano*> piano { nullptr };       // null until the recordings are decoded

    // What each part can do to its own sound, all 0..1. The defaults change nothing.
    struct PartFx { float attack = 0, decay = 0.5f, sustain = 1, release = 1, hpf = 0, lpf = 1, res = 0, pan = 0.5f, delayT = 0.4f, delayMix = 0, reverb = 0.5f, amRate = 0.3f, amDepth = 0, width = 0.5f; };
    std::array<PartFx, 3> fx;                          // chords, melody, bass: set before each render
    std::array<float, 3> levels { 1, 1, 1 };           // chords, melody, bass: set before each render

    void prepare (double rate, int block = 4096)
    {
        sr = rate; cap = juce::jmax (4096, block);
        for (auto* v : { &busC[0], &busC[1], &busM[0], &busM[1], &lowEnd, &scrL, &scrR, &rvL, &rvR, &outL, &outR, &xvL, &xvR }) v->assign ((size_t) cap, 0.0f);
        const size_t dl = (size_t) (rate * 0.8) + 8;
        for (auto& d : dly) for (auto& c : d) c.assign (dl, 0.0f);
        for (auto& h : hp) for (auto& c : h) c = {};
        for (auto& h : lpf) for (auto& c : h) c = {};
        for (int k = 0; k < 3; ++k) { dpos[k] = 0; amPhase[k] = 0; }
        lowTone = 0; lowHi = 0; lowB[0] = lowB[1] = 0;
        room.setSampleRate (rate); room.reset(); low[0] = low[1] = 0;
        for (auto& v : voices) v.on = false;
        level = 0.0f;
    }

    void render (juce::AudioBuffer<float>& out, const juce::MidiBuffer& midi, int chordSound, int melodySound, float volume, Shape sh, int bassSound = Off)
    {
        shape = sh;
        const int n = out.getNumSamples();
        if (n > cap) { cap = n; for (auto* v : { &busC[0], &busC[1], &busM[0], &busM[1], &lowEnd, &scrL, &scrR, &rvL, &rvR, &outL, &outR, &xvL, &xvR }) v->assign ((size_t) cap, 0.0f); }
        split = true;
        for (auto* v : { &busC[0], &busC[1], &busM[0], &busM[1], &lowEnd, &xvL, &xvR }) std::fill (v->begin(), v->begin() + n, 0.0f);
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
        finish (out, n);
    }

private:
    struct Voice
    {
        bool on = false, held = false;
        int note = 0, kind = 1, ch = 0;
        float vel = 0, env = 0, t = 0, pan = 0;
        double p1 = 0, p2 = 0, p3 = 0, inc = 0, goal = 0;
        double pe[4] {};                               // the extra oscillators of the thick sounds
        bool choke = false;
        float ic1 = 0, ic2 = 0;                        // filter memory
        const PianoNote* rec = nullptr; double at = 0, speed = 1;
        float lp[2] {};
        // acoustic guitar: a plucked string (a delay line with loss) and the wooden body it rings
        std::array<float, 2048> ks {};
        int ksLen = 2, ksPos = 0; float ksApX = 0, ksApY = 0, ksApA = 0, loopGain = 0.99f;
        float bodyLow[2] {}, bodyBand[2] {};
        float xt = 0, xr = 1, xlast = 1;                // the part's own envelope on top
    };
    std::array<Voice, 48> voices;
    std::array<float, 3> levelNow { 1, 1, 1 };         // glides to the level asked for, so moving a fader never clicks
    Shape shape;
    juce::Reverb room;
    float low[2] {}, lowB[2] {}, lowTone = 0;
    float lowHi = 0; std::vector<float> lowEnd; bool split = false;
    std::vector<float> busC[2], busM[2], scrL, scrR, rvL, rvR, outL, outR, xvL, xvR;     // xv: the extra room some sounds bring with them
    struct Svf { float a = 0, b = 0; };
    Svf hp[3][2], lpf[3][2];
    std::vector<float> dly[3][2]; int dpos[3] { 0, 0, 0 }; float amPhase[3] { 0, 0, 0 };
    double sr = 44100.0; int cap = 4096;
    float level = 0.0f;

    // One-pole-pair state-variable filter, used for each part's high-pass and low-pass
    static float svf (Svf& st, float x, float g, float k, bool high)
    {
        const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
        const float v3 = x - st.b, v1 = a1 * st.a + a2 * v3, v2 = st.b + a2 * st.a + a3 * v3;
        st.a = 2 * v1 - st.a; st.b = 2 * v2 - st.b;
        return high ? x - k * v1 - v2 : v2;
    }

    // Each part gets its own filters, tremolo, width, pan, echo and reverb send, then they are mixed together
    void finish (juce::AudioBuffer<float>& out, int n)
    {
        constexpr float tau = juce::MathConstants<float>::twoPi;
        const float dt = (float) (1.0 / sr);
        std::copy (xvL.begin(), xvL.begin() + n, rvL.begin()); std::copy (xvR.begin(), xvR.begin() + n, rvR.begin());
        std::fill (outL.begin(), outL.begin() + n, 0.0f); std::fill (outR.begin(), outR.begin() + n, 0.0f);
        const float send0 = 0.9f * shape.space;
        for (int k = 0; k < 3; ++k)
        {
            const auto& f = fx[(size_t) k];
            float* L = k == 0 ? busC[0].data() : k == 1 ? busM[0].data() : lowEnd.data();
            float* R = k == 0 ? busC[1].data() : k == 1 ? busM[1].data() : nullptr;
            const bool useHp = f.hpf > 0.01f, useLp = f.lpf < 0.99f, useAm = f.amDepth > 0.01f, useDly = f.delayMix > 0.01f;
            const float hpG = std::tan (juce::MathConstants<float>::pi * juce::jmin (0.45f, 20.0f * std::pow (100.0f, f.hpf) * dt));
            const float lpG = std::tan (juce::MathConstants<float>::pi * juce::jmin (0.45f, 200.0f * std::pow (100.0f, f.lpf) * dt));
            const float lpK = 1.0f / (0.7f + 7.0f * f.res * f.res);
            const float amInc = tau * 0.5f * std::pow (24.0f, f.amRate) * dt;
            const float pan = (f.pan - 0.5f) * 2.0f, ang = (pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
            const float gl = 1.41421356f * std::cos (ang), gr = 1.41421356f * std::sin (ang);
            const float wide = f.width * 2.0f, send = send0 * f.reverb * 2.0f;
            const int dlen = (int) dly[k][0].size(), dtime = juce::jlimit (1, dlen - 2, (int) ((0.06f + 0.64f * f.delayT) * (float) sr));
            for (int i = 0; i < n; ++i)
            {
                float l = L[i], r = R != nullptr ? R[i] : l;
                if (useHp) { l = svf (hp[k][0], l, hpG, 1.2f, true); r = R != nullptr ? svf (hp[k][1], r, hpG, 1.2f, true) : l; }
                if (useLp) { l = svf (lpf[k][0], l, lpG, lpK, false); r = R != nullptr ? svf (lpf[k][1], r, lpG, lpK, false) : l; }
                if (useAm) { const float g = 1.0f - f.amDepth * 0.5f * (1.0f + std::sin (amPhase[k])); amPhase[k] += amInc; if (amPhase[k] > tau) amPhase[k] -= tau; l *= g; r *= g; }
                if (R != nullptr && std::abs (wide - 1.0f) > 0.01f) { const float m = 0.5f * (l + r), sd = 0.5f * (l - r) * wide; l = m + sd; r = m - sd; }
                l *= gl; r *= gr;
                float ol = l, orr = r;
                if (useDly)
                {
                    auto& dl = dly[k][0]; auto& dr = dly[k][1]; const int rd = (dpos[k] - dtime + dlen) % dlen;
                    const float el = dl[(size_t) rd], er = dr[(size_t) rd];
                    dl[(size_t) dpos[k]] = l + 0.4f * er; dr[(size_t) dpos[k]] = r + 0.4f * el;      // the echoes swing from side to side
                    dpos[k] = dpos[k] + 1 == dlen ? 0 : dpos[k] + 1;
                    ol += f.delayMix * el; orr += f.delayMix * er;
                }
                outL[(size_t) i] += ol; outR[(size_t) i] += orr;
                if (k < 2) { rvL[(size_t) i] += ol * send; rvR[(size_t) i] += orr * send; }
                else if (send > 0.0001f) { rvL[(size_t) i] += ol * send; rvR[(size_t) i] += orr * send; }
            }
        }
        juce::Reverb::Parameters rp;
        rp.roomSize = 0.45f + 0.45f * shape.space; rp.damping = 0.45f; rp.width = 1.0f;
        rp.wetLevel = 1.0f / 3.0f; rp.dryLevel = 0.0f;                  // only the echo of the sends comes out of it
        room.setParameters (rp);
        room.processStereo (rvL.data(), rvR.data(), n);
        const int chans = juce::jmin (2, out.getNumChannels());
        for (int c = 0; c < chans; ++c)
        {
            auto* d = out.getWritePointer (c);
            const float* o = c == 0 ? outL.data() : outR.data(); const float* w = c == 0 ? rvL.data() : rvR.data();
            for (int i = 0; i < n; ++i) d[i] = juce::jlimit (-1.0f, 1.0f, d[i] + o[i] + w[i]);
        }
    }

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
        const float cut = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * (v.kind == SteelGtr ? 1500.0f + 4200.0f * v.vel : v.kind == ElecGtr ? 1900.0f + 5500.0f * v.vel : guitar ? 2600.0f + 9000.0f * v.vel : v.kind == Upright ? 450.0f + 2000.0f * v.vel : bass ? 700.0f + 3600.0f * v.vel : 1800.0f + 15000.0f * v.vel) * dt);
        const float warm = v.kind == SteelGtr ? 0.75f : v.kind == ElecGtr ? 0.40f : 0.0f;                  // the low body of the string, brought up
        const float warmCut = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * 380.0f * dt);   // softer touch, softer tone
        const float rise = juce::jmax (shape.bloom * shape.bloom * 0.9f, v.kind == Upright ? 0.016f : 0.0f), ease = easing(), want = levels[part (v)];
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
                if (warm > 0.0f) { v.bodyLow[c] += warmCut * (v.lp[c] - v.bodyLow[c]); out[c] = (v.lp[c] * (1.0f - 0.25f * warm) + warm * v.bodyLow[c]) * (v.kind == SteelGtr ? 0.58f : 0.85f); }
                else out[c] = v.lp[c];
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
            v.ic1 += 0.20f * (y - v.ic1);                                   // the nylon is soft: take the sizzle off the string
            v.ic2 += 0.35f * (v.ic1 - v.ic2);
            const float s = (v.ic2 * 0.8f + body * 1.45f) * v.env * gain * 1.1f;
            lev += (want - lev) * ease;
            L[i] += s * lev * gl; if (R) R[i] += s * lev * gr;
        }
        if ((! v.held && v.env < 0.0004f) || v.t > 9.0f) v.on = false;
    }

    // The thick sounds: a super saw for EDM, a deep pad, an organ and a string section
    void renderThick (Voice& v, float* VL, float* VR, int num)
    {
        constexpr float tau = juce::MathConstants<float>::twoPi;
        const float dt = (float) (1.0 / sr);
        float attack = 0.01f, decay = 8.0f, release = 0.2f, gain = 0.1f, base = 3.0f, add = 2000.0f, sweepT = 0.4f;
        switch (v.kind)
        {
            case SuperSaw: attack = 0.008f; decay = 7.0f; release = 0.22f; gain = 0.17f; base = 2.5f; add = 2400.0f; sweepT = 0.5f; break;
            case DeepPad:  attack = 0.40f;  decay = 14.0f; release = 1.0f;  gain = 0.16f;  base = 2.0f; add = 350.0f;  sweepT = 1.2f; break;
            case Organ:    attack = 0.012f; decay = 60.0f; release = 0.09f; gain = 0.13f;  break;
            case Chiptune: attack = 0.003f; decay = 1.4f; release = 0.07f; gain = 0.11f; break;
            case SawPluck: attack = 0.002f; decay = 0.9f; release = 0.12f; gain = 0.12f; base = 2.0f; add = 5200.0f; sweepT = 0.16f; break;
            case Strings:  attack = 0.26f;  decay = 12.0f; release = 0.55f; gain = 0.135f;  base = 4.0f; add = 1500.0f; sweepT = 0.9f; break;
            default: break;
        }
        if (v.choke) release = 0.012f;
        attack += shape.bloom * shape.bloom * 0.9f; release += shape.bloom * 0.8f;
        const float relMul = std::exp (-dt / release), decMul = std::exp (-dt / decay);
        const float vg = gain * (0.3f + 0.7f * v.vel) * (v.note < 48 ? 0.9f : 1.0f);
        const float gl = vg * (1.0f - v.pan * 0.5f), gr = vg * (1.0f + v.pan * 0.5f);
        const float ease = easing(), want = levels[part (v)];
        float lev = levelNow[part (v)];
        static constexpr double det[7] = { 1.0, 1.0050, 0.9950, 1.0105, 0.9895, 1.0180, 0.9820 };
        float a1 = 0, a2 = 0, a3 = 0;
        for (int i = 0; i < num; ++i)
        {
            v.t += dt;
            if (v.held && v.t < attack) v.env = v.t / attack; else v.env *= v.held ? decMul : relMul;
            const double f0 = v.inc;
            float s = 0.0f;
            if (v.kind == Organ)
            {
                static constexpr float h[6] = { 1.0f, 2.0f, 3.0f, 4.0f, 6.0f, 8.0f }, amp[6] = { 0.9f, 0.7f, 0.5f, 0.35f, 0.2f, 0.12f };
                for (int k = 0; k < 6; ++k) if (f0 * h[k] < 0.45) s += amp[k] * std::sin ((float) (v.p1 * h[k] - std::floor (v.p1 * h[k])) * tau);
                s *= 0.45f;
                const float lfo = 1.0f + 0.04f * std::sin (v.t * 6.3f * tau * 0.5f);          // a touch of speaker swirl
                s *= lfo;
            }
            else if (v.kind == Chiptune)
            {
                const double vibr = 1.0 + 0.004 * std::sin (v.t * 5.5 * 6.2831853) * juce::jmin (1.0f, juce::jmax (0.0f, (v.t - 0.15f) / 0.3f));
                double q = v.p1 + 0.75; if (q >= 1.0) q -= 1.0;
                s = 0.9f * (saw (v.p1, f0 * vibr) - saw (q, f0 * vibr));                 // a thin square pulse, like an old game console
                turn (v.p1, f0 * vibr);
            }
            else
            {
                if ((i & 15) == 0)
                {
                    const float sweep = std::exp (-v.t / sweepT);
                    const float hz = (float) (f0 * sr) * base + add * (0.35f + 0.65f * sweep) * (0.5f + 0.5f * v.vel);
                    const float g = std::tan (juce::MathConstants<float>::pi * juce::jmin (0.45f, hz * dt));
                    a1 = 1.0f / (1.0f + g * (g + 1.1f)); a2 = g * a1; a3 = g * a2;
                }
                double* ph[7] = { &v.p1, &v.p2, &v.p3, &v.pe[0], &v.pe[1], &v.pe[2], &v.pe[3] };
                const int voicesN = v.kind == SuperSaw ? 7 : v.kind == Strings ? 5 : 2;      // the saw pluck uses two
                const double vib = v.kind == Strings ? 1.0 + 0.0035 * std::sin (v.t * 5.2 * 6.2831853) * juce::jmin (1.0f, v.t / 0.6f) : 1.0;
                for (int k = 0; k < voicesN; ++k)
                {
                    const double r = v.kind == DeepPad ? (k == 0 ? 1.0 : 1.006) : v.kind == SawPluck ? (k == 0 ? 1.0 : 1.007) : det[k] * vib;
                    s += saw (*ph[k], f0 * r);
                    turn (*ph[k], f0 * r);
                }
                s /= (float) voicesN * 0.6f;
                if (v.kind == DeepPad) s += 0.8f * std::sin ((float) (v.pe[0]) * tau);
                if (v.kind == DeepPad) turn (v.pe[0], f0);
                const float v3 = s - v.ic2, v1 = a1 * v.ic1 + a2 * v3, v2 = v.ic2 + a2 * v.ic1 + a3 * v3;
                v.ic1 = 2 * v1 - v.ic1; v.ic2 = 2 * v2 - v.ic2;
                s = v2;
            }
            if (v.kind == Organ) turn (v.p1, f0);
            lev += (want - lev) * ease;
            VL[i] += s * v.env * gl * lev; if (VR) VR[i] += s * v.env * gr * lev;
        }
        if (v.env < 0.0004f && v.t > attack) v.on = false;
    }

    void renderOne (Voice& v, float* VL, float* VR, int num)
    {
        constexpr float tau = juce::MathConstants<float>::twoPi;
        const float dt = (float) (1.0 / sr);
        if (v.rec != nullptr) { renderPiano (v, VL, VR, num); return; }
        if (v.kind >= SuperSaw) { renderThick (v, VL, VR, num); return; }
            if (v.kind == Guitar) { renderGuitar (v, VL, VR, num); return; }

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

    void renderSpan (juce::AudioBuffer<float>& out, int from, int num, float volume)
    {
        if (num <= 0) return;
        (void) out;
        constexpr float tau = juce::MathConstants<float>::twoPi;
        const float dt = (float) (1.0 / sr);

        for (auto& v : voices)
        {
            if (! v.on) continue;
            const size_t pk = part (v);
            const bool mono = pk == 2 && split;                        // the bass part has its own path
            float* tl = scrL.data(); float* tr = mono ? nullptr : scrR.data();
            std::fill (tl, tl + num, 0.0f); if (tr) std::fill (tr, tr + num, 0.0f);
            renderOne (v, tl, tr, num);
            // the part's own attack, decay and release sit on top of the sound's natural shape
            const auto& f = fx[pk];
            const float atk = f.attack * f.attack * 1.2f, decT = 0.04f + 5.0f * f.decay * f.decay, relT = 0.03f + 4.0f * f.release * f.release;
            const float roomSend = v.kind == Guitar ? 0.55f : v.kind == SteelGtr ? 0.42f : v.kind == ElecGtr ? 0.26f : v.kind == Strings ? 0.35f : v.kind == DeepPad ? 0.25f : 0.0f;
            const bool shaped = atk > 0.002f || f.sustain < 0.995f || f.release < 0.99f;
            float* dl = mono ? lowEnd.data() + from : (pk == 0 ? busC[0].data() : busM[0].data()) + from;
            float* dr = mono ? nullptr : (pk == 0 ? busC[1].data() : busM[1].data()) + from;
            for (int i = 0; i < num; ++i)
            {
                float g = 1.0f;
                if (shaped)
                {
                    v.xt += dt;
                    if (v.held) { if (atk > 0.002f) g *= juce::jmin (1.0f, v.xt / atk); if (f.sustain < 0.995f) g *= f.sustain + (1.0f - f.sustain) * std::exp (-v.xt / decT); v.xlast = g; }
                    else { if (f.release < 0.99f) v.xr *= std::exp (-dt / relT); g = v.xlast * v.xr; }
                }
                dl[i] += tl[i] * g; if (dr) dr[i] += tr[i] * g;
                if (roomSend > 0.0f && ! mono) { xvL[(size_t) (from + i)] += tl[i] * g * roomSend; xvR[(size_t) (from + i)] += tr[i] * g * roomSend; }
            }
        }

        for (size_t k = 0; k < 3; ++k) levelNow[k] = levels[k] + (levelNow[k] - levels[k]) * std::pow (1.0f - easing(), (float) num);

        const float cut = juce::jmin (0.995f, 1.0f - std::exp (-tau * 1000.0f * std::pow (20.0f, shape.tone) * dt));
        const float drive = 0.9f + 0.7f * shape.tone * shape.tone;
        const float hiCut = 1.0f - std::exp (-tau * 700.0f * dt);
        float* cl = busC[0].data() + from; float* cr = busC[1].data() + from; float* ml = busM[0].data() + from; float* mr = busM[1].data() + from;
        for (int i = 0; i < num; ++i)
        {
            low[0] += cut * (cl[i] - low[0]); cl[i] = low[0]; low[1] += cut * (cr[i] - low[1]); cr[i] = low[1];
            lowB[0] += cut * (ml[i] - lowB[0]); ml[i] = lowB[0]; lowB[1] += cut * (mr[i] - lowB[1]); mr[i] = lowB[1];
            if (split) { auto& d = lowEnd[(size_t) (from + i)]; lowTone += cut * (d - lowTone); lowHi += hiCut * (d - lowHi);
                         const float x = lowTone + shape.treble * 2.5f * (d - lowHi);          // treble lets the string's bite through
                         d = std::tanh (x * (1.2f + shape.drive * 11.0f)) * level / (1.0f + shape.drive * 1.6f); }
            level += 0.002f * (volume - level);
            cl[i] = std::tanh (cl[i] * drive) * level; cr[i] = std::tanh (cr[i] * drive) * level;
            ml[i] = std::tanh (ml[i] * drive) * level; mr[i] = std::tanh (mr[i] * drive) * level;
        }
    }
};
