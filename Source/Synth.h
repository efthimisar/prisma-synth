#pragma once
// Prisma Synth: έξι φωνές SH-101 (Lemus), απλωμένες στο στερεοφωνικό πεδίο, και sequencer 16 βημάτων. Χωρίς JUCE.
#include "onex1/engine.h"
#include "Wave.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace prisma
{
constexpr double kPi = 3.14159265358979323846;

struct Settings            // όλα 0..1, εκτός από όσα γράφουν κάτι άλλο
{
    double saw = 0.75, pulse = 0.55, sub = 0.35, wave = 0;
    double width = 0.6, motion = 0.3, stereo = 0.75;
    int octave = 0;                                        // -1, 0, +1
    double lowCut = 0, cutoff = 0.58, reso = 0.3, drive = 0;
    double touch = 0.65, env = 0.5, lfo = 0, keys = 0.5;
    double attack = 0.08, decay = 0.5, sustain = 0.55, release = 0.4;
    double lfoDelay = 0, lfoSpeed = 0.5, vibrato = 0;
    int lfoShape = 0;                                      // τρίγωνο, τετράγωνο, τυχαίο
    double glide = 0;
    int voices = 0;                                        // Poly, Mono, Unison
    double bend = 0, wheel = 0;                            // -1..1, 0..1
};

// Sequencer: παίζεις τις νότες μία μία, κι όσα πλήκτρα κρατάς μαζί γίνονται ένα βήμα.
struct Sequencer
{
    static constexpr int maxSteps = 16, maxNotes = 6;
    struct Step { int n = 0; std::array<int, maxNotes> note {}; std::array<float, maxNotes> vel {}; };   // n = 0: παύση
    std::array<Step, maxSteps> steps {};
    int count = 0, version = 0;
    bool rec = false, play = false;
    int position = -1, transpose = 0;

    void setRec (bool on) { if (on != rec) { rec = on; fresh = on; down = 0; } }
    void key (int note, float vel)
    {
        if (down++ == 0) { if (! begin()) return; }
        if (count == 0) return;
        auto& s = steps[(size_t) count - 1];
        if (s.n < maxNotes) { s.note[(size_t) s.n] = note; s.vel[(size_t) s.n] = vel; ++s.n; ++version; }
    }
    // το 16ο βήμα κλείνει το REC αφού σηκωθούν τα πλήκτρα, για να χωρέσει ολόκληρη η συγχορδία
    void keyUp() { if (down > 0 && --down == 0 && count >= maxSteps && ! fresh) rec = false; }
    void rest() { if (rec && begin()) { ++version; if (count >= maxSteps) rec = false; } }

private:
    bool fresh = false;            // το πρώτο βήμα μετά το REC σβήνει τα παλιά
    int down = 0;
    bool begin()
    {
        if (fresh) { count = 0; fresh = false; }
        if (count >= maxSteps) return false;
        steps[(size_t) count++] = {};
        return true;
    }
};

class Synth
{
public:
    static constexpr int numVoices = 6, chunk = 16;
    Settings s;
    Sequencer seq;
    double stepBeats = 0.5;
    const Wave* want = nullptr;                // το wave που ζητήθηκε, nullptr = θόρυβος
    const Wave* playing() const { return now; }

    void prepare (double newRate)
    {
        rate = newRate;
        for (int i = 0; i < numVoices; ++i)
        {
            auto& v = voice[(size_t) i];
            v.e.balanced = true;
            v.e.prepare (rate, chunk);
            v.phase = i / (double) numVoices;
            v.note = v.key = -1; v.gate = v.held = false; v.age = 0; v.since = 0; v.vel = 1;
            v.e.advanceLfo ((int) (rate * 0.037 * i));
        }
        keys.clear(); keys.reserve (128);
        pedal = false;
        for (auto& f : low) f = {};
        panReady = false;
        lastPlay = false; lastVoices = s.voices;
        stepIndex = none;
        soundingStep.n = 0;
    }
    int latency() const { return (int) std::lround (voice[0].e.latencySamples()); }

    void noteOn (int note, float vel)
    {
        if (seq.rec) seq.key (note, vel);
        else if (seq.play && ! held) { seq.transpose = note - 60; return; }
        keyDown (note, vel);
    }
    void noteOff (int note)
    {
        if (seq.rec) seq.keyUp();
        keyUp (note);
    }
    void setPedal (bool on)
    {
        pedal = on;
        if (! on) for (auto& v : voice) if (v.held) { v.held = false; if (v.gate) stop (v); }
        if (! on) monoRelease();
    }
    void allOff()
    {
        keys.clear(); pedal = false; soundingStep.n = 0;
        for (auto& v : voice) { v.e.allNotesOff(); v.gate = v.held = false; }
    }

    // song: θέση σε τέταρτα στην αρχή του block, beat: τέταρτα ανά δείγμα. hostPlays: η θέση είναι του host.
    // n <= chunk
    void render (float* l, float* r, int n, bool hostPlays, double song, double beat)
    {
        modeCheck();
        sequence (n, hostPlays, song, beat);

        const double kp = 1.0 - std::exp (-n / (0.02 * rate));
        std::array<float, chunk> b, w;
        // άλλο wave: το παλιό σβήνει σε 4 ms και το νέο αρχίζει από την αρχή του, και στις νότες που κρατάς
        const double fadeFrom = fade, rise = 1.0 / (0.002 * rate);
        if (want != now) fade = std::max (0.0, fade - n / (0.004 * rate)); else fade = 1;
        const double fadeTo = fade;
        std::fill (l, l + n, 0.0f);
        std::fill (r, r + n, 0.0f);
        for (int i = 0; i < numVoices; ++i)
        {
            auto& v = voice[(size_t) i];
            v.since += n / rate;
            v.phase += n / rate * (0.42 + 0.055 * i);
            v.phase -= std::floor (v.phase);
            const bool idle = ! v.gate && v.e.asleep();
            const double pan = place (i), kk = panReady ? kp : 1.0;
            v.pan += (pan - v.pan) * kk;
            if (idle) continue;
            v.e.setControls (controls (i, v));
            v.e.setWheels (s.bend, s.wheel);
            if (now != nullptr)
            {
                const double hz = v.e.pitchHz();
                now->read (w.data(), n, v.pos, (hz > 5 ? hz : Wave::root) / Wave::root * now->step / rate);
                for (int k = 0; k < n; ++k) { v.waveIn = std::min (1.0, v.waveIn + rise); w[(size_t) k] *= (float) (v.waveIn * (fadeFrom + (fadeTo - fadeFrom) * (k + 1) / n)); }
                v.e.wave = w.data();
            }
            else v.e.wave = nullptr;
            v.e.render (b.data(), n, nullptr, 0);
            const double a = (v.pan + 1) * kPi / 4;
            const float gl = (float) (std::cos (a) * 1.41421356), gr = (float) (std::sin (a) * 1.41421356);
            for (int k = 0; k < n; ++k) { l[k] += b[(size_t) k] * gl; r[k] += b[(size_t) k] * gr; }
        }
        if (want != now && fade <= 0) { now = want; fade = 1; for (auto& v : voice) { v.pos = 0; v.waveIn = 0; } }
        panReady = true;
        const float level = (float) (s.voices == 0 ? 0.75 : s.voices == 1 ? 1.5 : 0.28);     // mono: μία φωνή, unison: έξι στην ίδια νότα
        // LOW CUT: 12 dB ανά οκτάβα, 20 Hz έως 2 kHz
        const double g = std::tan (kPi * std::min (0.45, 20.0 * std::pow (100.0, s.lowCut) / rate));
        lowMix += ((s.lowCut > 0.002 ? 1.0 : 0.0) - lowMix) * kp;
        for (int k = 0; k < n; ++k)
        {
            l[k] = low[0].run (l[k] * level, g, lowMix);
            r[k] = low[1].run (r[k] * level, g, lowMix);
        }
    }

    // για την οθόνη
    bool sounding (int i) const { return voice[(size_t) i].gate; }

private:
    static constexpr long long none = std::numeric_limits<long long>::min();
    struct Voice
    {
        onex1::Engine e;
        int note = -1, key = -1;       // τι παίζει η μηχανή, ποιο πλήκτρο το ζήτησε
        bool gate = false, held = false;
        float vel = 1;
        unsigned long long age = 0;
        double since = 0, phase = 0, pan = 0, pos = 0, waveIn = 1;
    };
    struct Low
    {
        double a = 0, b = 0;
        float run (float x, double g, double mix)
        {
            constexpr double k = 1.41421356;
            const double h = (x - (k + g) * a - b) / (1 + g * (k + g)), v1 = g * h + a, v2 = g * v1 + b;
            a = g * h + v1; b = g * v1 + v2;
            return (float) (x + (h - x) * mix);
        }
    };
    struct Key { int note; float vel; };

    std::array<Voice, numVoices> voice;
    std::vector<Key> keys;             // Mono/Unison: τα πατημένα, με τη σειρά
    std::array<Low, 2> low;
    double rate = 44100, lowMix = 0, freeBeat = 0, fade = 1;
    const Wave* now = nullptr;
    unsigned long long clock = 0;
    int next = 0, lastVoices = 0;
    bool pedal = false, panReady = false, lastPlay = false, monoLatched = false;
    long long stepIndex = none;
    Sequencer::Step soundingStep;

    double place (int i) const
    {
        static constexpr double where[numVoices] = { -1, 1, -0.58, 0.58, -0.26, 0.26 };
        return s.voices == 1 ? 0.0 : where[i] * s.stereo;
    }
    sh101::Controls controls (int i, const Voice& v) const
    {
        static constexpr double drift[numVoices] = { 0, 0.012, -0.010, 0.006, -0.014, 0.009 };
        static constexpr double wide[numVoices] = { -0.034, 0.034, -0.021, 0.021, -0.008, 0.008 };
        const double soft = s.touch * (1 - v.vel);
        const double fade = s.lfoDelay <= 0.001 ? 1.0 : std::clamp ((v.since - 2.0 * s.lfoDelay * s.lfoDelay) / (0.1 + s.lfoDelay), 0.0, 1.0);
        sh101::Controls c;
        c.lfoRate = std::clamp (s.lfoSpeed + (s.lfoShape == 0 ? 0.008 * i : 0.0), 0.0, 1.0);
        c.lfoWave = s.lfoShape == 1 ? sh101::LfoWave::Square : s.lfoShape == 2 ? sh101::LfoWave::Random : sh101::LfoWave::Triangle;
        c.vcoMod = s.vibrato * s.vibrato * 0.35 * fade;
        c.pwmSource = sh101::PwmSource::Manual;
        const double tri = 4 * std::abs (v.phase - 0.5) - 1;
        c.pulseWidth = std::clamp (s.width + 0.45 * s.motion * tri, 0.0, 0.97);
        c.pulseLevel = s.pulse; c.sawLevel = s.saw; c.subLevel = s.sub; c.noiseLevel = s.wave;
        c.subMode = sh101::SubMode::Oct1Square;
        c.vcfFreq = std::max (0.0, s.cutoff - 0.3 * soft);
        c.vcfRes = s.reso;
        c.vcfEnv = s.env * (1 - 0.6 * soft);
        c.vcfMod = s.lfo * fade;
        c.vcfKybd = s.keys;
        c.attack = s.attack; c.decay = s.decay; c.sustain = s.sustain; c.release = s.release;
        c.volume = 0.7;
        c.tune = 0.5 + (s.voices == 0 ? drift[i] : s.voices == 2 ? wide[i] : 0.0);
        c.portamento = s.glide;
        c.portaMode = s.glide > 0.002 ? sh101::PortaMode::On : sh101::PortaMode::Off;
        c.bendVco = 0.125;                                  // ±2 ημιτόνια
        c.lfoModDepth = 0.35;
        c.mods.drive = 1 + 5 * s.drive;
        return c;
    }

    void start (Voice& v, int key, float vel)
    {
        const int n = std::clamp (key + 12 * s.octave, 21, 108);
        if (v.gate) v.e.noteOff (v.note);
        if (! (v.gate && s.voices != 0)) { v.since = 0; v.pos = 0; v.waveIn = 0; }
        v.key = key; v.note = n; v.vel = vel; v.gate = true; v.held = false; v.age = ++clock;
        v.e.noteOn (n);
    }
    void stop (Voice& v)
    {
        v.e.noteOff (v.note);
        v.gate = false; v.age = ++clock;
    }
    void modeCheck() { if (s.voices != lastVoices) { allOff(); lastVoices = s.voices; } }
    void keyDown (int note, float vel)
    {
        modeCheck();
        if (s.voices != 0)
        {
            keys.erase (std::remove_if (keys.begin(), keys.end(), [&] (const Key& k) { return k.note == note; }), keys.end());
            keys.push_back ({ note, vel });
            monoLatched = false;
            solo (note, vel);
            return;
        }
        Voice* v = nullptr;
        for (auto& x : voice) if (x.gate && x.key == note) v = &x;                      // το ίδιο πλήκτρο ξανά
        for (int k = 0; v == nullptr && k < numVoices; ++k)
        {
            const int i = (next + k) % numVoices;
            if (! voice[(size_t) i].gate) { v = &voice[(size_t) i]; next = (i + 1) % numVoices; }
        }
        if (v == nullptr)                                                               // όλες παίζουν: η πιο παλιά
        {
            v = &voice[0];
            for (auto& x : voice) if (x.age < v->age) v = &x;
        }
        start (*v, note, vel);
    }
    void keyUp (int note)
    {
        if (s.voices != 0)
        {
            const bool top = ! keys.empty() && keys.back().note == note;
            keys.erase (std::remove_if (keys.begin(), keys.end(), [&] (const Key& k) { return k.note == note; }), keys.end());
            if (pedal && keys.empty()) { monoLatched = true; return; }
            if (keys.empty()) { for (auto& v : voice) if (v.gate) stop (v); }
            else if (top) solo (keys.back().note, keys.back().vel);
            return;
        }
        for (auto& v : voice)
            if (v.gate && v.key == note) { if (pedal) v.held = true; else stop (v); }
    }
    void solo (int note, float vel)
    {
        for (int i = 0; i < (s.voices == 1 ? 1 : numVoices); ++i)
        {
            auto& v = voice[(size_t) i];
            const int n = std::clamp (note + 12 * s.octave, 21, 108), old = v.gate ? v.note : -1;
            if (old < 0) { v.since = 0; v.pos = 0; v.waveIn = 0; }
            v.key = note; v.vel = vel; v.gate = true; v.note = n;
            v.e.noteOn (n);                                                             // πρώτα η νέα: δεμένες νότες
            if (old >= 0 && old != n) v.e.noteOff (old);
        }
    }
    void monoRelease()
    {
        if (monoLatched && keys.empty()) for (auto& v : voice) if (v.gate) stop (v);
        monoLatched = false;
    }

    void silence()
    {
        for (int i = 0; i < soundingStep.n; ++i) keyUpPlain (soundingStep.note[(size_t) i]);
        soundingStep.n = 0;
    }
    void keyUpPlain (int note) { const bool p = pedal; pedal = false; keyUp (note); pedal = p; }
    void sequence (int n, bool hostPlays, double song, double beat)
    {
        if (seq.play != lastPlay)
        {
            lastPlay = seq.play;
            silence();
            if (seq.play) { allOff(); freeBeat = 0; stepIndex = hostPlays ? (long long) std::floor (song / stepBeats) : none; hostWas = hostPlays; seq.transpose = 0; }
            seq.position = -1;
            held = false;
        }
        if (! seq.play) return;
        if (hostPlays != hostWas)
        {
            // Stop στον host: σιωπή. Play: συνεχίζει στη φάση του τραγουδιού, και στη μέση ενός βήματος περιμένει το επόμενο.
            // Το δικό του ρολόι τρέχει μόνο αν το PLAY πατήθηκε με σταματημένο host.
            hostWas = hostPlays; held = ! hostPlays;
            silence();
            const double p = song / stepBeats;
            stepIndex = hostPlays && p - std::floor (p + 1e-9) > 0.2 ? (long long) std::floor (p) : none;
            seq.position = -1;
        }
        if (held || seq.count == 0) return;
        const double at = hostPlays ? song : freeBeat;
        const double pos = at / stepBeats;
        const long long idx = (long long) std::floor (pos + 1e-9);
        if (soundingStep.n > 0 && (idx != stepIndex || pos - (double) idx > 0.8)) silence();
        if (idx != stepIndex)
        {
            stepIndex = idx;
            seq.position = (int) (((idx % seq.count) + seq.count) % seq.count);
            const auto& st = seq.steps[(size_t) seq.position];
            for (int i = 0; i < st.n; ++i)
            {
                const int note = std::clamp (st.note[(size_t) i] + seq.transpose, 0, 127);
                keyDown (note, st.vel[(size_t) i]);
                soundingStep.note[(size_t) soundingStep.n++] = note;
            }
        }
        freeBeat += n * beat;
    }
    bool hostWas = false, held = false;   // held: ο host σταμάτησε, το PLAY μένει αναμμένο και περιμένει
};
} // namespace prisma
