// Prisma Synth (Prisma Audio): VST3 γύρω από έξι φωνές SH-101 του Lemus.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <BinaryData.h>
#include <atomic>
#include "Synth.h"
#include "Params.h"

using namespace juce;
using namespace prisma;

// βηματική παράμετρος και για τον host: στο S88 κάθε μικρή στροφή είναι ένα αρχείο
struct Steps : AudioParameterInt { using AudioParameterInt::AudioParameterInt; bool isDiscrete() const override { return true; } };

class Processor : public AudioProcessor, private AsyncUpdater, private AudioProcessorParameter::Listener
{
public:
    Processor() : AudioProcessor (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true))
    {
        for (int i = 0; i < numParams; ++i)
        {
            const auto& d = defs[i];
            if (i == Select) param[(size_t) i] = new Steps (ParameterID { d.id, 1 }, d.name, 0, maxWaves, 0,
                    AudioParameterIntAttributes().withStringFromValueFunction ([this] (int v, int) { return waveTitle (v); }));
            else if (d.options != nullptr) param[(size_t) i] = new AudioParameterChoice ({ d.id, 1 }, d.name, StringArray::fromTokens (d.options, "|", ""), (int) d.def);
            else param[(size_t) i] = new AudioParameterFloat (ParameterID { d.id, 1 }, d.name, NormalisableRange<float> (0.0f, 10.0f), d.def,
                    AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1); }));
            addParameter (param[(size_t) i]);
        }
        formats.registerBasicFormats();
        scan();
        param[Select]->addListener (this);
    }
    ~Processor() override { param[Select]->removeListener (this); cancelPendingUpdate(); }

    std::array<RangedAudioParameter*, numParams> param {};
    float value (int i) const { return param[(size_t) i]->convertFrom0to1 (param[(size_t) i]->getValue()); }
    void set (int i, float v)                       // από το message thread
    {
        auto* p = param[(size_t) i];
        const float n = p->convertTo0to1 (v);
        if (approximatelyEqual (n, p->getValue())) return;
        p->beginChangeGesture(); p->setValueNotifyingHost (n); p->endChangeGesture();
    }

    // ---- ήχοι (message thread)
    static File presetFolder()
    {
        return home().getChildFile ("Prisma Synth/Presets");
    }
    static File home()
    {
        if (const auto f = SystemStats::getEnvironmentVariable ("PRISMA_HOME", {}); f.isNotEmpty()) return File (f);      // για τις δοκιμές
        return File::getSpecialLocation (File::userMusicDirectory).getChildFile ("Prisma Audio");
    }

    // ---- waves (message thread). Ο δικός μας φάκελος, κι αν είναι άδειος, αυτός του Wave Drum.
    static bool isSound (const File& f) { return f.hasFileExtension ("wav;aif;aiff;flac;mp3;m4a"); }
    void scan()
    {
        auto list = [] (const File& d) { Array<File> a; for (const auto& f : d.findChildFiles (File::findFiles | File::ignoreHiddenFiles, true)) if (isSound (f)) a.add (f); struct S { static int compareElements (const File& x, const File& y) { return x.getFullPathName().compareNatural (y.getFullPathName()); } } s; a.sort (s); if (a.size() > maxWaves) a.removeRange (maxWaves, a.size()); return a; };
        Array<File> found;
        if (folder != File()) found = list (folder);
        if (found.isEmpty()) found = list (home().getChildFile ("Prisma Synth/Waves"));
        if (found.isEmpty()) found = list (home().getChildFile ("Wave Drum/Waves"));
        if (file.existsAsFile()) found.addIfNotAlreadyThere (file);
        const ScopedLock l (nameLock);
        files = found;
        scanned = Time::getMillisecondCounter();
    }
    String waveTitle (int i) const
    {
        const ScopedLock l (nameLock);
        return i <= 0 || files.isEmpty() ? String ("Noise") : files[jmin (i, files.size()) - 1].getFileNameWithoutExtension();
    }
    String waveName() const { const ScopedLock l (nameLock); return missing.isNotEmpty() ? missing + " ?" : file == File() ? String ("Noise") : file.getFileNameWithoutExtension(); }
    std::shared_ptr<const Wave> wavePicture() const { return wave; }
    File waveFile() const { return file; }
    // f = File(): θόρυβος. Γυρίζει false αν το αρχείο δεν διαβάζεται, και τότε μένει ό,τι υπήρχε.
    bool loadWave (const File& f)
    {
        std::shared_ptr<Wave> w;
        if (f != File())
        {
            std::unique_ptr<AudioFormatReader> r (formats.createReaderFor (f));
            if (r == nullptr || r->lengthInSamples < 2 || r->sampleRate <= 0) return false;
            const int n = (int) jmin (r->lengthInSamples, (int64) (r->sampleRate * 60)), ch = jlimit (1, 2, (int) r->numChannels);
            AudioBuffer<float> b (ch, n);
            if (! r->read (&b, 0, n, 0, true, ch > 1)) return false;
            std::vector<float> x (b.getReadPointer (0), b.getReadPointer (0) + n);
            if (ch > 1) for (int i = 0; i < n; ++i) x[(size_t) i] = 0.5f * (x[(size_t) i] + b.getSample (1, i));
            w = Wave::make (std::move (x), r->sampleRate);
            if (w == nullptr) return false;
        }
        {
            const ScopedLock l (nameLock);
            file = f; missing = {}; lost = {};
        }
        const SpinLock::ScopedLockType lock (waveLock);       // το audio thread κρατά μόνο δείκτη: σβήνουμε ό,τι δεν παίζει πια
        wave = w; wanted = w.get();
        if (w != nullptr) kept.push_back (w);
        kept.erase (std::remove_if (kept.begin(), kept.end(), [this] (const auto& k) { return k.get() != wanted && k.get() != synth.want && k.get() != inUse.load(); }), kept.end());
        return true;
    }
    int waveIndex() const { const ScopedLock l (nameLock); return file == File() ? 0 : files.indexOf (file) + 1; }
    void chooseWave (const File& f)                           // από το παράθυρο: και ο φάκελός του γίνεται ο φάκελος του SELECT
    {
        if (! loadWave (f)) return;
        folder = f.getParentDirectory(); scan();
        set (Select, (float) waveIndex());
        hear();
    }
    void stepWave (int by) { set (Select, (float) jlimit (0, countWaves(), waveIndex() + by)); }
    int countWaves() const { const ScopedLock l (nameLock); return files.size(); }
    void hear() { if (file != File() && value (WaveMix) < 0.05f) set (WaveMix, 5); }     // αλλιώς γυρίζεις και δεν ακούς τίποτα
    void restoreWave (const String& path)
    {
        const File f = File::isAbsolutePath (path) ? File (path) : File();
        if (! loadWave (f)) { loadWave ({}); const ScopedLock l (nameLock); missing = f.getFileNameWithoutExtension(); lost = path; }
        else if (f != File()) { bool here; { const ScopedLock l (nameLock); here = files.contains (f); } if (! here) { folder = f.getParentDirectory(); scan(); } }
        const float v = param[Select]->convertTo0to1 ((float) waveIndex());
        if (! approximatelyEqual (v, param[Select]->getValue())) param[Select]->setValueNotifyingHost (v);
    }
    void selected()
    {
        if (Time::getMillisecondCounter() - scanned > 5000) scan();
        const int n = countWaves(), asked = roundToInt (value (Select)), i = jmin (asked, n);
        if (asked > n) set (Select, (float) n);       // μετά το τελευταίο αρχείο δεν υπάρχει κενή διαδρομή
        if (i == waveIndex()) return;
        File f; { const ScopedLock l (nameLock); if (i > 0) f = files[i - 1]; }
        if (loadWave (f)) hear(); else { const ScopedLock l (nameLock); file = f; missing = f.getFileNameWithoutExtension(); }
    }
    String presetName() const { const ScopedLock l (nameLock); return name; }
    void setPresetName (const String& n) { const ScopedLock l (nameLock); name = n; }
    static bool inPreset (int i) { return i < numSound || i == Voices || i == Glide; }
    void loadInit()
    {
        for (int i = 0; i < numParams; ++i) if (inPreset (i)) set (i, i == Saw ? 8.0f : i == Cutoff ? 7.0f : i == Sustain ? 10.0f : i == Octave || i == Speed ? defs[i].def : i == Release ? 2.0f : 0.0f);
        restoreWave ({});
        setPresetName ("Init");
    }
    void loadFactory (int n)
    {
        const auto& p = presets[(size_t) n];
        for (int i = 0; i < numSound; ++i) set (i, p.v[i]);
        set (Voices, p.voices); set (Glide, p.glide);
        restoreWave ({});
        setPresetName (p.name);
    }
    bool loadFile (const File& f)
    {
        const auto xml = parseXML (f);
        if (xml == nullptr || ! xml->hasTagName ("PRISMA_PRESET")) return false;
        for (int i = 0; i < numParams; ++i) if (inPreset (i)) set (i, (float) xml->getDoubleAttribute (defs[i].id, defs[i].def));
        restoreWave (xml->getStringAttribute ("wave_file"));
        setPresetName (f.getFileNameWithoutExtension());
        return true;
    }
    bool saveFile (const File& f)
    {
        XmlElement xml ("PRISMA_PRESET");
        for (int i = 0; i < numParams; ++i) if (inPreset (i)) xml.setAttribute (defs[i].id, (double) value (i));
        xml.setAttribute ("wave_file", waveFile() == File() ? String() : waveFile().getFullPathName());
        if (! f.getParentDirectory().createDirectory() || ! xml.writeTo (f)) return false;
        setPresetName (f.getFileNameWithoutExtension());
        return true;
    }
    static Array<File> userPresets() { auto a = presetFolder().findChildFiles (File::findFiles, false, "*.prisma"); a.sort(); return a; }
    void stepPreset (int by)
    {
        const auto mine = userPresets();
        const int total = numPresets + mine.size();
        const auto n = presetName();
        int at = by > 0 ? -1 : total;
        for (int i = 0; i < total; ++i) if ((i < numPresets ? String (presets[(size_t) i].name) : mine[i - numPresets].getFileNameWithoutExtension()) == n) at = i;
        at = (at + by + total) % total;
        if (at < numPresets) loadFactory (at); else loadFile (mine[at - numPresets]);
    }

    // ---- ήχος
    void prepareToPlay (double rate, int) override
    {
        hostRate = rate;
        jump = true;
        settings (Synth::chunk);
        synth.prepare (rate);
        setLatencySamples (synth.latency());
        gain = -1;
    }
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override { return l.getMainOutputChannelSet() == AudioChannelSet::stereo(); }
    void reset() override { synth.allOff(); }

    void processBlock (AudioBuffer<float>& audio, MidiBuffer& midi) override
    {
        ScopedNoDenormals noDenormals;
        const int total = audio.getNumSamples();
        if (audio.getNumChannels() < 2) { audio.clear(); return; }
        auto* l = audio.getWritePointer (0);
        auto* r = audio.getWritePointer (1);
        double bpm = 120, ppq = 0;
        bool playing = false;
        if (auto* head = getPlayHead())
            if (const auto pos = head->getPosition())
            {
                if (const auto t = pos->getBpm(); t && *t > 0) bpm = *t;
                if (const auto p = pos->getPpqPosition()) { ppq = *p; playing = pos->getIsPlaying(); }
            }
        const double beat = bpm / 60.0 / hostRate;
        { const SpinLock::ScopedTryLockType lock (waveLock); if (lock.isLocked()) synth.want = wanted; }
        buttons();
        auto it = midi.begin();
        int at = 0;
        while (at < total)
        {
            settings (jmin (Synth::chunk, total - at));       // πριν από τις νότες, για να τις βρει η νέα ρύθμιση
            while (it != midi.end() && (*it).samplePosition <= at) { handle (*it); ++it; }
            int end = jmin (total, at + Synth::chunk);
            if (it != midi.end()) end = jlimit (at + 1, end, (*it).samplePosition);
            synth.render (l + at, r + at, end - at, playing, ppq + at * beat, beat);
            at = end;
        }
        while (it != midi.end()) { handle (*it); ++it; }

        const float v = value (Volume) / 10.0f, want = v * v * 2.04f;        // 7 = 0 dB
        const float k = 1.0f - std::exp (-1.0f / (0.005f * (float) hostRate));
        if (gain < 0) gain = want;
        for (int n = 0; n < total; ++n)
        {
            gain += (want - gain) * k;
            l[n] = limit (l[n] * gain);
            r[n] = limit (r[n] * gain);
        }
        inUse = synth.playing();
        report();
    }

    AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const String getName() const override { return "Prisma Synth"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const String getProgramName (int) override { return {}; }
    void changeProgramName (int, const String&) override {}

    // ---- project
    void getStateInformation (MemoryBlock& out) override
    {
        XmlElement xml ("PRISMA");
        for (int i = 0; i < numParams; ++i) if (i != Rec && i != Rest && i != Play && i != Select) xml.setAttribute (defs[i].id, (double) value (i));
        xml.setAttribute ("preset", presetName());
        { const ScopedLock l (nameLock); xml.setAttribute ("wave_file", file == File() ? lost : file.getFullPathName()); }
        String s;                                   // βήματα με κενό ανάμεσα: νότα:δύναμη+νότα:δύναμη ή - για παύση
        {
            const SpinLock::ScopedLockType lock (sequence);
            for (int i = 0; i < savedCount; ++i)
            {
                const auto& st = saved[(size_t) i];
                if (st.n == 0) s << "-";
                for (int k = 0; k < st.n; ++k) s << (k ? "+" : "") << st.note[(size_t) k] << ":" << roundToInt (st.vel[(size_t) k] * 127);
                s << " ";
            }
        }
        xml.setAttribute ("sequence", s.trim());
        copyXmlToBinary (xml, out);
    }
    void setStateInformation (const void* data, int size) override
    {
        const auto xml = getXmlFromBinary (data, size);
        if (xml == nullptr || ! xml->hasTagName ("PRISMA")) return;
        for (int i = 0; i < numParams; ++i)
            if (i != Rec && i != Rest && i != Play && i != Select && xml->hasAttribute (defs[i].id))
                param[(size_t) i]->setValueNotifyingHost (param[(size_t) i]->convertTo0to1 ((float) xml->getDoubleAttribute (defs[i].id)));
        setPresetName (xml->getStringAttribute ("preset", "Init"));
        restoreWave (xml->getStringAttribute ("wave_file"));
        const SpinLock::ScopedLockType lock (sequence);
        savedCount = 0;
        for (const auto& t : StringArray::fromTokens (xml->getStringAttribute ("sequence"), " ", ""))
        {
            if (t.isEmpty() || savedCount >= Sequencer::maxSteps) continue;
            Sequencer::Step st;
            if (t != "-")
                for (const auto& q : StringArray::fromTokens (t, "+", ""))
                    if (st.n < Sequencer::maxNotes)
                    {
                        st.note[(size_t) st.n] = jlimit (0, 127, q.upToFirstOccurrenceOf (":", false, false).getIntValue());
                        st.vel[(size_t) st.n++] = (float) jlimit (1, 127, q.fromFirstOccurrenceOf (":", false, false).getIntValue()) / 127.0f;
                    }
            saved[(size_t) savedCount++] = st;
        }
        sequenceLoaded = true;
        show (saved, savedCount);
    }

    void flush() { handleUpdateNowIfNeeded(); }     // για τις δοκιμές

    // για την οθόνη
    std::atomic<int> stepsShown { 0 }, stepMask { 0 }, stepNow { -1 };

private:
    Synth synth;
    double hostRate = 44100;
    bool jump = true;
    float gain = -1, bendTo = 0, wheelTo = 0;
    std::array<float, numParams> smooth {};
    CriticalSection nameLock;
    AudioFormatManager formats;
    Array<File> files;
    File file, folder;                              // file: το wave που παίζει, File() = θόρυβος
    String missing, lost;                           // lost: η διαδρομή ενός αρχείου που δεν βρέθηκε, για να μη χαθεί από το project
    uint32 scanned = 0;
    std::shared_ptr<const Wave> wave;
    std::vector<std::shared_ptr<const Wave>> kept;
    SpinLock waveLock;
    const Wave* wanted = nullptr;
    std::atomic<const Wave*> inUse { nullptr };
    String name { presets[0].name };
    SpinLock sequence;
    std::array<Sequencer::Step, Sequencer::maxSteps> saved {};
    int savedCount = 0, savedVersion = 0;
    bool sequenceLoaded = false;
    bool recSeen = false, playSeen = false, restSeen = false;
    std::atomic<int> tell { 0 };                    // τι να γυρίσει σε Off στον host: 1 REC, 2 PLAY, 4 REST

    void handleAsyncUpdate() override
    {
        selected();
        const int t = tell.exchange (0);
        if (t & 1) set (Rec, 0);
        if (t & 2) set (Play, 0);
        if (t & 4) set (Rest, 0);
    }
    void parameterValueChanged (int, float) override { triggerAsyncUpdate(); }
    void parameterGestureChanged (int, bool) override {}
    void off (int what) { tell.fetch_or (what); triggerAsyncUpdate(); }

    void settings (int n)
    {
        const float k = jump ? 1.0f : 1.0f - std::exp (-(float) n / (0.008f * (float) hostRate));
        jump = false;
        for (int i = 0; i < numParams; ++i)
        {
            const float v = value (i);
            smooth[(size_t) i] += (v - smooth[(size_t) i]) * (defs[i].options != nullptr || i == Select ? 1.0f : k);
            if (std::abs (v - smooth[(size_t) i]) < 1.0e-3f) smooth[(size_t) i] = v;
        }
        auto v = [this] (int i) { return (double) smooth[(size_t) i] / 10.0; };
        auto o = [this] (int i) { return roundToInt (smooth[(size_t) i]); };
        auto& s = synth.s;
        s.saw = v (Saw); s.pulse = v (Pulse); s.sub = v (Sub); s.wave = v (WaveMix);
        s.octave = o (Octave) - 1; s.width = v (Width); s.motion = v (Motion); s.stereo = v (Stereo);
        s.lowCut = v (LowCut); s.cutoff = v (Cutoff); s.reso = v (Reso); s.drive = v (Drive);
        s.touch = v (Touch); s.env = v (FEnv); s.lfo = v (FLfo); s.keys = v (Keys);
        s.attack = v (Attack); s.decay = v (Decay); s.sustain = v (Sustain); s.release = v (Release);
        s.lfoDelay = v (Delay); s.lfoSpeed = v (Speed); s.lfoShape = o (Shape); s.vibrato = v (Vibrato);
        s.voices = o (Voices); s.glide = v (Glide);
        synth.stepBeats = 2.0 / (double) (1 << o (Rate));
        const double kw = 1.0 - std::exp (-n / (0.004 * hostRate));
        s.bend += (bendTo - s.bend) * kw; s.wheel += (wheelTo - s.wheel) * kw;
        if (std::abs (bendTo - s.bend) < 1.0e-4) s.bend = bendTo;
        if (std::abs (wheelTo - s.wheel) < 1.0e-4) s.wheel = wheelTo;
    }
    void buttons()
    {
        auto& q = synth.seq;
        {
            const SpinLock::ScopedTryLockType lock (sequence);
            if (lock.isLocked() && sequenceLoaded) { sequenceLoaded = false; q.setRec (false); q.steps = saved; q.count = savedCount; savedVersion = q.version; if (recSeen) off (1); }
        }
        const bool rec = value (Rec) > 0.5f, play = value (Play) > 0.5f, rest = value (Rest) > 0.5f;
        if (rec != recSeen) { recSeen = rec; q.setRec (rec); if (rec && q.play) { q.play = false; if (play) off (2); } }
        if (play != playSeen) { playSeen = play; q.play = play; if (play && q.rec) { q.setRec (false); if (rec) off (1); } }
        if (rest != restSeen) { restSeen = rest; if (rest) { q.rest(); off (4); } }
    }
    void report()
    {
        auto& q = synth.seq;
        if (recSeen && ! q.rec && value (Rec) > 0.5f) off (1);
        if (q.version != savedVersion)
        {
            const SpinLock::ScopedTryLockType lock (sequence);
            if (lock.isLocked() && ! sequenceLoaded) { saved = q.steps; savedCount = q.count; savedVersion = q.version; show (saved, savedCount); }
        }
        stepNow = q.play ? q.position : -1;
    }
    void show (const std::array<Sequencer::Step, Sequencer::maxSteps>& s, int count)
    {
        int mask = 0;
        for (int i = 0; i < count; ++i) if (s[(size_t) i].n > 0) mask |= 1 << i;
        stepMask = mask; stepsShown = count;
    }
    void handle (const MidiMessageMetadata& m)
    {
        if (m.numBytes > 3 || m.numBytes < 2) return;
        const int status = m.data[0] & 0xF0;
        const uint8 a = m.data[1], b = m.numBytes == 3 ? m.data[2] : (uint8) 0;
        if (status == 0x90 && b > 0) synth.noteOn (a, (float) b / 127.0f);
        else if (status == 0x80 || status == 0x90) synth.noteOff (a);
        else if (status == 0xB0 && a == 1) wheelTo = (float) b / 127.0f;
        else if (status == 0xB0 && a == 64) synth.setPedal (b >= 64);
        else if (status == 0xB0 && (a == 120 || a == 123)) synth.allOff();
        else if (status == 0xE0) { const int x = ((b << 7) | a) - 8192; bendTo = (float) x / (x < 0 ? 8192.0f : 8191.0f); }
    }
    static float limit (float x)                    // πάνω από -1 dBFS στρογγυλεύει αντί να κόβεται
    {
        constexpr float knee = 0.891f;
        const float a = std::abs (x);
        if (! std::isfinite (a)) return 0.0f;
        return a > knee ? std::copysign (knee + (1.0f - knee) * std::tanh ((a - knee) / (1.0f - knee)), x) : x;
    }
};

#include "Window.h"

AudioProcessorEditor* Processor::createEditor() { return new Window (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor(); }
