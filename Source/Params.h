#pragma once
// Τα controls του Prisma Synth και οι ήχοι του. Μία λίστα για μηχανή, παράθυρο και S88.
#include <cstddef>
namespace prisma
{
enum Id { Saw, Pulse, Sub, WaveMix, Octave, Width, Motion, Stereo, LowCut, Cutoff, Reso, Drive, Touch, FEnv, FLfo, Keys,
          Attack, Decay, Sustain, Release, Delay, Speed, Shape, Vibrato, Rec, Rest, Rate, Play, Voices, Glide, Volume, Select, numParams };
constexpr int numSound = 24;                          // όσα αλλάζει ένα preset, μαζί με VOICES και GLIDE

struct Def { const char* id; const char* name; float def; const char* options; };   // options: με | ανάμεσα, αλλιώς 0..10
constexpr Def defs[numParams] = {
    { "saw", "SAW", 7.5f, nullptr }, { "pulse", "PULSE", 5.5f, nullptr }, { "sub", "SUB", 3.5f, nullptr }, { "wave", "WAVE", 0, nullptr },
    { "octave", "OCTAVE", 1, "-1|0|+1" }, { "width", "WIDTH", 4, nullptr }, { "motion", "MOTION", 5, nullptr }, { "stereo", "STEREO", 7.5f, nullptr },
    { "low_cut", "LOW CUT", 0, nullptr }, { "cutoff", "CUTOFF", 5.2f, nullptr }, { "reso", "RESO", 3, nullptr }, { "drive", "DRIVE", 0, nullptr },
    { "touch", "TOUCH", 6.5f, nullptr }, { "filter_env", "ENVELOPE", 3.5f, nullptr }, { "filter_lfo", "LFO", 0, nullptr }, { "keys", "KEYS", 5, nullptr },
    { "attack", "ATTACK", 0.8f, nullptr }, { "decay", "DECAY", 5, nullptr }, { "sustain", "SUSTAIN", 5.5f, nullptr }, { "release", "RELEASE", 4, nullptr },
    { "lfo_delay", "DELAY", 0, nullptr }, { "lfo_speed", "SPEED", 5, nullptr }, { "lfo_shape", "SHAPE", 0, "Triangle|Square|Random" }, { "vibrato", "VIBRATO", 0, nullptr },
    { "rec", "REC", 0, "Off|On" }, { "rest", "REST", 0, "Off|Add" }, { "rate", "RATE", 2, "1/2|1/4|1/8|1/16|1/32" }, { "play", "PLAY", 0, "Off|On" },
    { "voices", "VOICES", 0, "Poly|Mono|Unison" }, { "glide", "GLIDE", 0, nullptr }, { "volume", "VOLUME", 7, nullptr }, { "select", "SELECT", 0, nullptr } };   // SELECT: 0 = θόρυβος, μετά τα αρχεία του φακέλου
constexpr int maxWaves = 511;

struct Preset { const char* name; float v[numSound]; float voices, glide; };
//                        SAW  PUL  SUB  WAV  OCT WID  MOT  STE   LC  CUT  RES  DRV  TCH  ENV  LFO  KEY   A    D    S    R   DEL  SPD SHP VIB
constexpr Preset presets[] = {
    { "Warm Keys",      { 7.5f,5.5f,3.5f,0,   1, 4,   5,   7.5f, 0,   5.2f,3,   0,   6.5f,3.5f,0,   5,   0.8f,5,   5.5f,4,   0,   5,   0, 0 }, 0, 0 },
    { "Wide Pad",       { 9,   5,   2.5f,0,   1, 4,   6.5f,10,   0.5f,5,   1.5f,0,   3,   1.5f,0,   5,   6.2f,7,   8,   6.8f,3,   4,   0, 1.2f }, 0, 0 },
    { "Deep Bass",      { 7,   3,   9,   0,   1, 5,   2,   0,    0,   3,   3.5f,1.7f,5,   5,   0,   4,   0,   3.8f,2.5f,1.5f,0,   5,   0, 0 }, 1, 0 },
    { "Pluck",          { 8,   4,   1.5f,0,   1, 5,   3,   9,    0,   3.4f,4.5f,0,   7,   6,   0,   5,   0,   3.6f,0,   3.6f,0,   5,   0, 0 }, 0, 0 },
    { "Soft Brass",     { 10,  0,   1,   0,   1, 5,   0,   7,    0,   3.2f,1,   0,   8,   6.2f,0,   5,   3.3f,6,   6.5f,3.5f,5,   5.8f,0, 1.5f }, 0, 0 },
    { "Glass Keys",     { 4,   10,  0,   0,   2, 7,   2.5f,8,    2,   4.4f,3.5f,0,   7,   4.5f,0,   7,   0,   5.5f,2,   5,   0,   5,   0, 0 }, 0, 0 },
    { "Hollow Keys",    { 0,   8,   3,   0,   1, 1,   1.5f,6,    0,   4.6f,2.5f,0,   6.5f,3,   0,   6,   0,   5.5f,3.5f,4,   0,   5,   0, 0 }, 0, 0 },
    { "Soft Organ",     { 0,   6,   7,   0,   1, 2,   2,   6,    0,   5,   1,   0,   3,   0,   0,   7,   0.5f,5,   10,  1.5f,2,   6,   0, 1.4f }, 0, 0 },
    { "Night Strings",  { 10,  4,   0,   0,   1, 4,   7,   10,   2.5f,5.6f,1,   0,   4,   1,   0,   6,   5,   6,   8.5f,5.8f,4,   5.4f,0, 1.4f }, 0, 0 },
    { "Slow Dawn",      { 7,   6,   3,   0.8f,1, 5,   6,   10,   0,   3.2f,3,   0,   3,   4.2f,1.2f,5,   7.4f,7.5f,7,   7.6f,0,   2,   0, 0 }, 0, 0 },
    { "Air Pad",        { 5,   5,   0,   3,   2, 3,   6,   10,   4,   5.4f,2.5f,0,   3,   1,   1.5f,5,   6.6f,7,   8,   7.4f,0,   2.4f,0, 0 }, 0, 0 },
    { "Drifting",       { 6,   8,   2,   0,   1, 6,   9,   10,   0,   4.4f,4,   0,   4,   1.5f,2.6f,5,   5.4f,7,   8,   7,   0,   1.4f,0, 0 }, 0, 0 },
    { "Round Bass",     { 3,   2,   10,  0,   1, 3,   0,   0,    0,   3.2f,1.5f,0,   5,   2.5f,0,   4,   0.3f,4.5f,5,   1.8f,0,   5,   0, 0 }, 1, 0 },
    { "Acid Line",      { 10,  0,   0,   0,   1, 5,   0,   0,    0,   2.6f,8,   3,   6,   6,   0,   4,   0,   3.4f,0.5f,1,   0,   5,   0, 0 }, 1, 2.2f },
    { "Rubber Bass",    { 0,   9,   6,   0,   1, 6,   3,   0,    0,   2.8f,5.5f,1,   6,   5.5f,0,   4,   0,   3.2f,1.5f,1.6f,0,   5,   0, 0 }, 1, 0 },
    { "Heavy Bass",     { 5,   3,   5,   0,   1, 4,   5,   8,    0,   3.6f,3,   4,   5,   4,   0,   4,   0,   4.5f,5,   2,   0,   5,   0, 0 }, 2, 0 },
    { "Solo Lead",      { 9,   4,   2,   0,   1, 4,   4,   0,    0,   5.6f,3.5f,1.5f,5,   2.5f,0,   6,   0.6f,5,   7.5f,2.8f,4,   6,   0, 2.6f }, 1, 2.4f },
    { "Big Lead",       { 10,  5,   0,   0,   1, 4,   5,   10,   1.5f,6.2f,2.5f,1,   5,   2,   0,   6,   0.4f,5,   8,   3.4f,4,   5.8f,0, 1.8f }, 2, 1.6f },
    { "Whistle",        { 0,   0,   10,  0.6f,2, 5,   0,   3,    1.5f,6.4f,5,   0,   5,   1,   0,   10,  2,   5,   9,   3.2f,3,   6,   0, 2.4f }, 1, 3 },
    { "Short Stab",     { 9,   6,   2,   0,   1, 5,   3,   9,    1,   3.8f,4,   2,   8,   6,   0,   5,   0,   3,   0,   2.2f,0,   5,   0, 0 }, 0, 0 },
    { "Little Bells",   { 0,   10,  3,   0,   2, 8,   0.5f,9,    3,   5.4f,5,0,   7,   3.6f,0,   8,   0,   4.6f,0,   5.4f,0,   5,   0, 0 }, 0, 0 },
    { "Square Step",    { 5,   7,   3,   0,   1, 1,   2,   8,    0,   3.8f,6,   1,   5,   2,   4,   5,   0,   5,   7,   3,   0,   6.6f,1, 0 }, 0, 0 },
    { "Random Steps",   { 6,   6,   2,   0,   1, 4,   3,   10,   0,   3.4f,6.5f,0,   4,   1,   5.5f,5,   0,   5,   8,   4,   0,   6.8f,2, 0 }, 0, 0 },
    { "Sea",            { 1.5f,0,   0,   10,  1, 5,   0,   10,   1,   4.2f,3,   0,   4,   1,   3.4f,3,   6.8f,7,   8,   7.8f,0,   1,   0, 0 }, 0, 0 },
};
constexpr int numPresets = (int) (sizeof (presets) / sizeof (presets[0]));
}
