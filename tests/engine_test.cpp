// Δοκιμές της μηχανής χωρίς JUCE.
#include "Synth.h"
#include <chrono>
#include <cstdio>
#if defined(__SSE__)
#include <xmmintrin.h>
#endif
using namespace prisma;
static int bad = 0;
#define CHECK(c, ...) do { bool k = (c); bad += ! k; printf (k ? "PASS " : "FAIL "); printf (__VA_ARGS__); printf ("\n"); } while (0)
struct Out { std::vector<float> l, r; };
static void run (Synth& s, Out& o, double sec, double R, double bpm = 120, bool host = false, double* song = nullptr)
{
    for (int at = 0; at < (int) (sec * R); at += 16)
    {
        float a[16], b[16];
        s.render (a, b, 16, host, song ? *song : 0, bpm / 60 / R);
        if (song) *song += 16 * bpm / 60 / R;
        o.l.insert (o.l.end(), a, a + 16); o.r.insert (o.r.end(), b, b + 16);
    }
}
static double rms (const std::vector<float>& x, size_t a = 0, size_t b = 0) { if (! b) b = x.size(); double e = 0; for (size_t i = a; i < b; ++i) e += x[i] * x[i]; return std::sqrt (e / (double) (b - a)); }
static double pitch (const std::vector<float>& x, double R, double near)
{   // αυτοσυσχέτιση: πρώτα μία περίοδος (±10%), μετά πολλές μαζί γύρω από αυτήν για ακρίβεια
    const int N = 24000, off = (int) x.size() - 2 * N;
    auto corr = [&] (double q) { double c = 0; for (int i = 0; i < N; ++i) { const double t = i + off + q; const int k = (int) t; const double f = t - k; c += x[(size_t) (i + off)] * (x[(size_t) k] * (1 - f) + x[(size_t) k + 1] * f); } return c; };
    double at = R / near, span = 0.1;
    for (int periods = 1; periods * at < 8000; periods *= 3)
    {
        double best = -1e9, found = at;
        for (int j = -100; j <= 100; ++j) { const double p = at * (1 + span * j / 100), c = corr (p * periods); if (c > best) { best = c; found = p; } }
        at = found; span = std::max (span / 12, 0.0002);
    }
    return R / at;
}
int main()
{
#if defined(__SSE__)
    _mm_setcsr (_mm_getcsr() | 0x8040);
#endif
    const double R = 48000;
    for (int n : { 21, 28, 33, 40, 45, 60, 69, 84, 96, 100 })
    {
        Synth s; s.s.voices = 1; s.s.env = 0; s.s.cutoff = 1; s.s.reso = 0; s.s.motion = 0; s.s.pulse = 0; s.s.sub = 0; s.s.saw = 1; s.prepare (R);
        Out o; s.noteOn (n, 1); run (s, o, 1.5, R);
        const double want = 440 * std::pow (2, (n - 69) / 12.0), got = pitch (o.l, R, want);
        CHECK (std::abs (1200 * std::log2 (got / want)) < 12, "νότα %d: %.2f Hz αντί %.2f (%.1f cents)", n, got, want, 1200 * std::log2 (got / want));
    }
    {
        Synth s; s.prepare (R); Out o; for (int n : { 45, 57, 60, 64, 67, 71 }) s.noteOn (n, 1);
        auto t = std::chrono::steady_clock::now(); run (s, o, 10, R);
        printf ("CPU έξι φωνές: %.1f%% ενός πυρήνα\n", 10 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count());
        CHECK (rms (o.l) > 0.03 && rms (o.r) > 0.03, "έξι φωνές L %.3f R %.3f", rms (o.l), rms (o.r));
        for (int n : { 45, 57, 60, 64, 67, 71 }) s.noteOff (n);
        Out q; run (s, q, 6, R); CHECK (rms (q.l, 5 * 48000) < 1e-5, "ησυχία μετά το release %.2g", rms (q.l, 5 * 48000));
        t = std::chrono::steady_clock::now(); run (s, q, 10, R); printf ("CPU σε ησυχία: %.2f%%\n", 10 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count());
    }
    auto bright = [&] (float vel) { Synth s; s.prepare (R); Out o; s.noteOn (57, vel); run (s, o, 1, R); double d = 0, e = 0; for (size_t i = 1; i < o.l.size(); ++i) { d += std::pow (o.l[i] - o.l[i - 1], 2); e += o.l[i] * o.l[i]; } return std::sqrt (d / e); };
    CHECK (bright (1) > 1.4 * bright (0.25f), "TOUCH: απαλά %.4f δυνατά %.4f", bright (0.25f), bright (1));
    {   // στερεοφωνία
        Synth s; s.s.stereo = 1; s.prepare (R); Out o; s.noteOn (60, 1); run (s, o, 1, R); CHECK (rms (o.l) > 50 * rms (o.r), "πρώτη νότα αριστερά");
        s.noteOff (60); run (s, o, 3, R); o = {}; s.noteOn (62, 1); run (s, o, 1, R); CHECK (rms (o.r) > 50 * rms (o.l), "δεύτερη νότα δεξιά");
    }
    {   // sequencer: νότα, συγχορδία, παύση, νότα
        Synth s; s.s.release = 0; s.s.attack = 0; s.prepare (R); Out o;
        s.seq.setRec (true);
        s.noteOn (45, 1); run (s, o, .1, R); s.noteOff (45); run (s, o, .1, R);
        s.noteOn (60, 1); s.noteOn (64, 1); s.noteOn (67, 1); run (s, o, .1, R); for (int n : { 60, 64, 67 }) s.noteOff (n);
        s.seq.rest(); s.noteOn (48, 1); s.noteOff (48); s.seq.setRec (false);
        CHECK (s.seq.count == 4 && s.seq.steps[0].n == 1 && s.seq.steps[1].n == 3 && s.seq.steps[2].n == 0 && s.seq.steps[3].note[0] == 48, "REC: 4 βήματα, συγχορδία, παύση");
        run (s, o, 2, R); s.seq.play = true; o = {}; run (s, o, 2, R);      // 1/8 στα 120: 0,25 s ανά βήμα
        CHECK (rms (o.l, 2000, 9000) > .01 && rms (o.l, 12500, 20000) + rms (o.r, 12500, 20000) > .01, "PLAY: βήματα 1 και 2 ακούγονται");
        CHECK (rms (o.l, 28000, 35500) < .002 && rms (o.r, 28000, 35500) < .002, "PLAY: παύση %.4f", rms (o.l, 28000, 35500));
        CHECK (rms (o.l, 50000, 57000) + rms (o.r, 50000, 57000) > .01, "PLAY: ξαναρχίζει");
        s.noteOn (65, 1); CHECK (s.seq.transpose == 5, "πλήκτρο μεταφέρει");
        s.seq.play = false; run (s, o, 1, R); Out q; run (s, q, 1, R); CHECK (rms (q.l) < 1e-3, "σταματά, καμία νότα κολλημένη %.2g", rms (q.l));
        s.seq.setRec (true); CHECK (s.seq.count == 4, "το REC μόνο του δεν σβήνει");
        for (int i = 0; i < 20; ++i) { s.noteOn (50 + i, 1); s.noteOff (50 + i); }
        CHECK (s.seq.count == 16 && ! s.seq.rec, "16 βήματα και κλείνει μόνο του");
        double song = 7.3; s.seq.play = true; o = {}; run (s, o, 3, R, 120, true, &song);
        CHECK (s.seq.position == (int) std::floor (song / .5 - 1e-3) % 16, "ακολουθεί τον host: βήμα %d", s.seq.position);
    }
    for (int mode : { 1, 2 })
    {
        Synth s; s.s.voices = mode; s.s.release = 0; s.prepare (R); Out o; s.noteOn (48, 1); run (s, o, .2, R); s.noteOn (55, 1); run (s, o, .2, R); s.noteOff (55); o = {}; run (s, o, 1.2, R);
        CHECK (std::abs (1200 * std::log2 (pitch (o.l, R, 130.8) / 130.81)) < 25, "mode %d: γυρίζει στην κρατημένη νότα", mode);
        s.noteOff (48); run (s, o, 1, R); o = {}; run (s, o, 1, R); CHECK (rms (o.l) < 1e-4, "mode %d: ησυχία", mode);
    }
    {   // pedal
        Synth s; s.s.release = 0; s.prepare (R); Out o; s.setPedal (true); s.noteOn (60, 1); s.noteOff (60); run (s, o, 1, R); CHECK (rms (o.l, 24000) > .005, "pedal κρατά"); s.setPedal (false); run (s, o, 1, R); o = {}; run (s, o, 1, R); CHECK (rms (o.l) < 1e-4, "pedal αφήνει");
    }
    {   // pitch bend
        Synth s; s.s.voices = 1; s.s.motion = 0; s.s.bend = 1; s.prepare (R); Out o; s.noteOn (57, 1); run (s, o, 1.5, R); const double c = 1200 * std::log2 (pitch (o.l, R, 247) / 220); CHECK (std::abs (c - 200) < 15, "bend +%.0f cents", c);
    }
    {   // κλικ όσο γυρίζει ένα knob: το WIDTH κινείται ανά 16 δείγματα
        Synth s; s.prepare (R); Out o; float peak = 0; for (int i = 0; i < 40; ++i) { s.s.cutoff = (i % 20) / 20.0; s.s.reso = (i % 7) / 7.0; s.s.drive = (i % 3) / 3.0; s.noteOn (30 + i, 1); run (s, o, .1, R); } for (float x : o.l) peak = std::max (peak, std::abs (x)); CHECK (std::isfinite (peak) && peak < 3, "ακραίες ρυθμίσεις, peak %.2f", peak);
    }
    printf ("%d αποτυχίες\n", bad); return bad;
}
