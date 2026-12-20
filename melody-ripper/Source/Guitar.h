#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdlib>

// What a real hand can play on a six-string guitar in standard tuning (E A D G B E).
// A chord is searched for as a shape on the neck: which fret on which string, at most four fingers, a stretch of
// at most four frets, no muted string in the middle, the root low down. Open chords win low on the neck, barre
// shapes take over higher up, and the next chord is chosen near the last one so the hand does not jump about.
namespace guitar
{
constexpr std::array<int, 6> open { 40, 45, 50, 55, 59, 64 };       // E2 A2 D3 G3 B3 E4
constexpr int maxFret = 15;

struct Shape
{
    std::array<int, 6> fret { -1, -1, -1, -1, -1, -1 };             // per string, low to high: -1 muted, 0 open
    int count = 0;                                                   // strings that sound
    int pitch (int s) const { return fret[(size_t) s] < 0 ? -1 : open[(size_t) s] + fret[(size_t) s]; }
    float position = 0;                                              // where the hand sits on the neck (0 = open position)
    float cost = 1e9f;
};

// Fingers needed: a barre (one finger across several strings at the lowest fret) counts as one
inline int fingers (const Shape& sh)
{
    int lowest = 99, n = 0;
    for (int f : sh.fret) if (f > 0) { lowest = std::min (lowest, f); ++n; }
    if (n == 0) return 0;
    int atLowest = 0, first = -1, last = -1;
    for (int s = 0; s < 6; ++s) if (sh.fret[(size_t) s] == lowest) { ++atLowest; if (first < 0) first = s; last = s; }
    if (atLowest < 2) return n;
    for (int s = first; s <= last; ++s) if (sh.fret[(size_t) s] == 0) return n;      // an open string under the barre is impossible
    return n - atLowest + 1;
}

// Can these notes sound together? Each on its own string, the fretted ones within four frets, at most four fingers.
inline bool playable (const int* pitches, int n)
{
    if (n <= 1)
    {
        if (n == 1) { for (int s = 0; s < 6; ++s) if (pitches[0] - open[(size_t) s] >= 0 && pitches[0] - open[(size_t) s] <= maxFret) return true; return false; }
        return true;
    }
    if (n > 6) return false;
    std::array<int, 6> sorted {}; for (int i = 0; i < n; ++i) sorted[(size_t) i] = pitches[i];
    std::sort (sorted.begin(), sorted.begin() + n);
    // assign strings by search: each note takes a string not used yet, frets within the neck
    std::array<int, 6> usedFret {}; std::array<bool, 6> taken {};
    bool ok = false;
    auto go = [&] (auto&& self, int i) -> void
    {
        if (ok) return;
        if (i == n)
        {
            int lo = 99, hi = -1;
            for (int s = 0; s < 6; ++s) if (taken[(size_t) s] && usedFret[(size_t) s] > 0) { lo = std::min (lo, usedFret[(size_t) s]); hi = std::max (hi, usedFret[(size_t) s]); }
            if (hi >= 0 && hi - lo > 3) return;
            Shape sh; for (int s = 0; s < 6; ++s) if (taken[(size_t) s]) sh.fret[(size_t) s] = usedFret[(size_t) s];
            if (fingers (sh) <= 4) ok = true;
            return;
        }
        for (int s = 0; s < 6; ++s)
        {
            const int f = sorted[(size_t) i] - open[(size_t) s];
            if (taken[(size_t) s] || f < 0 || f > maxFret) continue;
            taken[(size_t) s] = true; usedFret[(size_t) s] = f;
            self (self, i + 1);
            taken[(size_t) s] = false;
        }
    };
    go (go, 0);
    return ok;
}

// The chord to find: its pitch classes and how much each one matters.
struct Want
{
    int mask = 0;                // pitch classes in the chord
    int root = 0;                // pitch class of the root
    int must = 0;                // the third (or sus note) and the seventh: a chord without them is the wrong chord
    int fifth = 0;               // pitch class of the fifth, or -1
    int top = -1;                // the highest extension (the 9th, 11th or 13th), or -1
};

// Best playable shape for the chord, given where the hand just was.
inline Shape find (const Want& w, float lastPosition)
{
    Shape best;
    for (int pos = 0; pos <= 12; ++pos)
        for (int a = 0; a <= 3; ++a)
            for (int b = 5; b >= 3; --b)
            {
                if (b - a < 2) continue;
                // enumerate frets for strings a..b: open, or fretted in pos..pos+3
                std::array<int, 6> choice {}; choice.fill (-1);
                auto go = [&] (auto&& self, int s) -> void
                {
                    if (s > b)
                    {
                        Shape sh; int lo = 99, hi = -1, sounded = 0, bassPc = -1, covered = 0;
                        for (int k = a; k <= b; ++k) { sh.fret[(size_t) k] = choice[(size_t) k]; }
                        for (int k = a; k <= b; ++k)
                        {
                            const int f = choice[(size_t) k], p = open[(size_t) k] + f;
                            ++sounded; covered |= 1 << (p % 12);
                            if (bassPc < 0) bassPc = p % 12;
                            if (f > 0) { lo = std::min (lo, f); hi = std::max (hi, f); }
                        }
                        if (hi >= 0 && hi - lo > 3) return;
                        const int fing = fingers (sh);
                        if (fing > 4) return;
                        float cost = 0;
                        if (! (covered & w.must) && w.must) cost += 14.0f;
                        else if (w.must) { int miss = w.must & ~covered; while (miss) { cost += 12.0f; miss &= miss - 1; } }
                        if (! (covered & (1 << w.root))) cost += 6.0f;
                        if (w.fifth >= 0 && ! (covered & (1 << w.fifth))) cost += 0.8f;
                        if (w.top >= 0 && ! (covered & (1 << w.top))) cost += 3.0f;
                        cost += bassPc == w.root ? 0.0f : (w.fifth >= 0 && bassPc == w.fifth) ? 1.6f : 5.0f;
                        cost += sounded >= 6 ? 0.0f : sounded == 5 ? 0.5f : sounded == 4 ? 1.8f : 4.0f;
                        cost += (float) fing * 0.5f;
                        if (hi >= 0 && hi - lo == 3) cost += 1.0f;
                        int opens = 0;
                        for (int k = a; k <= b; ++k) if (choice[(size_t) k] == 0) ++opens;
                        const float position = hi < 0 ? 0.0f : (float) lo;
                        cost += position * 0.28f - (position <= 4.0f ? (float) opens * 0.35f : 0.0f);
                        cost += std::abs (position - lastPosition) * 0.55f;
                        for (int k = a; k < b; ++k)             // neighbours a semitone apart grind, most of all high up
                        {
                            const int d = (open[(size_t) k + 1] + choice[(size_t) k + 1]) - (open[(size_t) k] + choice[(size_t) k]);
                            if (d == 1) cost += open[(size_t) k] + choice[(size_t) k] >= 62 ? 2.5f : 1.0f;
                        }
                        if (open[(size_t) b] + choice[(size_t) b] > 79) cost += 10.0f;
                        if (cost < best.cost) { best = sh; best.count = sounded; best.position = position; best.cost = cost; }
                        return;
                    }
                    const int base = open[(size_t) s];
                    for (int f = 0; f <= pos + 3; ++f)
                    {
                        if (f > 0 && f < std::max (1, pos)) continue;
                        if (f > maxFret) break;
                        if (! ((w.mask >> ((base + f) % 12)) & 1)) continue;
                        choice[(size_t) s] = f;
                        self (self, s + 1);
                    }
                    choice[(size_t) s] = -1;
                };
                go (go, a);
            }
    return best;
}
}
