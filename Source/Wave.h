#pragma once
// Ένα δικό σου wave για τις φωνές: όποιο μήκος κι αν έχει, σε καθαρές μικρότερες εκδοχές για τις ψηλές νότες. Χωρίς JUCE.
#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

namespace prisma
{
struct Wave
{
    static constexpr double root = 261.6255653;          // το αρχείο παίζει στο δικό του ύψος στο C4
    std::vector<std::vector<float>> level;               // level[k]: 2^k φορές πιο αραιό
    int length = 0, loopStart = 0;                       // σε δείγματα του level[0]
    bool loops = false, cycle = false;
    double step = 1;                                     // δείγματα ανά δευτερόλεπτο στο C4
    std::vector<float> peaks;                            // για την εικόνα, 0..1

    // μονοφωνικός ήχος → έτοιμο wave (όχι στο audio thread)
    static std::shared_ptr<Wave> make (std::vector<float> x, double rate)
    {
        const int n0 = (int) x.size();
        if (n0 < 2 || rate <= 0) return nullptr;
        double mean = 0;
        for (float& v : x) { if (! std::isfinite (v)) v = 0; mean += v; }
        for (float& v : x) v -= (float) (mean / n0);
        // στάθμη: η δυνατότερη στιγμή των 100 ms φτάνει τον θόρυβο της μηχανής
        const int win = std::max (1, std::min (n0, (int) (rate * 0.1)));
        double e = 0, loud = 0; float top = 0;
        for (int i = 0; i < n0; ++i)
        {
            e += (double) x[(size_t) i] * x[(size_t) i];
            if (i >= win) e -= (double) x[(size_t) (i - win)] * x[(size_t) (i - win)];
            loud = std::max (loud, e); top = std::max (top, std::abs (x[(size_t) i]));
        }
        const double rms = std::sqrt (loud / win);
        if (top < 1.0e-5f) return nullptr;
        const float g = (float) std::min (1.1 / rms, 5.0 / top);
        for (float& v : x) v *= g;

        auto w = std::make_shared<Wave>();
        w->peaks.assign (64, 0.0f);
        for (int i = 0; i < n0; ++i) { auto& p = w->peaks[(size_t) ((long long) i * 64 / n0)]; p = std::max (p, std::abs (x[(size_t) i]) / (top * g)); }
        w->cycle = n0 < 4096;                             // ένας κύκλος, όπως τα ξεχωρίζει και το Wave Drum
        if (w->cycle)
        {
            constexpr int N = 2048;
            const int h = std::min (n0 / 2, N / 2 - 1);   // περιοδική αναδειγματοληψία από τις αρμονικές
            std::vector<float> y ((size_t) N, 0.0f);
            std::vector<double> si ((size_t) N);
            for (int i = 0; i < N; ++i) si[(size_t) i] = std::sin (6.283185307179586 * i / N);
            for (int k = 1; k <= h; ++k)
            {
                double a = 0, b = 0, c = 1, s = 0; const double t = 6.283185307179586 * k / n0, ct = std::cos (t), st = std::sin (t);
                for (int i = 0; i < n0; ++i) { a += x[(size_t) i] * c; b += x[(size_t) i] * s; const double q = c * ct - s * st; s = s * ct + c * st; c = q; }
                const double m = (2 * k == n0 ? 1.0 : 2.0) / n0; a *= m; b *= m;
                for (int i = 0; i < N; ++i) { const int j = (int) ((long long) i * k % N); y[(size_t) i] += (float) (a * si[(size_t) ((j + N / 4) % N)] + b * si[(size_t) j]); }
            }
            x = std::move (y);
            w->length = N; w->loops = true; w->loopStart = 0; w->step = N * root;
        }
        else
        {
            // ό,τι σβήνει μόνο του παίζει μία φορά, τα υπόλοιπα συνεχίζουν όσο κρατάς τη νότα
            double tail = 0; const int from = n0 - n0 / 10;
            for (int i = from; i < n0; ++i) tail += (double) x[(size_t) i] * x[(size_t) i];
            tail = std::sqrt (tail / (n0 - from));
            w->loops = tail > 0.03 * std::sqrt (loud / win) * g;
            w->length = n0; w->step = rate;
            if (w->loops)
            {
                w->length = n0 / 256 * 256; x.resize ((size_t) w->length);
                const int f = w->loopStart = std::max (256, std::min (w->length / 4, (int) (rate * 0.25)) / 256 * 256);
                for (int i = 0; i < f; ++i)               // το τέλος δένει με την αρχή
                {
                    const double t = 1.5707963267948966 * i / f;
                    float& v = x[(size_t) (w->length - f + i)];
                    v = (float) (v * std::cos (t) + x[(size_t) i] * std::sin (t));
                }
            }
            else for (int i = 0; i < std::min (64, n0); ++i) x[(size_t) (n0 - 1 - i)] *= (float) i / 64;
        }
        // κάθε επίπεδο: φίλτρο και μισά δείγματα
        double h[16]; double sum = 0.46;
        for (int i = 1; i < 16; ++i) { const double p = 3.141592653589793 * i, a = std::sin (0.46 * p) / p * (0.42 + 0.5 * std::cos (p / 16) + 0.08 * std::cos (2 * p / 16)); h[i] = a; sum += 2 * a; }
        w->level.push_back (std::move (x));
        for (int k = 1; k <= 8; ++k)
        {
            const auto& a = w->level.back();
            const int na = (int) a.size(), loop = w->loopStart >> (k - 1);
            if (na < 32) break;
            auto at = [&] (int i) -> double { if (w->cycle) return a[(size_t) ((i % na + na) % na)]; if (i < 0) return 0; if (i >= na) { if (! w->loops) return 0; i = loop + (i - na) % (na - loop); } return a[(size_t) i]; };
            std::vector<float> b ((size_t) ((na + 1) / 2));
            for (int i = 0; i < (int) b.size(); ++i) { double v = 0.46 * a[(size_t) (2 * i)]; for (int j = 1; j < 16; ++j) v += h[j] * (at (2 * i - j) + at (2 * i + j)); b[(size_t) i] = (float) (v / sum); }
            w->level.push_back (std::move (b));
        }
        return w;
    }

    // n δείγματα από τη θέση pos, με ταχύτητα inc (δείγματα του level[0] ανά δείγμα εξόδου)
    void read (float* out, int n, double& pos, double inc) const
    {
        int k = 0;
        for (double r = inc / 1.2; r > 1 && k + 1 < (int) level.size(); r *= 0.5) ++k;
        const auto& a = level[(size_t) k];
        const int na = (int) a.size(), loop = loopStart >> k;
        const double scale = 1.0 / (1 << k);
        auto at = [&] (int i) -> float { if (i < 0) return cycle ? a[(size_t) (i + na)] : 0.0f; if (i >= na) { if (! loops) return 0.0f; i = loop + (i - na); } return a[(size_t) i]; };
        for (int i = 0; i < n; ++i)
        {
            if (pos >= length) { if (! loops) { out[i] = 0; continue; } while (pos >= length) pos -= length - loopStart; }
            const double p = pos * scale; const int j = (int) p; const float f = (float) (p - j);
            const float y0 = at (j - 1), y1 = at (j), y2 = at (j + 1), y3 = at (j + 2);
            const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2 * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
            out[i] = ((c3 * f + c2) * f + c1) * f + y1;
            pos += inc;
        }
    }
};
}
