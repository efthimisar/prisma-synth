#pragma once
// Οι εικόνες του Prisma Synth. Ο ίδιος κώδικας ζωγραφίζει το παράθυρο στο Mac και τα κομμάτια για το S88.
#include <juce_gui_basics/juce_gui_basics.h>
#include "Params.h"

namespace prisma::look
{
using juce::Graphics; using juce::Colour; using juce::Path; using juce::String;
const Colour bg { 0xff111319 }, line { 0xff262a34 }, dim { 0xff8a91a1 }, label { 0xffaeb4c2 }, ink { 0xffe9ebf1 },
             orange { 0xffd9774b }, green { 0xff4f9a8c }, yellow { 0xffd6a544 };

inline juce::Font& typeface() { static juce::Font f { juce::FontOptions() }; return f; }
inline void text (Graphics& g, float x, float y, float size, const String& t, Colour c = ink, int align = 0, float spacing = 0)   // y: η γραμμή, align -1 0 1
{
    auto f = typeface().withPointHeight (size);
    if (spacing > 0) f.setExtraKerningFactor (spacing / size);
    juce::GlyphArrangement a;
    a.addLineOfText (f, t, 0, y);
    const float w = a.getBoundingBox (0, -1, true).getWidth() - spacing;
    a.moveRangeOfGlyphs (0, -1, x - (align < 0 ? 0 : align > 0 ? w : w / 2), 0);
    g.setColour (c);
    a.draw (g);
}
inline void fill (Graphics& g, const Path& p, Colour c, float o = 1) { g.setColour (c.withMultipliedAlpha (o)); g.fillPath (p); }
inline void stroke (Graphics& g, const Path& p, Colour c, float w = 4, float o = 1)
{
    g.setColour (c.withMultipliedAlpha (o));
    g.strokePath (p, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}
inline void dot (Graphics& g, float x, float y, float r = 7)
{
    g.setColour (bg); g.fillEllipse (x - r - 1.5f, y - r - 1.5f, 2 * r + 3, 2 * r + 3);
    g.setColour (ink); g.fillEllipse (x - r + 1.5f, y - r + 1.5f, 2 * r - 3, 2 * r - 3);
}
template <class F> Path plot (F f, int n, float x0, float x1)
{
    Path p;
    for (int i = 0; i <= n; ++i)
    {
        const float t = (float) i / (float) n, x = x0 + (x1 - x0) * t;
        if (i == 0) p.startNewSubPath (x, f (t)); else p.lineTo (x, f (t));
    }
    return p;
}
inline Path closed (Path p, float x1, float x0, float y) { p.lineTo (x1, y); p.lineTo (x0, y); p.closeSubPath(); return p; }

// ---- ένα control στη στήλη του: x = αρχή, w = πλάτος, H = ύψος, v = 0..1
inline void wave (Graphics& g, int kind, float x, float w, float H, float v, Colour c)
{
    const float p = w * 0.12f, L = w - 2 * p, m = H / 2;
    x += p;
    auto shape = [&] (float a)
    {
        Path s;
        if (kind == 0)
        {
            s.startNewSubPath (x, m + a);
            for (int i = 0; i < 3; ++i) { s.lineTo (x + L * (float) (i + 1) / 3, m - a); s.lineTo (x + L * (float) (i + 1) / 3, m + a); }
        }
        else if (kind == 1)
            for (int i = 0; i < 6; i += 2) s.addRectangle (x + (float) i * L / 6, m - a, L / 6, 2 * a);
        else if (kind == 2) { s.addRectangle (x, m - a, L / 2, a); s.addRectangle (x + L / 2, m, L / 2, a); }
        else
        {
            int r = 7; const int n = 26; juce::Array<float> q;
            s.startNewSubPath (x, m);
            for (int i = 1; i < n; ++i) { r = (r * 137 + 71) % 997; q.add (0.35f + 0.65f * (float) r / 997); s.lineTo (x + L * (float) i / n, m - a * q.getLast()); }
            s.lineTo (x + L, m);
            for (int i = n - 1; i > 0; --i) s.lineTo (x + L * (float) i / n, m + a * q[i - 1]);
        }
        s.closeSubPath();
        return s;
    };
    fill (g, shape (H * 0.46f), c, 0.13f);
    fill (g, shape (juce::jmax (1.5f, H * 0.46f * v)), c);
}
// το σχήμα ενός φορτωμένου αρχείου
inline void waveform (Graphics& g, float x, float w, float H, float v, const std::vector<float>& peaks, Colour c)
{
    const float p = w * 0.12f, L = w - 2 * p, m = H / 2; const int n = (int) peaks.size();
    for (int k = 0; k < 2; ++k)
    {
        const float a = H * 0.46f * (k == 0 ? 1.0f : v);
        Path s;
        for (int i = 0; i < n; ++i) { const float X = x + p + L * (float) i / (float) (n - 1), Y = m - juce::jmax (1.0f, a * peaks[(size_t) i]); if (i == 0) s.startNewSubPath (X, Y); else s.lineTo (X, Y); }
        for (int i = n - 1; i >= 0; --i) s.lineTo (x + p + L * (float) i / (float) (n - 1), m + juce::jmax (1.0f, a * peaks[(size_t) i]));
        s.closeSubPath();
        fill (g, s, c, k == 0 ? 0.13f : 1.0f);
    }
}
inline void folder (Graphics& g, float x, float y, Colour c)
{
    g.setColour (c);
    g.fillRoundedRectangle (x, y, 11, 8, 2.5f); g.fillRoundedRectangle (x, y + 3, 22, 14, 3);
}
inline void octave (Graphics& g, float x, float w, float H, float v, Colour c)
{
    const float p = w * 0.12f, u = (w - 2 * p) / 3;
    for (int i = 0; i < 3; ++i)
    {
        g.setColour (c.withMultipliedAlpha (i == juce::roundToInt (v * 2) ? 1.0f : 0.16f));
        g.fillRoundedRectangle (x + p + (float) i * u, H * 0.68f - (float) i * H * 0.29f, u - 3, H * 0.24f, 3);
    }
}
inline void width (Graphics& g, float x, float w, float H, float v, Colour c)      // 0 = τετράγωνο, 10 = στενός παλμός
{
    const float p = w * 0.12f, u = (w - 2 * p) / 2, k = u * (0.5f - 0.42f * v);
    for (int i = 0; i < 2; ++i) fill (g, [&] { Path s; s.addRectangle (x + p + (float) i * u, H * 0.08f, k, H * 0.87f); return s; }(), c);
}
inline void motion (Graphics& g, float x, float w, float H, float v, Colour c)
{
    const float p = w * 0.12f, L = w - 2 * p;
    for (int i = 4; i >= 0; --i) { Path s; s.addRectangle (x + p, H * 0.08f, L * (0.3f + (float) i * 0.17f * v), H * 0.87f); fill (g, s, c, i > 0 ? 0.17f : 1.0f); }
}
inline void stereo (Graphics& g, float x, float w, float H, float v, Colour c)
{
    const float p = w * 0.12f, q = x + w / 2, r = juce::jmin (H * 0.1f, w * 0.09f);
    static constexpr float where[] = { -1, 1, -0.58f, 0.58f, -0.26f, 0.26f };
    g.setColour (dim.withAlpha (0.6f));
    const float dash[] = { 3, 5 };
    g.drawDashedLine ({ q, H * 0.04f, q, H * 0.96f }, dash, 2, 1.5f);
    g.setColour (c);
    for (int i = 0; i < 6; ++i) g.fillEllipse (q + where[i] * (w / 2 - p - r) * v - r, H * (0.2f + 0.3f * (float) (i / 2)) - r, 2 * r, 2 * r);
}
inline void bars (Graphics& g, int kind, float x, float w, float H, float v, Colour c)      // TOUCH ENVELOPE LFO KEYS
{
    const float p = w * 0.12f, L = w - 2 * p;
    auto f = [kind] (float t)
    {
        if (kind == 0) return t * t;
        if (kind == 1) return t < 0.2f ? t / 0.2f : t < 0.45f ? 1 - (t - 0.2f) * 1.8f : t < 0.7f ? 0.55f : 0.55f * (1 - (t - 0.7f) / 0.3f);
        if (kind == 2) return 0.5f - 0.5f * std::cos (t * 12.566f);
        return (float) (juce::jmin (3, (int) (t * 4)) + 1) / 4;
    };
    for (int k = 0; k < 2; ++k)
    {
        const float a = k == 0 ? 1.0f : juce::jmax (0.015f, v);
        fill (g, closed (plot ([&] (float t) { return H * 0.95f - H * 0.87f * a * f (t); }, 120, x + p, x + p + L), x + p + L, x + p, H * 0.95f), c, k == 0 ? 0.13f : 1.0f);
    }
}

// ---- μία εικόνα για τέσσερα controls
inline void filter (Graphics& g, float W, float H, float lcv, float cut, float res, float drv, Colour c)
{
    const float lc = W * (0.45f * lcv - 0.06f), cx = W * (0.1f + 0.8f * cut), b = H * 0.42f;
    auto f = [=] (float t)
    {
        const float x = t * W; float y = b;
        if (x < lc + W * 0.06f) { const float u = (lc + W * 0.06f - x) / (W * 0.06f); y += u * u * H * 0.13f; }
        const float u = (x - cx) / (W * 0.075f);
        y -= res * H * 0.38f * std::exp (-u * u * 1.3f);
        if (u > 0) y += u * u * H * 0.12f;
        return juce::jlimit (3.0f, H, y);
    };
    const auto d = plot (f, 240, 0, W);
    fill (g, closed (d, W, 0, H), c, 0.28f + 0.6f * drv);
    stroke (g, d, c);
    const float lx = juce::jlimit (7.0f, W - 7, lc + W * 0.05f), x2 = juce::jlimit (7.0f, W - 7, cx);
    dot (g, lx, f (lx / W)); dot (g, x2, f (x2 / W));
}
inline void envelope (Graphics& g, float W, float H, float a, float d, float s, float r, Colour c)
{
    const float w = W / 4, t = 8, b = H, sy = t + (H - t - 4) * (1 - s), xa = w * (0.05f + 0.9f * a), xd = xa + w * (0.15f + 1.05f * d), xs = w * 3, xr = xs + w * (0.08f + 0.84f * r);
    Path p;
    p.startNewSubPath (0, b); p.quadraticTo (xa * 0.45f, t + 8, xa, t); p.quadraticTo (xa + (xd - xa) * 0.25f, sy, xd, sy); p.lineTo (xs, sy);
    p.quadraticTo (xs + (xr - xs) * 0.25f, b, xr, b);
    auto q = p; q.closeSubPath();
    fill (g, q, c, 0.42f); stroke (g, p, c);
    dot (g, xa, t); dot (g, xd, sy); dot (g, xs, sy); dot (g, xr, b - 5);
}
inline float lfoWave (int shape, float turns)
{
    const float f = turns - std::floor (turns);
    if (shape == 1) return f < 0.5f ? 1.0f : -1.0f;
    if (shape == 2) { static constexpr float r[] = { 0.3f, -0.8f, 0.9f, -0.2f, 0.6f, -1, 0.1f, 0.75f, -0.55f }; return r[(int) (turns * 2) % 9]; }
    return f < 0.25f ? 4 * f : f < 0.75f ? 2 - 4 * f : 4 * f - 4;
}
inline void lfo (Graphics& g, float W, float H, float del, float spd, int shape, float vib, Colour c)
{
    const float x0 = W * 0.3f * del + 7;
    const auto d = plot ([=] (float t) { return H / 2 - H * 0.45f * (0.25f + 0.75f * vib) * (del > 0.01f ? juce::jmin (1.0f, t * 2.6f / (0.2f + del)) : 1.0f) * lfoWave (shape, t * (1.5f + 6.5f * spd)); }, 600, x0, W - 3);
    Path s; s.startNewSubPath (0, H / 2); s.lineTo (x0, H / 2);
    stroke (g, s, c, 4, 0.4f);
    fill (g, closed (d, W - 3, x0, H / 2), c, 0.42f);
    stroke (g, d, c);
    dot (g, x0, H / 2);
}
inline void playIcon (Graphics& g, float x, float y, float r, Colour c)
{
    Path p; p.addTriangle (x - r * 0.65f, y - r, x + r, y, x - r * 0.65f, y + r);
    fill (g, p, c); stroke (g, p, c, r * 0.18f);
}

inline Colour colourOf (int id)
{
    return id <= Stereo || id == Select ? orange : id <= Keys ? green : yellow;
}
// Η εικόνα ενός control μόνη της (S88): 0,0 έως w,H
inline void single (Graphics& g, int id, float w, float H, float v)
{
    const auto c = colourOf (id);
    Graphics::ScopedSaveState keep (g);
    const float p = w * 0.08f, L = w - 2 * p;
    if (id <= WaveMix) return wave (g, id, 0, w, H, v, c);
    if (id == Octave) return octave (g, 0, w, H, v, c);
    if (id == Width) return width (g, 0, w, H, v, c);
    if (id == Motion) return motion (g, 0, w, H, v, c);
    if (id == Stereo) return stereo (g, 0, w, H, v, c);
    if (id >= Touch && id <= Keys) return bars (g, id - Touch, 0, w, H, v, c);
    g.addTransform (juce::AffineTransform::translation (p, 0));
    if (id >= LowCut && id <= Drive)
    {
        const float b = H * 0.45f;
        const float k = L * (id == LowCut ? 0.75f * v : id == Cutoff ? 0.1f + 0.8f * v : 0.55f);
        const auto d = plot ([&] (float t)
        {
            const float x = t * L, u = (x - k) / (L * 0.16f);
            float y = b;
            if (id == LowCut) { if (x < k) { const float q = (k - x) / (L * 0.16f); y += q * q * H * 0.14f; } }
            else { if (u > 0) y += u * u * H * 0.14f; if (id == Reso) y -= v * H * 0.4f * std::exp (-u * u * 1.3f); }
            return juce::jlimit (4.0f, H - 2, y);
        }, 120, 2, L - 2);
        fill (g, closed (d, L - 2, 2, H - 2), c, id == Drive ? 0.15f + 0.85f * v : 0.35f);
        stroke (g, d, c);
        if (id == LowCut) dot (g, juce::jlimit (7.0f, L - 7, k), b);
        if (id == Cutoff) dot (g, juce::jlimit (7.0f, L - 7, k), b);
        if (id == Reso) dot (g, k, juce::jlimit (4.0f, H, b - v * H * 0.4f));
        return;
    }
    if (id >= Attack && id <= Release)
    {
        const float t = 8, b = H - 5; Path d; float x = 0, y = 0;
        if (id == Attack) { x = 7 + (L - 14) * v; y = t; d.startNewSubPath (2, b); d.quadraticTo (2 + (x - 2) * 0.45f, t + 6, x, t); d.lineTo (L - 2, t); }
        if (id == Decay) { x = 12 + (L - 19) * v; y = H * 0.62f; d.startNewSubPath (2, t); d.quadraticTo (2 + (x - 2) * 0.25f, y, x, y); d.lineTo (L - 2, y); }
        if (id == Sustain) { x = L / 2; y = t + (b - t) * (1 - v); d.startNewSubPath (2, y); d.lineTo (L - 2, y); }
        if (id == Release) { x = 12 + (L - 19) * v; y = b; d.startNewSubPath (2, t); d.quadraticTo (2 + (x - 2) * 0.25f, b, x, b); }
        fill (g, closed (d, id == Release ? x : L - 2, 2, b), c, 0.42f);
        stroke (g, d, c); dot (g, x, y);
        return;
    }
    if (id >= Delay && id <= Vibrato)
    {
        const float x0 = id == Delay ? 7 + (L - 30) * v : 2, turns = id == Speed ? 1 + 6 * v : id == Delay ? 2.5f * (L - x0) / L : 2.0f, amp = H * 0.42f * (id == Vibrato ? juce::jmax (0.03f, v) : 1.0f);
        const auto d = plot ([&] (float t) { return H / 2 - amp * (id == Delay ? juce::jmin (1.0f, t * 2.2f) : 1.0f) * lfoWave (id == Shape ? juce::roundToInt (v * 2) : 0, t * turns); }, 400, x0, L - 2);
        fill (g, closed (d, L - 2, x0, H / 2), c, 0.42f); stroke (g, d, c);
        if (id == Delay) { Path s; s.startNewSubPath (0, H / 2); s.lineTo (x0, H / 2); stroke (g, s, c, 4, 0.4f); dot (g, x0, H / 2); }
        return;
    }
    if (id == Select)
    {
        static constexpr float len[] = { 0.7f, 0.9f, 0.6f, 0.84f, 0.75f };
        const int now = juce::roundToInt (v * 63) % 5;           // κάθε βήμα κουνά τη γραμμή
        for (int i = 0; i < 5; ++i)
        {
            const bool on = i == now; const float h = on ? 13.0f : 8.0f;
            g.setColour (c.withMultipliedAlpha (on ? 1.0f : 0.22f));
            g.fillRoundedRectangle (4, H * (0.12f + 0.19f * (float) i) - h / 2, (L - 8) * (on ? 1.0f : len[i]), h, 4);
        }
        return;
    }
    const float cx = L / 2, cy = H / 2, r = juce::jmin (L, H) * 0.4f;
    const bool on = v > 0.5f;
    if (id == Rate)
    {
        const int n = 1 << juce::roundToInt (v * 4);             // 1/2: μία κουκκίδα, 1/32: 16
        const int rows = n > 8 ? 4 : n > 2 ? 2 : 1, cols = n / rows;
        const float q = juce::jmin (L / 4.4f, H / 4.4f);
        g.setColour (yellow);
        for (int i = 0; i < n; ++i)
        {
            const float R = q * 0.32f, X = cx + ((float) (i % cols) - (float) (cols - 1) / 2) * q, Y = cy + ((float) (i / cols) - (float) (rows - 1) / 2) * q;
            g.fillEllipse (X - R, Y - R, 2 * R, 2 * R);
        }
        return;
    }
    const auto lit = id == Rec ? orange : yellow;
    g.setColour (on ? lit : line);
    g.fillEllipse (cx - r, cy - r, 2 * r, 2 * r);
    const auto mark = on ? bg : id == Rest ? ink : lit;
    if (id == Rec) { g.setColour (mark); g.fillEllipse (cx - r * 0.38f, cy - r * 0.38f, r * 0.76f, r * 0.76f); }
    if (id == Play) playIcon (g, cx, cy, r * 0.42f, mark);
    if (id == Rest) { g.setColour (mark); g.drawEllipse (cx - r * 0.36f, cy - r * 0.36f, r * 0.72f, r * 0.72f, 4); }
}
}
