// Venues, viewpoints and the acoustics of standing at a viewpoint.
// Coordinates are metres: x across the room (+x is the audience's right), y away from the stage
// (y = 0 is the stage's front edge, the audience is at y > 0, the stage at y < 0), z up from the floor.
// Plain C++17, no JUCE: the audio engine, the 3D view and the tests all use these numbers.
#pragma once

#include "Params.h"
#include <array>
#include <cmath>
#include <vector>

namespace vv
{
struct Vec3
{
    double x = 0, y = 0, z = 0;
    Vec3 operator+ (const Vec3& o) const { return { x + o.x, y + o.y, z + o.z }; }
    Vec3 operator- (const Vec3& o) const { return { x - o.x, y - o.y, z - o.z }; }
    Vec3 operator* (double s) const { return { x * s, y * s, z * s }; }
    double dot (const Vec3& o) const { return x * o.x + y * o.y + z * o.z; }
    double length() const { return std::sqrt (x * x + y * y + z * z); }
    Vec3 normalised() const { const double l = length(); return l > 1e-12 ? *this * (1.0 / l) : Vec3 { 0, -1, 0 }; }
};

// What the 3D view draws for a venue (scenery is generated from this and the venue's sizes).
enum class Style { Club, Warehouse, Superclub, Hall, Arena, Cathedral, Festival, Forest, Arches, Beach };

// The house PA: a speaker system's voicing (applied by PA Colour) and where it hangs.
struct PaModel
{
    double hpHz;          // where the subs stop
    double subHz, subDb;  // sub / bass bin bump
    double midHz, midDb, midQ;
    double hornHz, hornDb;
    double topHz;         // top-end roll-off
    double height;        // acoustic centre of the main speakers (m)
    double spacing;       // distance between the left and right stacks at size 1 (m)
    double directivity;   // Q (2 = small boxes ... 12 = line array)
};

struct VenueModel
{
    const char* name;
    Style style;
    bool outdoor;
    double width, depth, height;            // audience space at Venue Size 1 (height: walls / roof; open air ignores it)
    double stageDepth, stageHeight, stageWidth;
    // acoustics
    double rt60;                            // mid-band decay (s) at size 1
    double rtLowMul, rtHighMul;             // bass and treble decay relative to mid
    double reflFloor, reflCeiling, reflSide, reflBack, reflFront;   // pressure reflection of each surface
    double reflLpHz;                        // how bright the reflections are
    double diffusion;                       // 0..1, smears the early reflections into the tail
    double lateTrimDb;                      // fine trim of the reverb level
    double farSlapMs, farSlapGain;          // a distant echo (hillside, cliffs, the far end of a tunnel)
    double modeBoostDb;                     // how much bass the room piles up at its walls
    PaModel pa;
    // viewpoints
    const char* viewNames[kNumViews];
    double upHighZ, upHighY;                // "Up High": floor height (m) and depth (fraction of the room)
    double outsideDist;                     // "Outside The Door": metres past the back of the room
    bool outsideThroughWall;                // indoors: the sound comes through a wall and a door
    // the show
    int houseLook;                          // index into looks() for the Venue House Show
    double crowdDensity;                    // people per square metre when Crowd Size is 100%
};

const VenueModel& venue (int index);

// A sized venue: the venue model with its dimensions scaled by Venue Size.
struct Room
{
    const VenueModel* v = nullptr;
    double W = 10, D = 10, H = 3, size = 1;
    Vec3 speaker[2];      // left and right main stacks
    double stageFrontY = 0, stageBackY = -3;
};
Room makeRoom (int venueIndex, double size);

// Where you stand and what is between you and the PA.
struct Listener
{
    Vec3 pos;              // ear height position
    double facingYaw = 0;  // default direction (deg): 0 = towards the stage
    const char* name = "";
    double occlusionLpHz = 0;   // > 0: the sound reaches you through a wall / door / trees
    double occlusionDb = 0;
    double monitorGain = 0;     // booth monitors / side fills (dry, close)
    bool onStage = false;
};
Listener listenerAt (const Room&, int view);

// Everything the audio engine needs for one venue + viewpoint. Pure function of the geometry.
struct Acoustics
{
    // direct sound: speaker s (0 = L, 1 = R) into ear e (0 = L, 1 = R)
    double dirDelayMs[2][2] {};
    double dirGain[2][2] {};
    double offAxisDb[2] {};          // treble lost because you're beside / behind a speaker
    double offAxisBroadDb[2] {};     // broadband loss off-axis
    double distance = 0;             // to the nearer speaker (m)
    double airShelfDb = 0;           // high shelf loss from air absorption (at 6 kHz)
    double airLpHz = 20000;
    struct Tap { int spk; double delayMs, gainL, gainR; };
    std::vector<Tap> taps;           // early reflections (image sources up to second order)
    double erLpHz = 6000;
    double preDelayMs = 10;          // when the reverb tail starts
    double rtLow = 1, rtMid = 1, rtHigh = 1;
    double lateGain = 0.3;
    double fdnScale = 1;             // reverb line length scale (bigger rooms: longer lines)
    double criticalDistance = 5;
    double slapMs = 0, slapGain = 0;
    double bassHz = 60, bassDb = 0;  // room-mode / boundary bass build-up
    double occlusionLpHz = 0, occlusionDb = 0;
    double monitorGain = 0;
    double crowdNearness = 1;        // 1 = in the thick of it, 0 = nobody near you
    double crowdMuffleHz = 0;        // > 0: the crowd is behind a wall
};

struct AcousticsSettings
{
    double decayMul = 1, airMul = 1, bassBuildMul = 1, width = 1;
};
Acoustics computeAcoustics (const Room&, const Listener&, const AcousticsSettings&);

// Yaw / pitch (deg) from a listener to a point, relative to looking straight at the stage.
constexpr double kSpeedOfSound = 343.0;
constexpr double kPiV = 3.14159265358979323846;

// ---------------------------------------------------------------- light-show looks
struct Look
{
    const char* name;
    std::vector<std::pair<int, float>> values;   // light parameters it sets (others go to defaults)
};
const std::vector<Look>& looks();
// Full light-parameter values for a look (only isLightParam entries are meaningful).
ParamValues lookValues (int lookIndex, const ParamValues& base);
} // namespace vv
