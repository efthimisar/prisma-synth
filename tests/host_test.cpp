// Δοκιμές ολόκληρου του plugin χωρίς DAW:  ./prisma_test <φάκελος εξόδου>
#include <juce_audio_formats/juce_audio_formats.h>
#include "../Source/Plugin.cpp"
#include <cstdio>
#include <complex>
#include <set>

static int failures = 0;
#define CHECK(c, ...) do { const bool ok_ = (c); if (! ok_) ++failures; printf ("%s ", ok_ ? "PASS" : "FAIL"); printf (__VA_ARGS__); printf ("\n"); } while (0)

struct Head : juce::AudioPlayHead
{
    double ppq = 0, bpm = 120; bool playing = false;
    Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setBpm (bpm); i.setPpqPosition (ppq); i.setIsPlaying (playing); return i; }
};
struct Rig
{
    std::unique_ptr<Processor> p { new Processor() };
    double rate; int block;
    Rig (double r = 48000, int b = 256) : rate (r), block (b) { p->setRateAndBufferSizeDetails (r, b); p->prepareToPlay (r, b); }
    std::vector<float> run (double seconds, std::vector<std::pair<int, MidiMessage>> ev = {}, bool randomBlocks = false, std::vector<float>* right = nullptr, std::function<void (int)> each = {})
    {
        const int total = (int) (seconds * rate);
        std::vector<float> out; Random rnd (7);
        for (int at = 0; at < total;)
        {
            const int n = jmin (total - at, randomBlocks ? rnd.nextInt (block) + 1 : block);
            AudioBuffer<float> a (2, n); a.clear(); MidiBuffer m;
            for (auto& e : ev) if (e.first >= at && e.first < at + n) m.addEvent (e.second, e.first - at);
            if (each) each (at);
            p->processBlock (a, m);
            p->flush();
            out.insert (out.end(), a.getReadPointer (0), a.getReadPointer (0) + n);
            if (right) right->insert (right->end(), a.getReadPointer (1), a.getReadPointer (1) + n);
            at += n;
        }
        return out;
    }
    void set (int k, float v) { p->set (k, v); p->flush(); }
    float get (int k) { return p->value (k); }
};
static std::pair<int, MidiMessage> on (int n, int at = 0) { return { at, MidiMessage::noteOn (1, n, (uint8) 100) }; }
static std::pair<int, MidiMessage> off (int n, int at) { return { at, MidiMessage::noteOff (1, n) }; }
static float peak (const std::vector<float>& x, size_t from = 0, size_t to = 0) { float m = 0; if (! to) to = x.size(); for (size_t i = from; i < to; ++i) m = jmax (m, std::abs (x[i])); return m; }
static bool finite (const std::vector<float>& x) { for (float v : x) if (! std::isfinite (v)) return false; return true; }
static double db (double v) { return 20 * std::log10 (v + 1e-12); }

// συχνότητα από τα ανοδικά περάσματα
static double pitchOf (const std::vector<float>& x, double rate, size_t from)
{
    double first = -1, last = 0; int n = 0; bool armed = false; const float h = peak (x, from) * 0.3f;
    for (size_t i = from + 1; i < x.size(); ++i)
    {
        if (x[i] < -h) armed = true;
        if (armed && x[i - 1] <= 0 && x[i] > 0) { const double t = (double) i - 1 + x[i - 1] / (x[i - 1] - x[i]); if (first < 0) first = t; else ++n; last = t; armed = false; }
    }
    return n > 0 ? rate * n / (last - first) : 0;
}
// φάσμα με παράθυρο Blackman-Harris
static std::vector<double> spectrum (const std::vector<float>& x, size_t from, int order)
{
    const int n = 1 << order; std::vector<std::complex<double>> a ((size_t) n);
    for (int i = 0; i < n; ++i) { const double t = MathConstants<double>::twoPi * i / (n - 1); a[(size_t) i] = x[from + (size_t) i] * (0.35875 - 0.48829 * std::cos (t) + 0.14128 * std::cos (2 * t) - 0.01168 * std::cos (3 * t)); }
    for (int i = 1, j = 0; i < n; ++i) { int bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap (a[(size_t) i], a[(size_t) j]); }
    for (int len = 2; len <= n; len <<= 1)
        for (int i = 0; i < n; i += len)
            for (int k = 0; k < len / 2; ++k)
            {
                const auto w = std::polar (1.0, -MathConstants<double>::twoPi * k / len);
                const auto u = a[(size_t) (i + k)], v = a[(size_t) (i + k + len / 2)] * w;
                a[(size_t) (i + k)] = u + v; a[(size_t) (i + k + len / 2)] = u - v;
            }
    std::vector<double> m ((size_t) n / 2);
    for (int i = 0; i < n / 2; ++i) m[(size_t) i] = std::norm (a[(size_t) i]);
    return m;
}
// ενέργεια εκτός αρμονικών προς συνολική (dB) και η δυνατότερη ξένη κορυφή προς τη θεμελιώδη
static std::pair<double, double> alias (const std::vector<float>& x, double rate, double f0)
{
    const int order = 16, n = 1 << order; const auto s = spectrum (x, x.size() - (size_t) n, order);
    double total = 0, bad = 0, worst = 0, fund = 0;
    for (int i = (int) (30 * n / rate); i < (int) (jmin (20000.0, rate * 0.45) * n / rate); ++i)
    {
        const double f = i * rate / n, h = std::round (f / f0);
        total += s[(size_t) i];
        if (h >= 1 && std::abs (f - h * f0) < 8 * rate / n) { if (h == 1) fund = jmax (fund, s[(size_t) i]); }
        else { bad += s[(size_t) i]; worst = jmax (worst, s[(size_t) i]); }
    }
    return { 10 * std::log10 (bad / total + 1e-20), 10 * std::log10 (worst / fund + 1e-20) };
}
static void wav (const File& f, const std::vector<float>& l, const std::vector<float>& r, double rate)
{
    f.deleteFile(); AudioBuffer<float> b (2, (int) l.size());
    b.copyFrom (0, 0, l.data(), (int) l.size()); b.copyFrom (1, 0, r.data(), (int) r.size());
    WavAudioFormat fmt;
    std::unique_ptr<AudioFormatWriter> w (fmt.createWriterFor (new FileOutputStream (f), rate, 2, 24, {}, 0));
    w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}


using Ev = std::vector<std::pair<int, MidiMessage>>;
static double semis (double f, double ref) { return 12 * std::log2 (f / ref); }
// καθαρός ήχος για μέτρηση ύψους: μόνο πριονωτό, ανοιχτό φίλτρο, μία φωνή
static void clean (Rig& r) { r.p->loadInit(); r.set (Voices, 1); r.set (Cutoff, 10); r.set (Saw, 10); }
static double pitchIn (const std::vector<float>& x, double rate, double a, double b)
{
    std::vector<float> s (x.begin() + (int) (a * rate), x.begin() + (int) (b * rate));
    return peak (s) < 0.02f ? 0.0 : pitchOf (s, rate, 0);
}
// «εικόνα» του ήχου: ενέργεια ανά συχνότητα σε διαδοχικά κομμάτια
static std::vector<double> picture_ (const std::vector<float>& x)
{
    std::vector<double> v;
    for (size_t at = 0; at + 4096 <= x.size(); at += 4096)
    {
        std::vector<float> s (x.begin() + (long) at, x.begin() + (long) at + 4096);
        for (double m : spectrum (s, 0, 12)) v.push_back (std::sqrt (m));
    }
    return v;
}
static double distance (const std::vector<double>& a, const std::vector<double>& b)
{
    double d = 0, s = 1e-9;
    for (size_t i = 0; i < a.size(); ++i) { d += std::abs (a[i] - b[i]); s += a[i] + b[i]; }
    return d / s;
}


int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    const File outDir (File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? String::fromUTF8 (argv[1]) : String ("/tmp/prisma-test")));
    const String part = argc > 2 ? argv[2] : "";       // κομμάτι δοκιμών, για να τρέχουν παράλληλα· τίποτα = όλα
    auto wants = [&] (const char* s) { return part.isEmpty() || part == s; };
    outDir.createDirectory();

    if (wants ("rates"))
        for (double rate : { 44100.0, 48000.0, 96000.0 })
            for (int block : { 1, 32, 63, 512, 4096 })
            {
                Rig r (rate, block); clean (r); r.set (Release, 0);
                auto x = r.run (2.0, { on (69, 100), off (69, (int) (0.8 * rate)) }, block > 32);
                const double f = pitchIn (x, rate, 0.2, 0.7), cents = 1200 * std::log2 (f / 440.0);
                CHECK (finite (x) && std::abs (cents) < 8 && peak (x) > 0.05 && peak (x, x.size() - (size_t) (0.05 * rate)) < 0.001, "%.0f Hz block %4d: %+.2f cents, peak %.1f dB", rate, block, cents, db (peak (x)));
            }
    if (wants ("alias"))
        for (double rate : { 44100.0, 48000.0 })
            for (int note : { 60, 84, 96 })
            {
                Rig r (rate); clean (r);
                auto x = r.run (2.5, { on (note) });
                const double f0 = pitchIn (x, rate, 0.9, 2.4);
                const auto a = alias (x, rate, f0);
                CHECK (a.second < -45, "aliasing %.0f Hz νότα %d: σύνολο %.1f dB, χειρότερο %.1f dB", rate, note, a.first, a.second);
            }
    if (wants ("presets"))
    {
        double lo = 100, hi = -100;
        for (int i = 0; i < numPresets; ++i)
        {
            Rig r; r.p->loadFactory (i);
            std::vector<float> right;
            const bool solo = presets[i].voices > 0;
            Ev ev; for (int n : solo ? std::vector<int> { 48 } : std::vector<int> { 48, 60, 64, 67 }) { ev.push_back (on (n, 100)); ev.push_back (off (n, 96000)); }
            auto x = r.run (3, ev, false, &right);
            double best = 0;                                        // η δυνατότερη στιγμή των 200 ms
            for (size_t at = 0; at + 9600 <= x.size(); at += 2400) { double e = 0; for (size_t k = at; k < at + 9600; ++k) e += x[k] * x[k] + right[k] * right[k]; best = jmax (best, std::sqrt (e / 19200)); }
            r.run (12);
            const float tail = peak (r.run (0.3));
            const float top = jmax (peak (x), peak (right));
            lo = jmin (lo, db (best)); hi = jmax (hi, db (best));
            CHECK (finite (x) && finite (right) && top < 0.95f && tail < 0.0005f && best > 0.02 && peak (x) > 0.02f && peak (right) > 0.02f, "%-14s %6.1f dB, κορυφή %.2f, ουρά %.5f", presets[i].name, db (best), top, tail);
            wav (outDir.getChildFile (String (i + 1).paddedLeft ('0', 2) + " " + presets[i].name + ".wav"), x, right, 48000);
        }
        CHECK (hi - lo < 13, "στάθμες presets: από %.1f έως %.1f dB", lo, hi);
    }
    if (wants ("knobs"))
        for (int id = 0; id < numParams; ++id)
        {
            if (id == Rec || id == Rest || id == Play || id == Rate || id == Select) continue;
            const int steps = defs[id].options != nullptr ? 2 : 5;
            std::vector<double> before; String far; double least = 1;
            for (int k = 0; k <= steps; ++k)
            {
                Rig r;
                if (id == Speed || id == Delay) { r.set (FLfo, 6); r.set (Speed, 6); }
                if (id == Shape) r.set (FLfo, 6);
                if (id == Width || id == Motion) { r.set (Saw, 0); r.set (Sub, 0); r.set (Motion, 0); }
                if (id == Keys) r.set (FEnv, 0);
                r.p->param[(size_t) id]->setValueNotifyingHost ((float) k / (float) steps);
                r.run (0.05);
                auto vel = [] (int n, int at) { return std::pair<int, MidiMessage> { at, MidiMessage::noteOn (1, n, (uint8) 50) }; };
                std::vector<float> right;
                auto x = r.run (id == Delay ? 4.0 : 1.6, { vel (36, 0), vel (72, 200), off (36, id == Delay ? 190000 : 40000), off (72, id == Delay ? 190000 : 40000) }, false, &right);
                x.insert (x.end(), right.begin(), right.end());
                const auto now = picture_ (x);
                if (k > 0) { const double d = distance (before, now); least = jmin (least, d); far << String (d, 3) << " "; }
                before = now;
            }
            CHECK (least > 0.006, "%-9s αλλάζει σε όλη τη διαδρομή: %s", defs[id].name, far.toRawUTF8());
        }
    if (wants ("play"))
    {
        {   Rig r; clean (r);
            auto w = [&] (int v) { return std::pair<int, MidiMessage> { 0, MidiMessage::pitchWheel (1, v) }; };
            auto x = r.run (1, { on (57) }); const double f0 = pitchIn (x, 48000, 0.5, 1);
            x = r.run (1, { w (16383) }); const double up = semis (pitchIn (x, 48000, 0.5, 1), f0);
            x = r.run (1, { w (0) }); const double dn = semis (pitchIn (x, 48000, 0.5, 1), f0);
            CHECK (std::abs (up - 2) < 0.12 && std::abs (dn + 2) < 0.12, "pitch bend %+.2f / %+.2f ημιτόνια", up, dn);
            r.run (0.3, { w (8192) });
            double lo = 1e9, hi = 0; x = r.run (2, { { 0, MidiMessage::controllerEvent (1, 1, 127) } });
            for (double t = 0.3; t < 1.9; t += 0.02) { const double f = pitchIn (x, 48000, t, t + 0.04); lo = jmin (lo, f); hi = jmax (hi, f); }
            CHECK (semis (hi, lo) > 0.4 && semis (hi, lo) < 4, "mod wheel: vibrato %.2f ημιτόνια", semis (hi, lo));
        }
        {   // όλες οι φωνές, κλέψιμο, κανένα κόλλημα
            Rig r; r.set (Release, 0); Ev e; for (int i = 0; i < 40; ++i) { e.push_back (on (36 + i, i * 1000)); e.push_back (off (36 + i, 45000 + i * 100)); }
            r.run (1.2, e); r.run (1); CHECK (peak (r.run (0.3)) < 1e-4, "40 νότες πάνω από 6 φωνές: καμία δεν κολλάει");
            for (int m = 0; m < 3; ++m) { r.run (0.1, { on (60) }); r.set (Voices, (float) ((m + 1) % 3)); r.run (0.1, { off (60, 100) }); r.run (1); CHECK (peak (r.run (0.3)) < 1e-4, "αλλαγή VOICES με πατημένο πλήκτρο"); }
        }
        {   // sequencer από τα κουμπιά
            Rig r; r.set (Rec, 1); r.run (0.05);
            r.run (0.2, { on (45), off (45, 5000) }); r.run (0.2, { on (60), on (64), on (67), off (60, 5000), off (64, 5000), off (67, 5000) });
            r.set (Rest, 1); r.run (0.05); CHECK (r.get (Rest) < 0.5f, "το REST γυρίζει μόνο του");
            r.set (Rest, 1); r.run (0.05); r.run (0.2, { on (48), off (48, 5000) });
            CHECK (r.p->stepsShown == 5 && r.p->stepMask == 0b10011, "βήματα: %d, μάσκα %d", r.p->stepsShown.load(), r.p->stepMask.load());
            MemoryBlock state; r.p->getStateInformation (state);
            r.set (Play, 1); r.run (0.05); CHECK (r.get (Rec) < 0.5f && r.get (Play) > 0.5f, "το PLAY κλείνει το REC");
            std::set<int> seen; r.run (1.6, {}, false, nullptr, [&] (int) { seen.insert (r.p->stepNow); }); CHECK (seen.size() == 5, "παίζει και τα 5 βήματα");
            r.set (Rec, 1); r.run (0.05); CHECK (r.get (Play) < 0.5f, "το REC κλείνει το PLAY");
            r.set (Rec, 0); r.run (0.05); CHECK (r.p->stepsShown == 5, "REC χωρίς νότα δεν σβήνει τίποτα");
            r.set (Rec, 1); r.run (0.05); for (int i = 0; i < 16; ++i) r.run (0.02, { on (50 + i), off (50 + i, 500) });
            r.run (0.05); CHECK (r.get (Rec) < 0.5f && r.p->stepsShown == 16, "στα 16 βήματα το REC κλείνει");
            Rig q; q.p->setStateInformation (state.getData(), (int) state.getSize()); CHECK (q.p->stepsShown == 5 && q.p->stepMask == 0b10011, "η σειρά σώζεται στο project");
            q.run (0.05); q.set (Play, 1); CHECK (peak (q.run (0.5)) > 0.02f, "και παίζει μετά το άνοιγμα");
            // μαζί με τον host: 1/8, ο ήχος αρχίζει πάνω στο βήμα
            Head h; h.playing = true; h.ppq = 3.9; Rig s; s.p->setPlayHead (&h); s.p->setStateInformation (state.getData(), (int) state.getSize()); s.set (Play, 1); s.set (Attack, 0);
            std::set<int> at; for (int i = 0; i < 400; ++i) { s.run (256.0 / 48000 + 1e-9); h.ppq += 256 * 2.0 / 48000; at.insert (s.p->stepNow); }
            CHECK (at.count (0) && at.count (4), "ακολουθεί το ρολόι του host");
            // Stop και Play του host. Η θέση συνεχίζει να προχωρά και στο Stop, όπως στο Flow.
            auto go = [&] (double sec, Ev ev = {}) { std::vector<float> out; for (int i = 0; i < (int) (sec * 48000 / 256); ++i) { std::vector<float> right; auto x = s.run (256.0 / 48000 + 1e-9, i == 0 ? ev : Ev {}, false, &right); for (size_t k = 0; k < x.size(); ++k) out.push_back (std::abs (x[k]) + std::abs (right[k])); h.ppq += 256 * 2.0 / 48000; } return out; };
            s.set (Release, 0); go (0.3);
            h.playing = false; go (0.5); CHECK (peak (go (2)) < 1e-4 && s.get (Play) > 0.5f && s.p->stepNow == -1, "Stop του host: σιωπή, το PLAY μένει αναμμένο");
            CHECK (peak (go (0.4, { on (72) })) > 0.02f, "στο Stop τα πλήκτρα παίζουν κανονικά"); go (0.5, { off (72, 0) }); CHECK (peak (go (0.3)) < 1e-4, "και σταματούν");
            h.playing = true; go (0.3); bool phase = true; for (int i = 0; i < 500; ++i) { const double before = h.ppq; go (0.0054); const double p = before / 0.5; if (p - std::floor (p) < 0.9 && p - std::floor (p) > 0.1) phase = phase && s.p->stepNow == (int) std::floor (p) % 5; }
            CHECK (phase, "Play του host: συνεχίζει στη σωστή φάση");
            h.playing = false; go (0.3); s.set (Play, 0); go (0.1); s.set (Play, 1); CHECK (peak (go (1)) > 0.02f && s.p->stepNow >= 0, "PLAY με σταματημένο host: δικό του ρολόι");
            h.playing = true; go (0.5); h.playing = false; go (0.5); CHECK (peak (go (1)) < 1e-4, "και μετά ακολουθεί ξανά το Stop");
            h.playing = true; s.set (Rec, 1); go (0.1); go (0.1, { on (50), off (50, 100) }); h.playing = false; go (0.1); go (0.1, { on (52), off (52, 100) }); CHECK (s.get (Rec) > 0.5f && s.p->stepsShown == 2, "το REC δεν διακόπτεται από το Stop");
            s.p->setPlayHead (nullptr);
        }
        {   // project
            Rig a; Random rnd (3); for (int i = 0; i < numParams; ++i) if (i != Rec && i != Rest && i != Play && i != Select) a.p->param[(size_t) i]->setValueNotifyingHost (rnd.nextFloat());
            a.p->setPresetName ("Something"); MemoryBlock m; a.p->getStateInformation (m); Rig b; b.p->setStateInformation (m.getData(), (int) m.getSize());
            bool same = b.p->presetName() == "Something"; for (int i = 0; i < numParams; ++i) if (i != Rec && i != Rest && i != Play) same = same && std::abs (a.get (i) - b.get (i)) < 0.001f;
            CHECK (same, "αποθήκευση και άνοιγμα project");
            b.p->setStateInformation ("rubbish", 7); CHECK (true, "χαλασμένο project δεν το ρίχνει");
        }
        {   // δικά τους presets
            const auto f = Processor::presetFolder().getChildFile ("Mine.prisma"); Rig a; a.p->loadFactory (13); a.set (Cutoff, 1.23f); CHECK (a.p->saveFile (f), "Save preset");
            Rig b; b.p->setPresetName ("Sea"); b.p->stepPreset (1); CHECK (b.p->presetName() == "Mine" && std::abs (b.get (Cutoff) - 1.23f) < 0.01f && b.get (Voices) == 1, "το βελάκι φτάνει στα δικά μας presets");
            b.p->stepPreset (1); CHECK (b.p->presetName() == "Warm Keys", "και γυρίζει στην αρχή"); b.p->stepPreset (-1); CHECK (b.p->presetName() == "Mine", "και πίσω"); f.deleteFile();
        }
    }
    if (wants ("wave"))
    {
        const auto dir = Processor::home().getChildFile ("Prisma Synth/Waves"); dir.deleteRecursively(); dir.createDirectory();
        auto make = [&] (const char* name, double sec, double rate, std::function<double (double)> f)
        {
            std::vector<float> x; for (int i = 0; i < (int) (sec * rate); ++i) x.push_back ((float) f (i / rate));
            wav (dir.getChildFile (name), x, x, rate);
        };
        make ("1 sine.wav", 1.3, 44100, [] (double t) { return 0.3 * std::sin (t * MathConstants<double>::twoPi * 261.6256); });
        make ("2 cycle.wav", 600.5 / 48000, 48000, [] (double t) { return 0.5 * std::sin (t * MathConstants<double>::twoPi * 80); });
        make ("3 hit.wav", 0.6, 48000, [] (double t) { return std::exp (-t * 14) * std::sin (t * 3000); });
        make ("10 saw.wav", 2, 48000, [] (double t) { double v = 0; for (int k = 1; k < 76; ++k) v += std::sin (t * k * MathConstants<double>::twoPi * 261.6256) / k; return 0.2 * v; });
        dir.getChildFile ("4 broken.wav").replaceWithText ("nothing");
        auto only = [] (Rig& r) { clean (r); r.set (Saw, 0); r.set (WaveMix, 10); r.p->scan(); };
        for (int i : { 1, 2, 5 }) for (int note : { 48, 60, 84 })
        {
            Rig r; only (r); r.set (Select, (float) i); auto x = r.run (3, { on (note) });
            const double want = MidiMessage::getMidiNoteInHertz (note), got = pitchIn (x, 48000, 2, 2.9);
            CHECK (got > 0 && std::abs (1200 * std::log2 (got / want)) < 10, "%s νότα %d: %.1f Hz αντί %.1f, στάθμη %.1f dB", r.p->waveName().toRawUTF8(), note, got, want, db (peak (x, 96000)));
        }
        for (int cyc = 0; cyc < 2; ++cyc) for (int note : { 72, 88, 96 })
        {   // μακρύ αρχείο χωρίς να φτάσει στο loop, και ένας κύκλος
            const auto f = Processor::home().getChildFile ("alias.wav"); const double len = cyc ? 600 / 48000.0 : 30, base = cyc ? 80 : 261.6256;
            std::vector<float> y; const int H = (int) (21000 / base); std::vector<double> c ((size_t) H + 1), q ((size_t) H + 1);
            for (int i = 0; i < (int) (len * 48000 + 0.5); ++i) { double v = 0, t = std::fmod (i / 48000.0 * base, 1.0) * MathConstants<double>::twoPi, c1 = std::cos (t), s1 = std::sin (t), ck = 1, sk = 0; for (int k = 1; k <= H; ++k) { const double z = ck * c1 - sk * s1; sk = sk * c1 + ck * s1; ck = z; v += sk / k; } y.push_back ((float) (0.3 * v)); }
            wav (f, y, y, 48000); Rig r; only (r); r.p->loadWave (f); auto x = r.run (2.5, { on (note) }); const auto a = alias (x, 48000, pitchIn (x, 48000, 0.9, 2.4)); CHECK (a.second < -40, "aliasing wave (%s) νότα %d: χειρότερο %.1f dB", cyc ? "κύκλος" : "αρχείο", note, a.second); f.deleteFile();
        }
        {   Rig r; only (r); r.set (Select, 3); auto x = r.run (2, { on (60) }); CHECK (peak (x, 0, 24000) > 0.05f && peak (x, 80000) < 0.002f, "ό,τι σβήνει παίζει μία φορά"); }
        {   Rig r; only (r); r.set (WaveMix, 0); r.set (Select, 1); CHECK (std::abs (r.get (WaveMix) - 5) < 0.01f && r.p->param[Select]->getCurrentValueAsText() == "1 sine", "το SELECT ακούγεται αμέσως, με το όνομα: %s", r.p->param[Select]->getCurrentValueAsText().toRawUTF8());
            r.set (Select, 400); CHECK (roundToInt (r.get (Select)) == 5 && r.p->waveName() == "10 saw", "μετά το τελευταίο μένει στο τελευταίο: %s", r.p->waveName().toRawUTF8());
            r.set (Select, 4); CHECK (r.p->waveName() == "4 broken ?", "χαλασμένο αρχείο: %s", r.p->waveName().toRawUTF8()); r.set (Select, 0); CHECK (r.p->waveName() == "Noise", "στο 0 ο θόρυβος"); }
        {   // αλλαγή με κρατημένη νότα: χωρίς κλικ
            Rig r; only (r); r.set (Select, 1); std::vector<float> x = r.run (0.5, { on (60) }); const float top = peak (x);
            for (int i = 0; i < 40; ++i) { r.set (Select, i % 2 ? 1.0f : 2.0f); auto y = r.run (0.05); x.insert (x.end(), y.begin(), y.end()); }
            float jump = 0; for (size_t i = 12001; i < x.size(); ++i) jump = jmax (jump, std::abs (x[i] - x[i - 1])); CHECK (finite (x) && jump < top * 0.25f, "αλλαγή wave όσο κρατάς νότα: μεγαλύτερο άλμα %.3f, κορυφή %.3f", jump, top);
        }
        {   Rig a; only (a); a.set (Select, 5); MemoryBlock m; a.p->getStateInformation (m); Rig b; b.p->setStateInformation (m.getData(), (int) m.getSize());
            CHECK (b.p->waveName() == "10 saw" && roundToInt (b.get (Select)) == 5, "το wave σώζεται στο project"); const auto f = Processor::presetFolder().getChildFile ("W.prisma"); a.p->saveFile (f); Rig c; c.p->loadFile (f); CHECK (c.p->waveName() == "10 saw", "και στο preset"); f.deleteFile();
            c.p->loadFactory (2); CHECK (c.p->waveName() == "Noise", "έτοιμος ήχος: πάλι θόρυβος");
            const auto s = dir.getChildFile ("10 saw.wav"), t = dir.getChildFile ("gone"); s.moveFileTo (t); Rig d; d.p->setStateInformation (m.getData(), (int) m.getSize()); CHECK (d.p->waveName() == "10 saw ?", "αρχείο που λείπει: %s", d.p->waveName().toRawUTF8());
            MemoryBlock again; d.p->getStateInformation (again); t.moveFileTo (s); Rig e; e.p->setStateInformation (again.getData(), (int) again.getSize()); CHECK (e.p->waveName() == "10 saw", "και δεν χάνεται από το project"); }
    }
    if (wants ("window"))
    {
        Rig r; r.set (Volume, 7);
        std::unique_ptr<AudioProcessorEditor> e (r.p->createEditor()); e->setSize (1320, 836);
        auto shot = [&] (const char* name) { MessageManager::getInstance()->runDispatchLoopUntil (80); const auto i = e->createComponentSnapshot (e->getLocalBounds(), true, 1.0f); const auto f = outDir.getChildFile (name); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (i, o); };
        r.set (Rec, 1); r.run (0.05); for (int n : { 45, 52, 57, -1, 45, 55, 59, -1 }) { if (n < 0) { r.set (Rest, 1); r.run (0.05); } else r.run (0.05, { on (n), off (n, 1000) }); }
        r.p->scan(); if (r.p->countWaves() > 2) { r.set (Select, 3); r.set (WaveMix, 6); } shot ("Mac REC.png"); r.set (Rec, 0); r.set (Play, 1); r.run (0.6); shot ("Mac PLAY.png");
        r.p->loadFactory (21); r.p->set (Octave, 2); shot ("Mac άλλος ήχος.png"); e->setSize (660, 418); shot ("Mac μικρό.png");
        auto& w = dynamic_cast<Window&> (*e); e->setSize (1320, 836);
        CHECK (w.hit ({ 60, 200 }) == Saw && w.hit ({ 480, 200 }) == LowCut && w.hit ({ 1250, 600 }) == Vibrato && w.hit ({ 56, 768 }) == Rec, "το ποντίκι βρίσκει τα controls");
        e.reset(); CHECK (true, "το παράθυρο κλείνει");
    }
    printf ("\nΑΠΟΤΥΧΙΕΣ: %d\n", failures);
    return failures > 0;
}
