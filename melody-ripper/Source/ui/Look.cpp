#include "Look.h"
#include "BinaryData.h"
#include <cmath>
#include <iterator>
#include <thread>

namespace look
{
static Colour c (juce::uint32 v) { return Colour (0xff000000u | v); }

const std::array<Finish, 9>& finishes()
{
    //             name      light          shade          deep           lettering      highlight
    static const std::array<Finish, 9> f = {{
        { "Ocean",   c (0x2f659b), c (0x12304f), c (0x0a1b2e), c (0xe6f0fa), c (0x93ccff), c (0xffc58a) },
        { "Purple",  c (0x614a9c), c (0x2a1d4e), c (0x160e2b), c (0xefe9fb), c (0xc3abff), c (0xffd08a) },
        { "Pink",    c (0xa04470), c (0x4b1a33), c (0x290d1b), c (0xfceaf2), c (0xffa3ca), c (0xffe3a6) },
        { "Red",     c (0x9a353e), c (0x45121a), c (0x26080d), c (0xfce9e8), c (0xff958e), c (0xffe0a0) },
        { "Orange",  c (0xa65f2a), c (0x4c260c), c (0x291405), c (0xfcefe1), c (0xffba7a), c (0xfff0b8) },
        { "Gold",    c (0x93783a), c (0x41330f), c (0x231b07), c (0xfbf4df), c (0xf2d584), c (0xfffbe8) },
        { "Green",   c (0x307b57), c (0x103826), c (0x071e14), c (0xe6f6ed), c (0x8fe3b4), c (0xffd58a) },
        { "Teal",    c (0x278083), c (0x0d3a3c), c (0x062021), c (0xe4f6f5), c (0x84e0da), c (0xffc79a) },
        { "Mono",    c (0x70747b), c (0x2b2d32), c (0x151619), c (0xf2f3f5), c (0xdadde3), c (0xffffff) },
    }};
    return f;
}

// Every editor sets its own finish before it paints, so two open windows can wear different colours.
static Finish current = finishes()[0];
const Finish& finish() { return current; }
void setFinish (const Finish& f) { current = f; }

Finish rotated (const Finish& f, float shift, float sat)
{
    auto r = [&] (Colour c) { return c.withRotatedHue (shift).withMultipliedSaturation (sat); };
    Finish o = f;
    o.hi = r (f.hi); o.lo = r (f.lo); o.deep = r (f.deep); o.pale = r (f.pale); o.accent = r (f.accent); o.melody = r (f.melody);
    return o;
}

Finish tinted (const Finish& f, int level)
{
    if (level <= 0)
    {   // full colour still gets a sweep of hue and light from top to bottom, so nothing looks flat
        Finish o = f;
        o.hi = f.hi.withRotatedHue (-0.025f).brighter (0.18f); o.lo = f.lo.withRotatedHue (0.045f); o.deep = f.deep.withRotatedHue (0.09f).withMultipliedSaturation (1.2f);
        return o;
    }
    // the panels give up their colour first; the lettering, highlights and notes keep theirs
    const float panel[] = { 0.0f, 0.78f, 0.92f, 1.0f }, mark[] = { 0.0f, 0.0f, 0.35f, 1.0f }, dark[] = { 0.0f, 0.10f, 0.20f, 0.0f };
    const int i = juce::jmin (3, level);
    auto grey = [] (Colour c, float by, float darker)
    {
        const float b = c.getPerceivedBrightness();
        auto r = c.interpolatedWith (Colour::fromFloatRGBA (b, b, b, 1.0f), by);
        return darker > 0 ? r.darker (darker) : r;
    };
    Finish o = f;
    o.hi = grey (f.hi, panel[i], dark[i]); o.lo = grey (f.lo, panel[i], dark[i]); o.deep = grey (f.deep, panel[i], 0);
    o.pale = grey (f.pale, mark[i] * 0.6f, 0); o.accent = grey (f.accent, mark[i], 0); o.melody = grey (f.melody, mark[i], 0);
    if (i < 3) { o.lo = o.lo.withRotatedHue (0.045f); o.deep = o.deep.withRotatedHue (0.025f); }      // a little drift of hue from light to shade, so the panels have a gradient to them
    return o;
}

Finish moodFinish (float m)
{
    // Dust, night, dusk, dawn, morning, full sun. The colour of the music is somewhere along this sky.
    struct Stop { float at; Finish f; };
    static const Stop sky[] = {
        { -1.00f, { "", c (0x4c4950), c (0x222026), c (0x100f12), c (0xd2cdd3), c (0x9b909f), c (0xcaa46c) } },
        { -0.55f, { "", c (0x46518a), c (0x1b2146), c (0x0d1027), c (0xe6e9fb), c (0x9fb0ff), c (0xffbf85) } },
        { -0.10f, { "", c (0x74488f), c (0x34204a), c (0x1a1029), c (0xf3e9fb), c (0xcfa5ff), c (0xffd591) } },
        {  0.32f, { "", c (0xc2506a), c (0x642338), c (0x32101d), c (0xfdebed), c (0xffa0af), c (0xffe7ad) } },
        {  0.66f, { "", c (0xdc7a3e), c (0x86401b), c (0x3f1d0c), c (0xfff3e6), c (0xffc08c), c (0xfffadf) } },
        {  1.00f, { "", c (0xe8b23e), c (0x9a6c17), c (0x4a330b), c (0xfffbea), c (0xffe07a), c (0xffffff) } } };
    m = juce::jlimit (-1.0f, 1.0f, m);
    size_t i = 0;
    while (i + 2 < std::size (sky) && m > sky[i + 1].at) ++i;
    const auto& a = sky[i]; const auto& b = sky[i + 1];
    const float t = (m - a.at) / (b.at - a.at);
    auto mixed = [t] (Colour x, Colour y) { return x.interpolatedWith (y, t); };
    return { "", mixed (a.f.hi, b.f.hi), mixed (a.f.lo, b.f.lo), mixed (a.f.deep, b.f.deep), mixed (a.f.pale, b.f.pale), mixed (a.f.accent, b.f.accent), mixed (a.f.melody, b.f.melody) };
}

Colour inkOn (Colour bg) { return bg.getPerceivedBrightness() > 0.48f ? ink : juce::Colours::white; }

// ======================================================================= type
static juce::Typeface::Ptr face (const char* data, int size) { return juce::Typeface::createSystemTypefaceFor (data, (size_t) size); }
static juce::Font make (const juce::Typeface::Ptr& t, float size) { return juce::Font (juce::FontOptions (t).withHeight (size)); }

#define FACE(fn, sym) \
    juce::Font fn (float s) { static const auto t = face (BinaryData::sym, BinaryData::sym##Size); return make (t, s); }
FACE (display, BodoniModaSemiBold_ttf)
FACE (text, SchibstedGroteskMedium_ttf)
FACE (bold, SchibstedGroteskBold_ttf)
#undef FACE

static const juce::Path& flatSign()      // normalised: baseline at 0, about 1 tall
{
    static const juce::Path p = []
    {
        const auto t = face (BinaryData::NotoMusicAccidentals_ttf, BinaryData::NotoMusicAccidentals_ttfSize);
        juce::GlyphArrangement ga;
        ga.addLineOfText (make (t, 100.0f), juce::String::charToString ((juce::juce_wchar) 0x266d), 0, 0);
        juce::Path q; ga.createPath (q);
        const auto b = q.getBounds();
        q.applyTransform (juce::AffineTransform::translation (-b.getX(), -b.getBottom()).scaled (1.0f / b.getHeight()));
        return q;
    }();
    return p;
}

static bool isFlat (const juce::String& s, int i)
{
    if (s[i] != 'b') return false;
    const auto n = s[i + 1];
    if (juce::CharacterFunctions::isDigit (n) || juce::String ("IVv").containsChar (n) || n == 'i') return true;
    return i > 0 && juce::String ("ABCDEFGb").containsChar (s[i - 1]) && (i < 2 || ! juce::CharacterFunctions::isLowerCase (s[i - 2]));
}

static float walk (const juce::Font& f, const juce::String& s, float x, float base, Graphics* g)
{
    juce::String run;
    const float cap = f.getHeight() * 0.72f;
    auto flush = [&]
    {
        if (run.isEmpty()) return;
        if (g != nullptr) { g->setFont (f); g->drawSingleLineText (run, juce::roundToInt (x), juce::roundToInt (base)); }
        x += juce::GlyphArrangement::getStringWidth (f, run);
        run.clear();
    };
    for (int i = 0; i < s.length(); ++i)
    {
        if (! isFlat (s, i)) { run << juce::String::charToString (s[i]); continue; }
        flush();
        if (g != nullptr)
        {
            auto p = flatSign();
            p.applyTransform (juce::AffineTransform::scale (cap * 0.94f).translated (x + cap * 0.05f, base + cap * 0.04f));
            g->fillPath (p);
            g->strokePath (p, juce::PathStrokeType (cap * 0.045f));
        }
        x += flatSign().getBounds().getWidth() * cap * 0.94f + cap * 0.12f;
    }
    flush();
    return x;
}

float musicWidth (const juce::Font& f, const juce::String& s)                           { return walk (f, s, 0, 0, nullptr); }
void  music (Graphics& g, const juce::Font& f, const juce::String& s, float x, float b) { walk (f, s, x, b, &g); }
void  musicIn (Graphics& g, const juce::Font& f, const juce::String& s, Rectangle<float> r, juce::Justification j)
{
    const float w = musicWidth (f, s);
    auto font = f;
    if (w > r.getWidth() && w > 0) font = f.withHeight (f.getHeight() * r.getWidth() / w);
    const float ww = juce::jmin (w, r.getWidth());
    const float x = j.testFlags (juce::Justification::horizontallyCentred) ? r.getCentreX() - ww / 2
                  : j.testFlags (juce::Justification::right) ? r.getRight() - ww : r.getX();
    music (g, font, s, x, r.getCentreY() + font.getHeight() * 0.27f);
}

// ================================================================== materials
// A shader works out how much of each paint (and how much white light) reaches a pixel, not a colour.
// Recolouring is then one multiply per paint, quick enough to follow the music.
struct V { float a = 0, b = 0, c = 0, w = 0; };
static const V paintA { 1, 0, 0, 0 }, paintB { 0, 1, 0, 0 }, paintC { 0, 0, 1, 0 }, black {};
static V mix (V x, V y, float t) { return { x.a + (y.a - x.a) * t, x.b + (y.b - x.b) * t, x.c + (y.c - x.c) * t, x.w + (y.w - x.w) * t }; }
static V mul (V v, float k) { return { v.a * k, v.b * k, v.c * k, v.w * k }; }
static V add (V v, float k) { v.w += k; return v; }
struct Grain { juce::uint8 a, b, c, w, alpha; };
static Grain pack (V v, float alpha)
{
    auto q = [] (float x) { return (juce::uint8) juce::jlimit (0.0f, 255.0f, x * 127.5f + 0.5f); };
    return { q (v.a), q (v.b), q (v.c), q (v.w), (juce::uint8) juce::jlimit (0.0f, 255.0f, alpha * 255.0f + 0.5f) };
}
struct Material
{
    int w = 0, h = 0;
    std::vector<juce::uint8> a, b, c, white, alpha;          // side by side, so many pixels are coloured at once
    struct Tint { juce::uint32 a, b, c; Image img; };
    std::vector<Tint> tints;
    juce::uint32 used = 0;
    Image live; std::vector<juce::uint64> stamps;            // for the case: recoloured piece by piece, only where it shows
};
template <typename F> static Material raster (int w, int h, float scale, F&& shader)
{
    Material m;
    m.w = juce::jmax (1, juce::roundToInt ((float) w * scale)); m.h = juce::jmax (1, juce::roundToInt ((float) h * scale));
    const auto n = (size_t) (m.w * m.h);
    for (auto* v : { &m.a, &m.b, &m.c, &m.white, &m.alpha }) v->resize (n);
    auto rows = [&] (int from, int to)
    {
        for (int y = from; y < to; ++y)
            for (int x = 0; x < m.w; ++x)
            {
                const Grain g = shader (((float) x + 0.5f) / scale, ((float) y + 0.5f) / scale);
                const auto i = (size_t) (y * m.w + x);
                m.a[i] = g.a; m.b[i] = g.b; m.c[i] = g.c; m.white[i] = g.w; m.alpha[i] = g.alpha;
            }
    };
    const int helpers = n > 200000 ? juce::jlimit (1, 8, (int) std::thread::hardware_concurrency()) : 1;
    std::vector<std::thread> team;
    for (int i = 1; i < helpers; ++i) team.emplace_back (rows, m.h * i / helpers, m.h * (i + 1) / helpers);
    rows (0, m.h / helpers);
    for (auto& t : team) t.join();
    return m;
}
static void colourRow (const Material& m, size_t at, int n, juce::uint32* out, Colour ca, Colour cb, Colour cc)
{
    const juce::uint32 ar = ca.getRed(), ag = ca.getGreen(), ab = ca.getBlue(), br = cb.getRed(), bg = cb.getGreen(), bb = cb.getBlue(), cr = cc.getRed(), cg = cc.getGreen(), cbl = cc.getBlue();
    const auto *a = m.a.data() + at, *b = m.b.data() + at, *c = m.c.data() + at, *w = m.white.data() + at, *al = m.alpha.data() + at;
    for (int x = 0; x < n; ++x)
    {
        const juce::uint32 A = a[x], B = b[x], C = c[x], W = w[x] * 255u, L = al[x];
        juce::uint32 R = (A * ar + B * br + C * cr + W) >> 7, G = (A * ag + B * bg + C * cg + W) >> 7, U = (A * ab + B * bb + C * cbl + W) >> 7;
        R = R < 255u ? R : 255u; G = G < 255u ? G : 255u; U = U < 255u ? U : 255u;
        R = (R * L * 257u + 257u) >> 16; G = (G * L * 257u + 257u) >> 16; U = (U * L * 257u + 257u) >> 16;
        out[x] = (L << 24) | (R << 16) | (G << 8) | U;
    }
}
static const Image& tint (Material& m, Colour ca, Colour cb = {}, Colour cc = {})
{
    for (auto& t : m.tints) if (t.a == ca.getARGB() && t.b == cb.getARGB() && t.c == cc.getARGB()) return t.img;
    Image img;
    if (m.tints.size() >= 4) { img = m.tints.front().img; m.tints.erase (m.tints.begin()); }        // reuse the memory of the oldest
    else img = Image (Image::ARGB, m.w, m.h, false, juce::SoftwareImageType());
    {
        Image::BitmapData d (img, Image::BitmapData::writeOnly);
        for (int y = 0; y < m.h; ++y) colourRow (m, (size_t) (y * m.w), m.w, reinterpret_cast<juce::uint32*> (d.getLinePointer (y)), ca, cb, cc);
    }
    m.tints.push_back ({ ca.getARGB(), cb.getARGB(), cc.getARGB(), img });
    return m.tints.back().img;
}

float scaleOf (Graphics& g) { return juce::jlimit (0.5f, 4.0f, g.getInternalContext().getPhysicalPixelScaleFactor()); }

static juce::Point<float> origin;        // of the component being painted, in design units from the corner of the window
void begin (const juce::Component& comp)
{
    origin = {};
    for (auto* p = &comp; p != nullptr && p->getComponentID() != "stage"; p = p->getParentComponent())
        origin += p->getPosition().toFloat() + juce::Point<float> (p->getTransform().getTranslationX(), p->getTransform().getTranslationY());
}
// Pictures are made at the exact size they are shown, so put each one on whole pixels and copy it straight across.
void blit (Graphics& g, const Image& i, Rectangle<float> r)
{
    const float s = scaleOf (g);
    g.setOpacity (1.0f);
    auto snap = [s] (float at, float from) { return (std::round ((from + at) * s) + 0.03f) / s - from; };
    g.drawImageTransformed (i, juce::AffineTransform::scale (1.0f / s).translated (snap (r.getX(), origin.x), snap (r.getY(), origin.y)));
}

static float step (float a, float b, float x) { const float t = juce::jlimit (0.0f, 1.0f, (x - a) / (b - a)); return t * t * (3 - 2 * t); }
static float sdBox (float x, float y, float hw, float hh, float r)
{
    const float qx = std::abs (x) - hw + r, qy = std::abs (y) - hh + r;
    return juce::jmin (juce::jmax (qx, qy), 0.0f) + std::hypot (juce::jmax (qx, 0.0f), juce::jmax (qy, 0.0f)) - r;
}
static float hash (int x, int y)
{
    juce::uint32 h = (juce::uint32) x * 374761393u + (juce::uint32) y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u; h ^= h >> 16;
    return (float) (h & 0xffffff) / 16777215.0f;
}

static std::map<juce::String, Material>& cache() { static std::map<juce::String, Material> m; return m; }
static juce::uint32 clockNow = 0;
void clearCache() { cache().clear(); }
template <typename F> static Material& cached (const juce::String& key, F&& build)
{
    auto& m = cache();
    auto it = m.find (key);
    if (it == m.end())
    {
        it = m.emplace (key, build()).first;
        juce::int64 total = 0;
        for (auto& e : m) total += (juce::int64) e.second.w * e.second.h;
        while (total > 9000000 && m.size() > 1)              // resizing the window leaves old sizes behind: drop what has not been used for longest
        {
            auto oldest = m.end();
            for (auto k = m.begin(); k != m.end(); ++k) if (k != it && (oldest == m.end() || k->second.used < oldest->second.used)) oldest = k;
            total -= (juce::int64) oldest->second.w * oldest->second.h;
            m.erase (oldest);
        }
    }
    it->second.used = ++clockNow;
    return it->second;
}
struct CacheCleaner : juce::DeletedAtShutdown { ~CacheCleaner() override { clearCache(); } };

// ==================================================================== chassis
void chassis (Graphics& g, const Rectangle<float>& theWell)
{
    const float scale = scaleOf (g);
    const Rectangle<float> wells[] = { theWell };
    static bool once = false; if (! once) { once = true; new CacheCleaner(); }
    juce::String key ("body" + juce::String (scale, 3));
    for (const auto& w : wells) key << w.toString();
    const V hi = paintA, lo = paintB, deep = paintC;
    auto& m = cached (key, [&] { return raster (W, H, scale, [&] (float x, float y)
    {
        // satin: a slow fall of light, with the faintest brushed grain
        const float dx = (x - 600.0f) / 1150.0f, dy = (y + 160.0f) / 900.0f;
        const float light = juce::jlimit (0.0f, 1.0f, 1.10f - std::sqrt (dx * dx + dy * dy));
        V v = mix (lo, hi, 0.10f + 0.62f * light * light);
        v = mul (v, 0.988f + 0.024f * hash ((int) (x * 0.04f) + 31 * (int) (y * 2.0f), (int) (y * 2.0f)));

        // the rim of the case
        const float rim = juce::jmin (juce::jmin (x, 1200.0f - x), juce::jmin (y, (float) H - y));
        if (rim < 1.6f)
        {
            const float k = 1.0f - rim / 1.6f;
            const bool lit = rim == y || rim == x;
            v = lit ? add (v, 0.30f * k * k) : mul (v, 1.0f - 0.55f * k);
        }

        for (const auto& w : wells)
        {
            const float px = x - w.getCentreX(), py = y - w.getCentreY(), hw = w.getWidth() * 0.5f, hh = w.getHeight() * 0.5f;
            const float r = juce::jmin (9.0f, hh);
            const float d = sdBox (px, py, hw, hh, r);
            if (d > 3.0f) continue;
            const float gy = sdBox (px, py + 0.5f, hw, hh, r) - sdBox (px, py - 0.5f, hw, hh, r);
            if (d > 0.0f)
            {
                // rolled edge into the well: dark above, bright below
                const float k = std::pow (1.0f - d / 3.0f, 2.0f);
                v = gy < 0 ? mul (v, 1.0f - 0.45f * k * -gy) : add (v, 0.34f * k * gy);
                v = mul (v, 1.0f - 0.25f * k * (1.0f - std::abs (gy)));
            }
            else
            {
                const float top = y - w.getY(), depth = juce::jlimit (0.0f, 1.0f, top / 34.0f);
                V fl = mul (deep, 0.30f + 0.62f * depth);
                fl = add (fl, 0.05f * step (w.getHeight() * 0.6f, w.getHeight(), top));
                fl = mul (fl, 0.55f + 0.45f * step (0.0f, 14.0f, -d));
                v = mix (v, fl, step (0.0f, 1.2f, -d));
            }
        }
        return pack (v, 1.0f);
    }); });
    // Colour only the pieces that are about to be seen and are out of date.
    constexpr int tw = 128, th = 32;
    const int cols = (m.w + tw - 1) / tw, rows = (m.h + th - 1) / th;
    if (! m.live.isValid()) { m.live = Image (Image::ARGB, m.w, m.h, true, juce::SoftwareImageType()); m.stamps.assign ((size_t) (cols * rows), 0); }
    const auto stamp = ((juce::uint64) current.hi.getARGB() << 32 | current.lo.getARGB()) ^ ((juce::uint64) current.deep.getARGB() << 13);
    const auto clip = (g.getClipBounds().toFloat() * scale).getSmallestIntegerContainer().expanded (2).getIntersection ({ 0, 0, m.w, m.h });
    if (clip.isEmpty()) return;
    {
        Image::BitmapData d (m.live, Image::BitmapData::readWrite);
        for (int ty = clip.getY() / th; ty <= (clip.getBottom() - 1) / th; ++ty)
            for (int tx = clip.getX() / tw; tx <= (clip.getRight() - 1) / tw; ++tx)
            {
                auto& st = m.stamps[(size_t) (ty * cols + tx)];
                if (st == stamp) continue;
                st = stamp;
                const int x = tx * tw, n = juce::jmin (tw, m.w - x);
                for (int y = ty * th; y < juce::jmin (m.h, (ty + 1) * th); ++y) colourRow (m, (size_t) (y * m.w + x), n, reinterpret_cast<juce::uint32*> (d.getPixelPointer (x, y)), current.hi, current.lo, current.deep);
            }
    }
    blit (g, m.live, {});
}

// ======================================================================= dome
void dome (Graphics& g, Rectangle<float> r, float radius, Colour col, float press, float lit, float bevel)
{
    const float s = scaleOf (g), m = 10.0f;
    const int w = juce::roundToInt (r.getWidth()), h = juce::roundToInt (r.getHeight());
    if (bevel <= 0) bevel = juce::jmin (4.0f, (float) juce::jmin (w, h) * 0.2f);
    const int pr = juce::roundToInt (press * 6), li = juce::roundToInt (lit * 10);
    const auto key = "d" + juce::String (w) + "," + juce::String (h) + "," + juce::String (radius, 1) + "," + juce::String (pr) + "," + juce::String (li) + "," + juce::String (s, 2) + "," + juce::String (bevel, 1);
    auto& m2 = cached (key, [&]
    {
        const V base = paintA;
        const float down = (float) pr / 6.0f, glow = (float) li / 10.0f;
        const float hw = (float) w * 0.5f, hh = (float) h * 0.5f;
        return raster (w + 20, h + 20, s, [=] (float x, float y)
        {
            const float px = x - m - hw, py = y - m - hh;
            const float d = sdBox (px, py, hw, hh, radius);
            const float a = step (0.7f, -0.7f, d);
            // cast shadow and the dark seat the button sits in
            const float sh = sdBox (px, py - 5.0f * (1.0f - down), hw, hh, radius);
            float shadow = 0.42f * std::pow (juce::jlimit (0.0f, 1.0f, 1.0f - sh / 6.5f), 2.0f) + (d < 1.6f ? 0.35f : 0.0f);      // a tighter shadow reads sharper
            if (a <= 0.0f) return pack (black, juce::jmin (0.75f, shadow));

            const float gx = sdBox (px + 0.5f, py, hw, hh, radius) - sdBox (px - 0.5f, py, hw, hh, radius);
            const float gy = sdBox (px, py + 0.5f, hw, hh, radius) - sdBox (px, py - 0.5f, hw, hh, radius);
            const float t = juce::jlimit (0.0f, 1.0f, -d / bevel);
            const float k = (1.0f - t) * (1.0f - t) * 1.5f;
            float nx = gx * k + px / hw * 0.10f, ny = gy * k + py / hh * 0.20f, nz = 1.0f;
            if (down > 0) { nx *= 1.0f - 0.35f * down; ny *= 1.0f - 0.35f * down; }
            const float len = std::sqrt (nx * nx + ny * ny + nz * nz); nx /= len; ny /= len; nz /= len;
            const float diff = juce::jmax (0.0f, nx * -0.34f + ny * -0.60f + nz * 0.725f);
            const float half = juce::jmax (0.0f, nx * -0.183f + ny * -0.323f + nz * 0.928f);
            V v = mul (base, 0.40f + 0.78f * diff);
            v = add (v, 0.07f * std::pow (half, 30.0f) * (1.0f - 0.5f * down));
            v = add (v, 0.20f * step (-0.34f, -0.62f, ny) * (1.0f - down));          // light caught on the shoulder
            v = add (v, 0.06f * step (0.50f, 0.66f, ny));                            // bounce from below
            v = mul (v, 1.0f - 0.16f * down);
            v = mul (v, 1.0f - 0.22f * step (-1.1f, -0.3f, d));                      // a fine dark edge, so the shape is crisp
            if (glow > 0) v = mix (v, add (mul (base, 1.15f), 0.16f), glow * 0.7f * (1.0f - 0.35f * std::hypot (px / hw, py / hh)));
            if (a >= 1.0f) return pack (v, 1.0f);
            const float sa = juce::jmin (0.75f, shadow) * (1 - a);
            return pack (mul (v, a / (a + sa)), a + sa);
        });
    });
    blit (g, tint (m2, col), r.withSizeKeepingCentre ((float) w, (float) h).expanded (m));
}

// ======================================================================= knob
void knob (Graphics& g, juce::Point<float> ce, float R)
{
    const float s = scaleOf (g);
    const int size = juce::roundToInt (R * 2 + 24);
    auto& img = cached ("k" + juce::String (R, 1) + "," + juce::String (s, 2), [&]
    {
        const V paint = mix (paintA, paintB, 0.45f), steel = paintA;
        const float mid = (float) size * 0.5f;
        return raster (size, size, s, [=] (float x, float y)
        {
            const float px = x - mid, py = y - mid, d = std::hypot (px, py), ang = std::atan2 (py, px);
            const float sh = std::hypot (px - 1.0f, py - 6.0f);
            const float shadow = 0.62f * std::pow (juce::jlimit (0.0f, 1.0f, 1.0f - (sh - R) / 10.0f), 1.8f);
            if (d > R + 0.8f) return pack (black, d < R + 3.0f ? juce::jmax (0.6f, shadow) : shadow);
            V v;
            const float cap = R * 0.90f;
            if (d > cap)
            {
                // fluted steel skirt
                const float flute = 0.5f + 0.5f * std::cos (ang * 30.0f);
                const float lightSide = 0.5f + 0.5f * std::cos (ang + 2.09f);
                v = mul (steel, (0.16f + 0.74f * lightSide) * (0.90f + 0.10f * flute));
                if (d < cap + 1.4f) v = mul (v, 0.35f);
            }
            else
            {
                // spun, tinted cap: light fans out in the turning marks
                const float fan = std::pow (std::abs (std::cos (ang - 0.95f)), 5.0f) + 0.75f * std::pow (std::abs (std::cos (ang - 2.25f)), 9.0f);
                const float ring = 0.96f + 0.08f * hash ((int) (d * 5.0f), 3);
                v = mul (paint, (0.66f + 0.42f * fan) * ring);
                v = add (v, 0.03f * fan);
                const float e = step (cap - 3.0f, cap, d);
                v = py < 0 ? add (v, e * 0.20f * -py / cap) : mul (v, 1.0f - e * 0.35f * py / cap);
            }
            const float a = step (R + 0.8f, R - 0.8f, d);
            return pack (v, juce::jmax (a, 0.6f));
        });
    });
    blit (g, tint (img, current.hi, current.lo), Rectangle<float> ((float) size, (float) size).withCentre (ce));
}

// =================================================================== cylinder
static const Image& strip (float h, float s, int kind)
{
    auto& m = cached ("c" + juce::String (h, 1) + "," + juce::String (s, 2) + "," + juce::String (kind), [&]
    {
        return raster (2, juce::roundToInt (h), s, [=] (float, float y)
        {
            const float u = juce::jlimit (-0.995f, 0.995f, y / h * 2.0f - 1.0f);
            const float nz = std::sqrt (1.0f - u * u);
            const float diff = juce::jmax (0.0f, u * -0.52f + nz * 0.854f);
            const float half = juce::jmax (0.0f, u * -0.27f + nz * 0.963f);
            const float spec = std::pow (half, 90.0f);
            if (kind == 1)
            {
                float m = 0.10f + 0.72f * diff * diff + 0.85f * std::pow (half, 26.0f);
                m += 0.16f * step (0.55f, 0.80f, u) * step (0.98f, 0.85f, u);
                return pack (mul (paintA, juce::jmin (1.95f, m * 1.15f)), 1.0f);
            }
            // Light sits high, so the highlight lands above the lettering and the underside stays readable.
            juce::ignoreUnused (spec);
            const float d2 = juce::jmax (0.0f, u * -0.32f + nz * 0.947f);
            const float shade = 0.22f + 0.92f * std::pow (d2, 0.85f);
            const float dark = juce::jlimit (0.0f, 1.0f, 1.0f - shade);
            const float glint = std::pow (juce::jmax (0.0f, u * -0.56f + nz * 0.828f), 240.0f);
            const float white = kind == 2 ? 0.08f * glint + 0.03f * step (-0.2f, -0.7f, u) * nz
                                          : 0.16f * glint + 0.05f * step (-0.30f, -0.62f, u) * nz;
            // white over black, premultiplied
            return pack (add (black, white / juce::jmax (0.0001f, white + dark * (1 - white))), white + dark * (1 - white));
        });
    });
    return tint (m, kind == 1 ? current.hi : Colour());
}

void cylinder (Graphics& g, Rectangle<float> r, float strength)
{
    const auto& i = strip (r.getHeight(), scaleOf (g), strength < 1.0f ? 2 : 0);
    g.setOpacity (strength);
    g.drawImage (i, r, juce::RectanglePlacement::stretchToFit);
    g.setOpacity (1.0f);
}
void metal (Graphics& g, Rectangle<float> r)
{
    g.setOpacity (1.0f); g.drawImage (strip (r.getHeight(), scaleOf (g), 1), r, juce::RectanglePlacement::stretchToFit);
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillRect (r.withWidth (1.0f));
    g.fillRect (r.withLeft (r.getRight() - 1.0f));
}

void slotField (Graphics& g, Rectangle<float> r, float radius, bool hot)
{
    const float s = scaleOf (g);
    const int w = juce::roundToInt (r.getWidth()), h = juce::roundToInt (r.getHeight());
    auto& img = cached ("f" + juce::String (w) + "," + juce::String (h) + "," + juce::String (radius, 1) + (hot ? "h" : "n") + juce::String (s, 2), [&]
    {
        const V deep = paintA;
        const float hw = (float) w * 0.5f, hh = (float) h * 0.5f;
        return raster (w + 8, h + 8, s, [=] (float x, float y)
        {
            const float px = x - 4 - hw, py = y - 4 - hh, d = sdBox (px, py, hw, hh, radius);
            if (d > 0.5f)
            {
                const float k = juce::jlimit (0.0f, 1.0f, 1.0f - (d - 0.5f) / 2.5f);
                return py > 0 ? pack (add (black, 1.0f), 0.24f * k * juce::jmin (1.0f, std::abs (py) / hh)) : pack (black, 0.28f * k);
            }
            const float v = (y - 4) / (float) h;
            V col = mul (deep, (hot ? 1.25f : 0.72f) + 0.55f * v);
            col = mul (col, 0.60f + 0.40f * step (0.0f, 7.0f, -d + 5.0f * step (-0.6f, 0.8f, py / hh)));
            col = add (col, 0.09f * step (-1.3f, -0.4f, d) * step (0.1f, 0.6f, py / hh));            // a thin bright lip along the bottom edge
            return pack (col, 0.94f);
        });
    });
    blit (g, tint (img, current.deep), r.withSizeKeepingCentre ((float) w, (float) h).expanded (4));
}

void engrave (Graphics& g, const juce::String& s, Rectangle<float> r, const juce::Font& f, juce::Justification j, float alpha)
{
    g.setColour (juce::Colours::black.withAlpha (0.40f * alpha));
    musicIn (g, f, s, r.translated (0, -1.0f), j);
    g.setColour (juce::Colours::white.withAlpha (alpha));
    musicIn (g, f, s, r, j);
}

void plate (Graphics& g, Rectangle<float> r, float radius, float shadow)
{
    const float s = scaleOf (g), m = 30;
    const int w = juce::roundToInt (r.getWidth()), h = juce::roundToInt (r.getHeight());
    auto& img = cached ("p" + juce::String (w) + "," + juce::String (h) + "," + juce::String (radius, 1) + "," + juce::String (shadow, 1) + "," + juce::String (s, 2), [&]
    {
        const float hw = (float) w * 0.5f, hh = (float) h * 0.5f, reach = 18.0f * shadow;
        return raster (w + 60, h + 60, s, [=] (float x, float y)
        {
            const float px = x - m - hw, py = y - m - hh, d = sdBox (px, py, hw, hh, radius);
            const float sh = 0.45f * std::pow (juce::jlimit (0.0f, 1.0f, 1.0f - sdBox (px, py - 5.0f * shadow, hw, hh, radius) / reach), 2.0f);
            const float a = step (0.7f, -0.7f, d);
            if (a <= 0) return pack (black, sh);
            V v = mix (mix (paintB, paintA, 0.22f), mix (paintB, paintC, 0.35f), juce::jlimit (0.0f, 1.0f, (py + hh) / (float) h));
            v = add (v, 0.18f * step (-1.6f, -0.6f, d));
            const float sa = sh * (1 - a);
            return pack (mul (v, a / (a + sa)), a + sa);
        });
    });
    blit (g, tint (img, current.hi, current.lo, current.deep), r.withSizeKeepingCentre ((float) w, (float) h).expanded (m));
}

// ================================================================ LookAndFeel
LookAndFeel::LookAndFeel()
{
    setColour (juce::TextEditor::textColourId, juce::Colours::white);
    setColour (juce::TextEditor::highlightColourId, Colour (0x50ffffff));
    setColour (juce::CaretComponent::caretColourId, juce::Colours::white);
    setDefaultSansSerifTypeface (text (12).getTypefacePtr());
}
void LookAndFeel::drawPopupMenuBackgroundWithOptions (Graphics& g, int w, int h, const juce::PopupMenu::Options&)
{
    g.setGradientFill (juce::ColourGradient (current.lo, 0, 0, current.deep, 0, (float) h, false));
    g.fillAll();
    g.setColour (current.pale.withAlpha (0.30f));
    g.drawRect (0, 0, w, h, 1);
}
void LookAndFeel::getIdealPopupMenuItemSize (const juce::String& t, bool sep, int, int& w, int& h)
{
    if (sep) { w = 50; h = 11; return; }
    h = 28; w = juce::roundToInt (musicWidth (text (15), t)) + 64;
}
void LookAndFeel::drawPopupMenuItem (Graphics& g, const Rectangle<int>& area, bool sep, bool active, bool hot, bool ticked, bool sub,
                                     const juce::String& t, const juce::String& shortcut, const juce::Drawable*, const Colour*)
{
    auto r = area.toFloat();
    if (sep) { g.setColour (current.pale.withAlpha (0.18f)); g.fillRect (r.withSizeKeepingCentre (r.getWidth() - 24, 1.0f)); return; }
    if (hot && active) { g.setColour (current.accent); g.fillRoundedRectangle (r.reduced (6, 1), 3); }
    g.setColour ((hot && active ? ink : current.pale).withAlpha (active ? 1.0f : 0.4f));
    auto inner = r.reduced (14, 0);
    if (ticked) g.fillEllipse (inner.removeFromLeft (14).withSizeKeepingCentre (7, 7)); else inner.removeFromLeft (14);
    musicIn (g, ticked ? bold (15) : text (15), t, inner.withTrimmedRight (20), juce::Justification::centredLeft);
    if (shortcut.isNotEmpty()) musicIn (g, text (13), shortcut, inner, juce::Justification::centredRight);
    if (sub)
    {
        juce::Path p; const auto cpt = inner.removeFromRight (10).getCentre();
        p.startNewSubPath (cpt.x - 3, cpt.y - 4); p.lineTo (cpt.x + 2, cpt.y); p.lineTo (cpt.x - 3, cpt.y + 4);
        g.strokePath (p, juce::PathStrokeType (2.0f));
    }
}
void LookAndFeel::drawPopupMenuSectionHeader (Graphics& g, const Rectangle<int>& a, const juce::String& t)
{
    g.setColour (current.pale.withAlpha (0.6f));
    musicIn (g, bold (13), t, a.toFloat().reduced (28, 0), juce::Justification::centredLeft);
}
void LookAndFeel::drawScrollbar (Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vertical, int start, int size, bool over, bool down)
{
    if (! vertical || size <= 0) return;
    juce::ignoreUnused (h, y);
    auto r = Rectangle<float> ((float) x, (float) start, (float) w, (float) size).reduced (3, 2);
    g.setColour (current.pale.withAlpha (down ? 0.6f : over ? 0.45f : 0.28f));
    g.fillRoundedRectangle (r, r.getWidth() / 2);
}
}
