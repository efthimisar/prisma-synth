// Φτιάχνει τα κομμάτια του S88 (Art/s88 και Data/s88.json) από τον ίδιο κώδικα που ζωγραφίζει το παράθυρο.
//   ./make_art <φάκελος του repo>
#include "Pictures.h"
#include <BinaryData.h>
using namespace juce;
using namespace prisma;
static void save (const Image& i, const File& f) { f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (i, o); }
int main (int, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    look::typeface() = Font (FontOptions (Typeface::createSystemTypefaceFor (BinaryData::CarlitoBold_ttf, BinaryData::CarlitoBold_ttfSize)));
    const File root (File::getCurrentWorkingDirectory().getChildFile (String::fromUTF8 (argv[1]))), out = root.getChildFile ("Art/s88");
    out.createDirectory();
    for (int id = 0; id < numParams; ++id)
    {
        if (id == Voices || id == Glide || id == Volume) continue;
        Image strip (Image::RGB, 110, 124 * 64, false);
        for (int f = 0; f < 64; ++f)
        {
            Image one (Image::RGB, 110, 124, false);
            { Graphics g (one); g.fillAll (look::bg); { Graphics::ScopedSaveState k (g); g.setOrigin (0, 2); look::single (g, id, 110, 92, (float) f / 63); } look::text (g, 55, 118, 18, defs[id].name, look::label, 0, 0.4f); }
            Graphics g (strip); g.drawImageAt (one, 0, f * 124);
        }
        save (strip, out.getChildFile (String (defs[id].name) + ".png"));
    }
    struct S { const char* title; const char* file; int first; int page; };
    const S s[] = { { "WAVES", "bg_waves.png", Saw, -1 }, { "MOVEMENT", "bg_movement.png", Octave, 0 }, { "FILTER", "bg_filter.png", LowCut, -1 }, { "FILTER MOVES", "bg_moves.png", Touch, 1 },
                    { "ENVELOPE", "bg_envelope.png", Attack, -1 }, { "LFO", "bg_lfo.png", Delay, 2 }, { "SEQUENCER", "bg_sequencer.png", Rec, -1 }, { "WAVE", "bg_wave.png", Select, 3 } };
    for (const auto& x : s)
    {
        Image i (Image::RGB, 480, 237, false);
        Graphics g (i);
        const auto c = look::colourOf (x.first);
        g.fillAll (look::bg);
        if (*x.title) { g.setColour (c); g.fillRect (0, 0, 480, 5); look::text (g, 14, 31, 20, x.title, c, -1, 1); }
        if (x.page >= 0) for (int k = 0; k < 4; ++k) { g.setColour (k == x.page ? c : look::line); g.fillRoundedRectangle (386.0f + 22 * (float) k, 19, 16, 6, 3); }
        save (i, out.getChildFile (x.file));
    }
    String j = "{ \"format\": 1, \"match\": \"name\", \"valueY\": 208, \"noText\": [\"REST\"],\n  \"pages\": [\n";
    for (int p = 0; p < 4; ++p)
    {
        j << "    { \"name\": \"" << s[p * 2].title << "\", \"left\": \"" << s[p * 2].file << "\", \"right\": \"" << s[p * 2 + 1].file << "\", \"params\": [";
        for (int k = 0; k < (p == 3 ? 6 : 8); ++k) j << (k ? ", " : "") << "\"" << defs[p < 3 || k < 4 ? p * 8 + k : k == 4 ? Select : WaveMix].name << "\"";
        j << "] }" << (p < 3 ? ",\n" : "\n");
    }
    root.getChildFile ("Data/s88.json").replaceWithText (j + "  ] }\n");
    return 0;
}
