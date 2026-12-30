#pragma once
// Το παράθυρο στο Mac, 1320 x 836 και σε κάθε μέγεθος με τις ίδιες αναλογίες.
#include "Pictures.h"

class Window : public AudioProcessorEditor, public FileDragAndDropTarget, private Timer
{
public:
    static constexpr int W = 1320, H = 836;
    explicit Window (Processor& p) : AudioProcessorEditor (p), pr (p)
    {
        look::typeface() = Font (FontOptions (Typeface::createSystemTypefaceFor (BinaryData::CarlitoBold_ttf, BinaryData::CarlitoBold_ttfSize)));
        setOpaque (true);
        setResizable (true, true);
        getConstrainer()->setFixedAspectRatio ((double) W / H);
        setResizeLimits (W / 2, H / 2, W * 2, H * 2);
        setSize (W * 9 / 10, H * 9 / 10);
        p.scan();
        startTimerHz (30);
    }

    void paint (Graphics& g) override
    {
        using namespace look;
        g.fillAll (bg);
        g.addTransform (AffineTransform::scale ((float) getWidth() / W));
        text (g, 28, 46, 24, "PRISMA SYNTH", ink, -1, 2);
        for (int d : { -1, 1 })
        {
            Path a; const float x = d < 0 ? 508.0f : 812.0f;
            a.startNewSubPath (x, 30); a.lineTo (x + 8.0f * (float) d, 39); a.lineTo (x, 48);
            stroke (g, a, yellow, 3);
        }
        text (g, 660, 49, 30, pr.presetName());
        for (int i = 0; i < 3; ++i) { const float x = 900.0f + 110 * (float) i; const int id = Voices + i; text (g, x, 32, 14, defs[id].name, look::label); text (g, x, 54, 20, shown (id)); }
        pill (g, { 1202, 20, 76, 38 }, "INIT", 16);

        for (int i = 0; i < 3; ++i)
        {
            const float x = 24.0f + (float) i * 432;
            const auto c = look::colourOf (i * 8);
            static const char* names[] = { "WAVES", "MOVEMENT", "FILTER", "FILTER MOVES", "ENVELOPE", "LFO" };
            g.setColour (c); g.fillRect (x, 78.0f, 408.0f, 5.0f);
            text (g, x, 110, 20, names[i * 2], c, -1, 1);
            if (i == 0) { text (g, x + 376, 110, 16, pr.waveName(), pr.waveFile() == File() ? look::label : ink, 1); folder (g, x + 385, 97, c); }
            text (g, x, 496, 17, names[i * 2 + 1], c, -1, 1);
            for (int k = 0; k < 2; ++k)
            {
                Graphics::ScopedSaveState keep (g);
                g.addTransform (AffineTransform::translation (x, k == 0 ? 126.0f : 510.0f));
                picture (g, i * 2 + k, 408, k == 0 ? 256.0f : 108.0f, c);
            }
            values (g, i * 8, x, 414, c);
            values (g, i * 8 + 4, x, 646, c);
        }
        strip (g, 712);
    }

    // ---- ποντίκι: κάθε στήλη (εικόνα, όνομα, τιμή) είναι ένα control
    int hit (Point<float> p) const
    {
        for (int i = 0; i < 24; ++i)
        {
            const float x = 24.0f + (float) (i / 8) * 432 + (float) (i % 4) * 102;
            const bool low = i % 8 >= 4;
            if (Rectangle<float> (x, low ? 502.0f : 118.0f, 102, low ? 188.0f : 340.0f).contains (p)) return i;
        }
        for (int i = 0; i < 3; ++i) if (Rectangle<float> (850.0f + 110 * (float) i, 12, 100, 54).contains (p)) return Voices + i;
        if (Rectangle<float> (20, 735, 110, 66).contains (p)) return Rec;
        if (Rectangle<float> (145, 735, 120, 66).contains (p)) return Play;
        if (pr.value (Rec) > 0.5f && Rectangle<float> (1005, 743, 110, 50).contains (p)) return Rest;
        if (Rectangle<float> (1182, 740, 100, 58).contains (p)) return Rate;
        if (Rectangle<float> (1202, 16, 76, 46).contains (p)) return 100;
        if (Rectangle<float> (484, 16, 40, 48).contains (p)) return 101;
        if (Rectangle<float> (796, 16, 40, 48).contains (p)) return 102;
        if (Rectangle<float> (524, 16, 272, 48).contains (p)) return 103;
        if (Rectangle<float> (402, 90, 36, 28).contains (p)) return 104;
        if (Rectangle<float> (200, 90, 200, 28).contains (p)) return Select;
        return -1;
    }
    Point<float> at (const MouseEvent& e) const { return e.position * ((float) W / (float) getWidth()); }
    void mouseMove (const MouseEvent& e) override
    {
        const int h = hit (at (e));
        setMouseCursor (h < 0 ? MouseCursor::NormalCursor : h >= 100 || defs[h].options != nullptr ? MouseCursor::PointingHandCursor : MouseCursor::UpDownResizeCursor);
    }
    void mouseDown (const MouseEvent& e) override
    {
        held = hit (at (e));
        moved = false;
        if (held < 0) return;
        if (held == 100) pr.loadInit();
        else if (held == 101) pr.stepPreset (-1);
        else if (held == 102) pr.stepPreset (1);
        else if (held == 103) menu();
        else if (held == 104) browse();
        else if (held == Select) { from = pr.waveIndex(); selecting = true; moved = false; return; }
        else if (held == Rec || held == Play || held == Rest) pr.set (held, held == Rest || pr.value (held) < 0.5f ? 1.0f : 0.0f);
        else { start = pr.param[(size_t) held]->getValue(); pr.param[(size_t) held]->beginChangeGesture(); dragging = true; return; }
        held = -1;
    }
    void mouseDrag (const MouseEvent& e) override
    {
        if (selecting)                                       // στο όνομα: σύρε και περνάς ένα ένα τα αρχεία
        {
            const int by = (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) / 14;
            if (by != 0) moved = true;
            if (moved) pr.set (Select, (float) jlimit (0, pr.countWaves(), from + by));
            return;
        }
        if (! dragging) return;
        const float d = (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) * (float) W / (float) getWidth();
        if (std::abs (d) > 3) moved = true;
        if (moved) turn (start + d / (e.mods.isShiftDown() ? 1500.0f : defs[held].options != nullptr ? 160.0f : 300.0f));
    }
    void mouseUp (const MouseEvent&) override
    {
        if (selecting) { selecting = false; if (! moved) pr.stepWave (pr.waveIndex() >= pr.countWaves() ? -pr.countWaves() : 1); held = -1; return; }
        if (! dragging) return;
        if (! moved && defs[held].options != nullptr)       // κλικ: το επόμενο
        {
            const int n = pr.param[(size_t) held]->getNumSteps();
            turn ((float) ((roundToInt (pr.value (held)) + 1) % n) / (float) (n - 1));
        }
        pr.param[(size_t) held]->endChangeGesture();
        dragging = false; held = -1;
    }
    void mouseDoubleClick (const MouseEvent& e) override
    {
        const int h = hit (at (e));
        if (h >= 0 && h < Select && defs[h].options == nullptr) pr.set (h, defs[h].def);
    }
    void mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w) override
    {
        const int h = hit (at (e));
        if (h == Select)
        {
            wheelSum += (w.isReversed ? -w.deltaY : w.deltaY) * 12.0f;
            if (std::abs (wheelSum) >= 1) { pr.stepWave (wheelSum > 0 ? 1 : -1); wheelSum = 0; }
        }
        else if (h >= 0 && h < numParams && defs[h].options == nullptr && ! dragging)
            pr.set (h, jlimit (0.0f, 10.0f, pr.value (h) + (w.isReversed ? -w.deltaY : w.deltaY) * 4.0f));
    }

    bool isInterestedInFileDrag (const StringArray& f) override { return f.size() == 1 && Processor::isSound (File (f[0])); }
    void filesDropped (const StringArray& f, int, int) override { pr.chooseWave (File (f[0])); }

private:
    Processor& pr;
    int held = -1;
    bool dragging = false, moved = false, selecting = false;
    int from = 0;
    float start = 0, wheelSum = 0;
    std::array<float, numParams> last {};
    int lastSteps = -1, lastNow = -2, lastMask = -1;
    String lastName, lastWave;
    std::unique_ptr<FileChooser> chooser;

    void turn (float v)
    {
        auto* p = pr.param[(size_t) held];
        p->setValueNotifyingHost (p->convertTo0to1 (p->convertFrom0to1 (jlimit (0.0f, 1.0f, v))));
    }
    String shown (int id) const { return pr.param[(size_t) id]->getCurrentValueAsText(); }
    float norm (int id) const { return pr.param[(size_t) id]->getValue(); }

    void picture (Graphics& g, int group, float w, float h, Colour c)
    {
        using namespace look;
        const float q = w / 4;
        auto v = [this] (int id) { return norm (id); };
        switch (group)
        {
            case 0: {
                for (int i = 0; i < 3; ++i) wave (g, i, (float) i * q, q, h, v (i), c);
                if (const auto w1 = pr.wavePicture()) waveform (g, 3 * q, q, h, v (WaveMix), w1->peaks, c); else wave (g, 3, 3 * q, q, h, v (WaveMix), c);
                break;
            }
            case 1: octave (g, 0, q, h, v (Octave), c); look::width (g, q, q, h, v (Width), c); motion (g, 2 * q, q, h, v (Motion), c); stereo (g, 3 * q, q, h, v (Stereo), c); break;
            case 2: filter (g, w, h, v (LowCut), v (Cutoff), v (Reso), v (Drive), c); break;
            case 3: for (int i = 0; i < 4; ++i) bars (g, i, (float) i * q, q, h, v (Touch + i), c); break;
            case 4: envelope (g, w, h, v (Attack), v (Decay), v (Sustain), v (Release), c); break;
            default: lfo (g, w, h, v (Delay), v (Speed), roundToInt (v (Shape) * 2), v (Vibrato), c);
        }
    }
    void values (Graphics& g, int first, float x0, float y, Colour c)
    {
        for (int i = 0; i < 4; ++i)
        {
            const int id = first + i;
            const float x = x0 + (float) i * 102, w = 77.5f;
            look::text (g, x + 51, y, 15, defs[id].name, look::label, 0, 0.4f);
            look::text (g, x + 51, y + 23, 21, shown (id));
            g.setColour (look::line); g.fillRoundedRectangle (x + 12, y + 32, w, 4, 2);
            g.setColour (c);
            const bool choice = defs[id].options != nullptr;
            g.fillRoundedRectangle (x + 12 + (choice ? norm (id) * w * 0.7f : 0.0f), y + 32, choice ? w * 0.3f : jmax (4.0f, w * norm (id)), 4, 2);
        }
    }
    void pill (Graphics& g, Rectangle<float> r, const String& t, float size)
    {
        g.setColour (look::line); g.fillRoundedRectangle (r, r.getHeight() / 2);
        look::text (g, r.getCentreX(), r.getCentreY() + size * 0.34f, size, t);
    }
    void strip (Graphics& g, float y)
    {
        using namespace look;
        const float cy = y + 56;
        const bool rec = pr.value (Rec) > 0.5f, play = pr.value (Play) > 0.5f;
        g.setColour (yellow); g.fillRect (24.0f, y, 1272.0f, 5.0f);
        auto button = [&] (float x, bool on, Colour c, const char* t) { g.setColour (on ? c : line); g.fillEllipse (x - 27, cy - 27, 54, 54); text (g, x + 40, cy + 6, 18, t, on ? ink : look::label, -1); };
        button (56, rec, orange, "REC");
        g.setColour (rec ? bg : orange); g.fillEllipse (46, cy - 10, 20, 20);
        button (180, play, yellow, "PLAY");
        playIcon (g, 181, cy, 11, play ? bg : yellow);
        if (rec) pill (g, { 1010, cy - 20, 100, 40 }, "REST", 18);
        text (g, 1232, cy - 6, 14, "RATE", look::label);
        text (g, 1232, cy + 18, 22, shown (Rate));

        // μία κουκκίδα για κάθε βήμα: γεμάτη νότα, άδεια παύση
        const int n = pr.stepsShown, mask = pr.stepMask, now = pr.stepNow;
        const bool next = rec && n < Sequencer::maxSteps;
        const float pitch = 44, r = 10;
        const float x0 = 660 - (float) (n + (next ? 1 : 0) - 1) * pitch / 2;
        const auto c = rec ? orange : yellow;
        for (int i = 0; i < n; ++i)
        {
            const float x = x0 + (float) i * pitch;
            if (play && i == now)
            {
                g.setColour (c.withAlpha (0.25f)); g.fillEllipse (x - r * 1.95f, cy - r * 1.95f, r * 3.9f, r * 3.9f);
                g.setColour (ink); g.fillEllipse (x - r * 1.35f, cy - r * 1.35f, r * 2.7f, r * 2.7f);
            }
            else if (mask & (1 << i)) { g.setColour (c); g.fillEllipse (x - r, cy - r, 2 * r, 2 * r); }
            else { g.setColour (c.withAlpha (0.55f)); g.drawEllipse (x - r + 1.5f, cy - r + 1.5f, 2 * r - 3, 2 * r - 3, 3); }
        }
        if (next) { const float x = x0 + (float) n * pitch, q = r * 1.35f; g.setColour (ink); g.drawEllipse (x - q, cy - q, 2 * q, 2 * q, 3); }
    }

    void menu()
    {
        PopupMenu m;
        const auto name = pr.presetName();
        for (int i = 0; i < numPresets; ++i) m.addItem (i + 1, presets[(size_t) i].name, true, name == presets[(size_t) i].name);
        const auto mine = Processor::userPresets();
        if (! mine.isEmpty()) m.addColumnBreak();
        for (int i = 0; i < mine.size(); ++i) m.addItem (1000 + i, mine[i].getFileNameWithoutExtension(), true, name == mine[i].getFileNameWithoutExtension());
        m.addSeparator();
        m.addItem (900, "Save preset...");
        m.addItem (901, "Load preset...");
        const float k = (float) getWidth() / W;
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (Rectangle<float> (524 * k, 16 * k, 272 * k, 48 * k).toNearestInt())),
            [safe = SafePointer<Window> (this), mine] (int r)
            {
                if (safe == nullptr || r == 0) return;
                if (r >= 1000) safe->pr.loadFile (mine[r - 1000]);
                else if (r >= 900) safe->file (r == 900);
                else safe->pr.loadFactory (r - 1);
            });
    }
    void browse()
    {
        auto at = pr.waveFile() != File() ? pr.waveFile() : Processor::home().getChildFile ("Prisma Synth/Waves");
        if (pr.waveFile() == File()) at.createDirectory();
        chooser = std::make_unique<FileChooser> ("Load wave", at, "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.m4a");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [safe = SafePointer<Window> (this)] (const FileChooser& c)
        {
            if (const auto f = c.getResult(); safe != nullptr && f != File()) safe->pr.chooseWave (f);
        });
    }
    void file (bool save)
    {
        const auto folder = Processor::presetFolder();
        folder.createDirectory();
        chooser = std::make_unique<FileChooser> (save ? "Save preset" : "Load preset", save ? folder.getChildFile (pr.presetName() + ".prisma") : folder, "*.prisma");
        chooser->launchAsync (save ? FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting
                                   : FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
            [safe = SafePointer<Window> (this), save] (const FileChooser& c)
            {
                const auto f = c.getResult();
                if (safe == nullptr || f == File()) return;
                if (save) safe->pr.saveFile (f.withFileExtension ("prisma")); else safe->pr.loadFile (f);
            });
    }
    void timerCallback() override
    {
        bool dirty = false;
        for (int i = 0; i < numParams; ++i) { const float v = norm (i); if (! approximatelyEqual (v, last[(size_t) i])) { last[(size_t) i] = v; dirty = true; } }
        const int a = pr.stepsShown, b = pr.stepNow, c = pr.stepMask;
        const auto n = pr.presetName();
        if (const auto q = pr.waveName(); q != lastWave) { lastWave = q; dirty = true; }
        if (a != lastSteps || b != lastNow || c != lastMask || n != lastName) { lastSteps = a; lastNow = b; lastMask = c; lastName = n; dirty = true; }
        if (dirty) repaint();
    }
};
