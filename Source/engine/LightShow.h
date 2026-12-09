// The light show and the 3D camera, as plain numbers: where every laser, moving head, wash, strobe,
// smoke puff, flame and bit of confetti is at a moment in time. The editor's 3D view only draws
// what this computes, so the show itself can be unit tested without JUCE.
#pragma once

#include "Params.h"
#include "Venues.h"
#include <vector>

namespace vv
{
struct Rgb
{
    float r = 0, g = 0, b = 0;
    Rgb operator* (float s) const { return { r * s, g * s, b * s }; }
    Rgb operator+ (const Rgb& o) const { return { r + o.r, g + o.g, b + o.b }; }
};
Rgb hsv (float h, float s, float v);   // h in turns (0..1)

// The camera: a viewpoint with a look direction. yaw 0 looks at the stage (-y), positive yaw turns
// right, positive pitch looks up.
struct Camera
{
    Vec3 pos;
    double yawDeg = 0, pitchDeg = 0, fovDeg = 75;
    Vec3 forward() const;
    Vec3 right() const;
    Vec3 up() const;
    // to camera space: x right, y up, z depth (z <= 0: behind the camera)
    Vec3 toCamera (const Vec3& world) const;
    // to screen pixels (w x h); false if behind the camera
    bool project (const Vec3& world, double w, double h, double& sx, double& sy, double& depth) const;
    double focal (double w) const;
};

// The camera for a viewpoint: stands at the listener, looks at the stage (or the crowd from the
// stage), then the Look Around / Up-Down controls turn it.
Camera cameraFor (const Room&, int view, double yawOffset, double pitchOffset, double fov);

struct ShowInput
{
    ParamValues p {};
    double dt = 1.0 / 30.0;
    // music (from the audio thread's analyser)
    float low = 0, mid = 0, high = 0, intensity = 0, build = 0;
    bool breakdown = false;
    int beats = 0, drops = 0;
    float detectedBpm = 0;
    float spectrum[16] {};
    float wave[64] {};
    // host transport
    bool hostPlaying = false;
    double hostBpm = 0, hostPpq = 0;
};

struct ShowFrame
{
    double time = 0;
    double beatPos = 0;           // beats since start (fractional)
    double bpm = 128;
    float pulse = 0;              // 1 on the beat, decays through it
    float musicLevel = 0;         // 0..1 how loud the music is (lights calm down in silence)
    Rgb palette[4];
    Rgb ambient;                  // the overall colour the lights throw on the room and the crowd
    float ambientLevel = 0;

    struct Laser { Vec3 origin, end; Rgb col; float alpha; };
    std::vector<Laser> lasers;
    struct Head { Vec3 pos, dir; float spreadDeg; Rgb col; float alpha; int gobo; };
    std::vector<Head> heads;
    struct Wash { Vec3 pos; Rgb col; float level; };
    std::vector<Wash> washes;

    float strobe = 0;             // full-frame flash this frame (0..1)
    Rgb strobeCol { 1, 1, 1 };
    struct Sparkle { Vec3 pos; float level; };
    std::vector<Sparkle> sparkles;
    float blinder = 0;
    float uv = 0;

    int ledMode = 0;              // 0 off, 1 spectrum, 2 tunnel, 3 kaleido, 4 pulse grid, 5 waveform
    float ledLevel = 0;
    float spectrum[16] {};
    float wave[64] {};

    float mirrorBall = 0, mirrorAngle = 0;

    float haze = 0, dryIce = 0, fogDrift = 0;
    int fogColour = 0;
    struct Puff { Vec3 pos; float radius, alpha; };
    std::vector<Puff> puffs;
    struct Jet { Vec3 base; float level; };
    std::vector<Jet> co2, flames;
    struct Confetto { Vec3 pos; Rgb col; float spin; };
    std::vector<Confetto> confetti;

    // the crowd
    float crowdEnergy = 0, handsUp = 0, phones = 0, crowdSize = 0, cheer = 0;
};

class LightShow
{
public:
    void setRoom (const Room& r) { room = r; }
    const Room& getRoom() const { return room; }
    void reset();
    void update (const ShowInput&);
    const ShowFrame& frame() const { return f; }

    // Where the fixtures hang (exposed for the tests and the renderer's truss drawing).
    double trussHeight() const;
    Vec3 laserOrigin (int i, int n) const;
    Vec3 headPosition (int i, int n) const;
    // Distance along a ray until it leaves the venue (or 250 m outdoors).
    double rayLength (const Vec3& origin, const Vec3& dir) const;

private:
    Room room = makeRoom (0, 1);
    ShowFrame f;
    unsigned rng = 0x2545F491u;
    float rnd();
    int lastBeats = -1, lastDrops = -1;
    double lastBeatTime = -10, lastDropTime = -100, lastFlameTime = -100, colourPhase = 0, internalBeat = 0;
    double puffTimer = 0;
    int lastWholeBeat = -1, lastStrobeStep = -1;
    double freeStrobePhase = 0;
    std::vector<int> randomWash;
};
} // namespace vv
