// Venue VR audio engine: hear the master bus as if it were playing through a venue's PA while you
// stand at one of its viewpoints.
//
// in -> PA voicing (sub, mids, horns, top roll-off, drive) -> [mono PA] -> left / right stacks
//    -> direct sound to each ear (delay, level, off-axis tone, air absorption)
//    +  early reflections (image sources) + far slap + late reverb (8-line FDN, 2-band decay)
//    -> bass build-up -> walls / doors in the way -> width -> Level Match
//    +  booth monitors / side fills, crowd ambience
//    -> Mix with the dry signal -> Output -> safety limiter -> bypass crossfade
//
// Plain C++17, no JUCE, zero latency. The music analysis that drives the light show and the crowd
// is also here so it can be unit tested.
#pragma once

#include "Dsp.h"
#include "Params.h"
#include "Venues.h"
#include <atomic>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace vv
{
// Small fast random generator (xorshift32) for the crowd.
struct Rng
{
    unsigned s = 0x9e3779b9u;
    explicit Rng (unsigned seed = 1) : s (seed ? seed : 1u) {}
    inline unsigned next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    inline double uni() { return (double) (next() >> 8) / 16777216.0; }          // 0..1
    inline double bi() { return uni() * 2.0 - 1.0; }                             // -1..1
};

// ---------------------------------------------------------------- music analysis
// Band levels, beats and drops, written on the audio thread and read by the light show / UI.
struct MusicFeatures
{
    std::atomic<float> low { 0 }, mid { 0 }, high { 0 };   // band envelopes (linear, ~0..1)
    std::atomic<float> intensity { 0 };                    // low band relative to its recent peak (0..1+)
    std::atomic<float> build { 0 };                        // 0..1 while a breakdown builds up
    std::atomic<int> beats { 0 };                          // counts detected kick onsets
    std::atomic<int> drops { 0 };                          // counts drops (a big return after a breakdown)
    std::atomic<float> detectedBpm { 0 };
    std::atomic<bool> breakdown { false };
    std::atomic<float> spectrum[16] {};                    // rough log-spaced band levels for the LED wall
    std::atomic<float> wave[64] {};                        // decimated recent waveform for the LED wall
};

class Analyser
{
public:
    void prepare (double fs);
    void reset();
    // mono input
    void process (const float* inL, const float* inR, int n, MusicFeatures& out);

private:
    double fs = 48000;
    Biquad lowLp, midBp, highHp;
    Biquad specBp[16];
    double specEnv[16] {};
    double envLow = 0, envMid = 0, envHigh = 0, fastLow = 0, slowLow = 0, lowSlow2 = 0, peakLow = 1e-4;
    double highSlow = 0, highAtBreakStart = 0;
    double aFastA = 0, aFastR = 0, aSlow = 0, aEnv = 0, aSlow2 = 0, aPeak = 0, aSpec = 0;
    long long sampleCount = 0, lastBeat = -1000000, breakdownSince = -1;
    bool inBreakdown = false;
    double ioi[8] {}; int ioiN = 0, ioiPos = 0;
    int beats = 0, drops = 0;
    int waveDecim = 0, wavePos = 0; double waveAcc = 0; float waveBuf[64] {};
};

// ---------------------------------------------------------------- crowd ambience
class Crowd
{
public:
    void prepare (double fs, int maxBlock);
    void reset();
    struct Settings
    {
        double levelDb = -26;    // <= kCrowdOffDb: off
        double size = 0.7, energy = 0.7, react = 0.6;
        double nearness = 1, muffleHz = 0;
    };
    void setSettings (const Settings& s) { set = s; }
    // music feature hooks (audio thread)
    void onBeat (double strength);
    void onDrop();
    // adds the crowd into out L/R and writes a mono send for the room (n <= maxBlock)
    void process (float* outL, float* outR, float* roomSend, int n, double musicLevel);
    double cheerLevel() const { return cheerEnv; }

private:
    struct Talker
    {
        Svf f; double fc = 800, fcTarget = 800, pan = 0, env = 0, on = 0, timer = 0, pitch = 150, phase = 0, level = 1;
    };
    struct Woo { double phase[6] {}, freq[6] {}, env = 0, target = 0, life = 0, pan = 0; Svf f1, f2; bool active = false; };
    struct Whistle { double phase = 0, freq = 2500, glide = 0, env = 0, life = 0, pan = 0, vib = 0; bool active = false; };

    void startCheer (double strength);
    void startWhistle();

    double fs = 48000;
    Settings set;
    Rng rng { 12345 };
    static constexpr int kTalkers = 16;
    Talker talkers[kTalkers];
    static constexpr int kWoos = 4;
    Woo woos[kWoos];
    static constexpr int kWhistles = 3;
    Whistle whistles[kWhistles];
    Svf hissF[2];
    Biquad thumpLp, muffle[2];
    double thumpEnv = 0, thumpPhase = 0, cheerEnv = 0, cheerTarget = 0, cheerLife = 0, level = 0;
    double randomEventTimer = 2.0;
    std::vector<float> tmp;
};

// ---------------------------------------------------------------- the engine
class Engine
{
public:
    Engine();

    void prepare (double sampleRate, int maxBlock);
    void reset();   // clears every filter, delay line and the reverb tail

    // Parameter values in their natural units (as in the ParamDef table).
    void setParam (int index, float value) { if (index >= 0 && index < NumParams) values[(size_t) index] = value; }
    float getParam (int index) const { return values[(size_t) index]; }

    // Safe in place (out may equal in). numSamples may exceed maxBlock (processed in chunks).
    void process (const float* inL, const float* inR, float* outL, float* outR, int numSamples);

    static constexpr double kTailSeconds = 8.0;

    // what the current venue + viewpoint sound like (message thread may read a copy via acousticsSnapshot)
    const Acoustics& acoustics() const { return ac; }
    int activeVenue() const { return venueIdx; }
    int activeView() const { return viewIdx; }

    MusicFeatures features;
    std::atomic<float> inPeak { 0 }, outPeak { 0 }, matchGainDb { 0 }, limiterDb { 0 };

private:
    void processChunk (const float* inL, const float* inR, float* outL, float* outR, int n);
    void configure();            // rebuilds the acoustics from venue / view / size and the room knobs
    void designPa();
    struct ConfigKey { int venue, view; float size, decay, air, bass, width; bool operator!= (const ConfigKey& o) const; };
    ConfigKey currentKey() const;

    double fs = 48000;
    int maxBlock = 512;
    ParamValues values {};
    Acoustics ac;
    int venueIdx = 0, viewIdx = 1;
    ConfigKey key {};
    bool configured = false;

    // venue switching: fade the wet path out, swap, fade back in
    Slew swapFade;
    bool swapPending = false;

    // PA voicing
    Biquad paHp[2][2], paSub[2], paMid[2], paHorn[2], paTop[2][2];
    double paColourCur = -1, subCur = 1e9;
    // speakers -> ears
    DelayLine spkLine[2];
    Biquad offAxisF[2][2], airShelf[2], airLp[2];
    double dirGainCur[2][2] {}, dirDelayCur[2][2] {};
    // early reflections
    struct TapState { int spk; double delay, gl, gr; };
    std::vector<TapState> taps;
    Biquad erLp[2];
    // late reverb
    DelayLine pre;
    Diffuser diff[4];
    static constexpr int kLines = 8;
    DelayLine line[kLines];
    double lineLen[kLines] {}, gLow[kLines] {}, gMid[kLines] {}, lpState[kLines] {}, splitState[kLines] {}, dampA[kLines] {};
    double splitA = 0;
    double modPhase = 0;
    DelayLine slapLine;
    Biquad slapLp;
    // after the room
    Biquad bass[2], occl[2][2];
    double occlGainCur = 1;
    // monitors
    Biquad monHp[2];
    // level match
    Biquad kIn[2][2], kOut[2][2];   // [channel][shelf, high-pass]
    double rmsIn = 0, rmsOut = 0, aRms = 0, aMatch = 0, matchCur = 1;
    // limiter
    double limGain = 1, aLimRel = 0;

    Smoothed mix, outGain, roomLvl, erLvl, drive, widthS, monoS, monGain, lateG, slapG, bypassS;
    Analyser analyser;
    Crowd crowd;
    int lastBeats = 0, lastDrops = 0;
    std::vector<float> wetL, wetR, crowdSend, dryL, dryR;
};

// ---------------------------------------------------------------- presets
struct Preset
{
    std::string name;
    std::string bank;
    std::vector<std::pair<std::string, float>> values;   // overrides on top of the parameter defaults
    int look = -1;                                      // light look to start from (-1: the venue's house show)
};

const std::vector<Preset>& factoryPresets();
const std::vector<std::string>& presetBanks();

// Full parameter vector for a preset (defaults + the venue's house look + overrides).
ParamValues presetValues (const Preset&);
} // namespace vv
