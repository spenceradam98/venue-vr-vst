#include "Venues.h"
#include <algorithm>
#include <cstring>

namespace vv
{
namespace
{
double clampv (double x, double lo, double hi) { return x < lo ? lo : (x > hi ? hi : x); }
double db (double g) { return 20.0 * std::log10 (std::max (1e-9, g)); }
double gainOf (double d) { return std::pow (10.0, d / 20.0); }

// clang-format off
const VenueModel kVenues[kNumVenues] = {
    { "Basement Club", Style::Club, false, 12, 18, 3.2, 3, 0.4, 8,
      0.75, 1.45, 0.6,   0.7, 0.55, 0.45, 0.4, 0.5,   3500, 0.6, -1.0,   0, 0,   6.0,
      { 35, 55, 4, 400, 2, 1.0, 2800, 3, 14000, 1.6, 7, 4 },
      { "Front Row", "Dancefloor", "Back Wall", "On The Podium", "DJ Booth", "Next To The Stacks", "At The Bar", "Smoking Area" },
      1.0, 0.55, 6, true, 0, 2.6 },
    { "Warehouse", Style::Warehouse, false, 30, 60, 10, 6, 1.2, 16,
      2.6, 1.3, 0.55,   0.8, 0.7, 0.8, 0.85, 0.75,   6000, 0.35, -2.0,   0, 0,   4.0,
      { 32, 50, 5, 1000, -2, 0.8, 3500, 3, 15000, 3.0, 18, 6 },
      { "Front Barrier", "Dancefloor", "Back Of The Warehouse", "Mezzanine", "DJ Booth", "Side Of Stage", "At The Bar", "Loading Bay Door" },
      4.5, 0.85, 8, true, 1, 2.2 },
    { "Superclub", Style::Superclub, false, 35, 40, 12, 5, 1.5, 18,
      1.3, 1.2, 0.7,   0.55, 0.45, 0.5, 0.45, 0.5,   4500, 0.8, -3.0,   0, 0,   3.0,
      { 28, 50, 3, 1000, 0, 0.8, 3000, 1, 18000, 7.0, 20, 10 },
      { "Front Row", "Dancefloor", "Back Of The Room", "VIP Balcony", "DJ Booth", "Side Of Stage", "At The Bar", "Cloakroom" },
      5.0, 0.8, 10, true, 2, 2.4 },
    { "Gig Hall", Style::Hall, false, 18, 28, 8, 5, 1.2, 12,
      1.4, 1.15, 0.75,   0.7, 0.6, 0.65, 0.6, 0.55,   5000, 0.6, -2.0,   0, 0,   4.0,
      { 40, 60, 2, 250, 2, 1.2, 2500, 2, 15000, 4.0, 12, 6 },
      { "Front Row", "Middle Of The Floor", "Back Of The Hall", "Balcony", "On Stage", "Side Of Stage", "At The Bar", "Foyer" },
      4.0, 0.85, 8, true, 3, 2.0 },
    { "Arena", Style::Arena, false, 90, 120, 30, 15, 2.0, 50,
      3.2, 1.25, 0.6,   0.6, 0.55, 0.6, 0.6, 0.55,   4000, 0.7, -6.0,   0, 0,   1.5,
      { 28, 45, 3, 1000, 0, 0.8, 3000, 1, 17000, 14.0, 56, 12 },
      { "Front Barrier", "Arena Floor", "Back Of The Arena", "Upper Tier", "On Stage", "Side Of Stage", "Concourse Bar", "Concourse" },
      18.0, 0.95, 15, true, 4, 1.6 },
    { "Cathedral", Style::Cathedral, false, 30, 90, 28, 6, 0.8, 14,
      6.5, 1.2, 0.5,   0.92, 0.9, 0.92, 0.92, 0.9,   7000, 0.5, 1.0,   0, 0,   3.0,
      { 45, 60, 1, 500, 1, 1.0, 3000, 2, 15000, 3.0, 12, 6 },
      { "Front Pews", "The Nave", "By The Great Door", "Organ Loft", "Altar Decks", "Side Chapel", "Crypt Bar", "The Cloister" },
      10.0, 0.97, 10, true, 5, 1.2 },
    { "Festival Main Stage", Style::Festival, true, 150, 200, 25, 20, 2.5, 46,
      0.25, 1.0, 1.0,   0.5, 0, 0, 0, 0.3,   3000, 0.3, -10.0,   520, 0.12,   0,
      { 28, 45, 3, 1000, 0, 0.8, 3000, 1, 17000, 12.0, 54, 12 },
      { "Front Barrier", "In The Crowd", "Back Of The Field", "On The Hill", "On Stage", "Side Of Stage", "Beer Tent", "Campsite" },
      8.0, 1.06, 150, false, 6, 1.5 },
    { "Forest Free Party", Style::Forest, true, 50, 60, 20, 3, 0.0, 12,
      0.7, 0.8, 0.5,   0.4, 0, 0.3, 0.3, 0.2,   2500, 1.0, -6.0,   0, 0,   0,
      { 38, 50, 6, 800, -2, 0.9, 4000, 4, 13000, 1.5, 10, 5 },
      { "Front Of The Rig", "In The Clearing", "Edge Of The Woods", "On The Van Roof", "Behind The Decks", "Next To The Bass Bins", "By The Fire", "Back In The Woods" },
      2.2, 0.75, 50, false, 7, 1.4 },
    { "Railway Arches", Style::Arches, false, 12, 70, 7, 3, 0.5, 8,
      2.2, 1.4, 0.6,   0.75, 0.85, 0.8, 0.8, 0.75,   4000, 0.45, -1.0,   380, 0.15,   5.0,
      { 40, 55, 4, 500, 2, 1.0, 3000, 2, 14000, 2.0, 7, 4 },
      { "Front Row", "Under The Arch", "Back Of The Tunnel", "On The Gantry", "DJ Booth", "Side Of Stage", "At The Bar", "Out On The Street" },
      3.0, 0.6, 5, true, 8, 2.2 },
    { "Beach Party", Style::Beach, true, 60, 80, 20, 4, 1.0, 14,
      0.3, 1.0, 1.0,   0.35, 0, 0, 0, 0.3,   3000, 0.2, -10.0,   700, 0.08,   0,
      { 35, 55, 3, 1000, 0, 0.8, 3000, 2, 16000, 2.5, 14, 6 },
      { "Front Row", "On The Sand", "By The Sea", "Lifeguard Tower", "DJ Booth", "Side Of Stage", "Beach Bar", "Down The Beach" },
      3.0, 0.9, 100, false, 9, 1.0 },
};
// clang-format on
} // namespace

const VenueModel& venue (int index) { return kVenues[std::clamp (index, 0, kNumVenues - 1)]; }

int paramIndex (const char* id)
{
    for (int i = 0; i < NumParams; ++i)
        if (std::strcmp (paramDefs()[i].id, id) == 0) return i;
    return -1;
}

Room makeRoom (int venueIndex, double size)
{
    Room r;
    r.v = &venue (venueIndex);
    r.size = clampv (size, 0.5, 2.0);
    r.W = r.v->width * r.size;
    r.D = r.v->depth * r.size;
    r.H = r.v->height * r.size;
    r.stageFrontY = 0;
    r.stageBackY = -r.v->stageDepth * std::sqrt (r.size);
    const double half = std::min (r.v->pa.spacing * r.size * 0.5, r.W * 0.5 - 0.6);
    const double z = r.v->outdoor ? r.v->pa.height : std::min (r.v->pa.height, r.H - 0.4);
    r.speaker[0] = { -half, -0.3, z };
    r.speaker[1] = { half, -0.3, z };
    return r;
}

Listener listenerAt (const Room& r, int view)
{
    const auto& v = *r.v;
    Listener l;
    view = std::clamp (view, 0, kNumViews - 1);
    l.name = v.viewNames[view];
    const double ear = 1.65, stageEar = v.stageHeight + 1.65;
    const double stageHalf = std::min (v.stageWidth * std::sqrt (r.size), r.W) * 0.5;
    switch (view)
    {
        case 0: l.pos = { r.W * 0.03, std::min (1.8, r.D * 0.1), ear }; break;
        case 1: l.pos = { -r.W * 0.06, r.D * 0.42, ear }; break;
        case 2: l.pos = { r.W * 0.04, r.D - std::min (2.0, r.D * 0.08), ear }; break;
        case 3:
        {
            double y = r.D * v.upHighY;
            if (! v.outdoor) y = std::min (y, r.D - 1.0);
            l.pos = { r.W * 0.18, y, v.upHighZ * std::min (1.0, r.size) + ear };
            if (! v.outdoor) l.pos.z = std::min (l.pos.z, r.H - 0.5);
            break;
        }
        case 4:
            l.pos = { 0, r.stageBackY * 0.45, stageEar };
            l.facingYaw = 180; l.onStage = true; l.monitorGain = 0.9;
            if (! v.outdoor) l.pos.z = std::min (l.pos.z, r.H - 0.3);
            break;
        case 5:
            l.pos = { std::min (stageHalf + 1.5, r.W * 0.5 - 0.8), r.stageBackY * 0.35, stageEar };
            l.facingYaw = -90; l.onStage = true; l.monitorGain = 0.45;
            if (! v.outdoor) l.pos.z = std::min (l.pos.z, r.H - 0.3);
            break;
        case 6: l.pos = { -(r.W * 0.5 - std::min (2.0, r.W * 0.15)), r.D * 0.68, ear }; l.facingYaw = 25; break;
        case 7:
        default:
            l.pos = { r.W * 0.1, r.D + v.outsideDist * (v.outdoor ? r.size : 1.0), ear };
            if (v.outsideThroughWall) { l.occlusionLpHz = 230; l.occlusionDb = -12; }
            else if (v.style == Style::Forest) { l.occlusionLpHz = 1600; l.occlusionDb = -9; }
            else l.occlusionDb = -9;   // far away in the open: quieter, Level Match won't make it up
            break;
    }
    return l;
}

namespace
{
// Image positions of a coordinate in a slab [a, b] for reflection order n (-2..2), with the number
// of hits on the a side and the b side.
double imageCoord (double x, double a, double b, int n, int& hitA, int& hitB)
{
    hitA = hitB = 0;
    switch (n)
    {
        case 1: hitB = 1; return 2 * b - x;
        case -1: hitA = 1; return 2 * a - x;
        case 2: hitA = hitB = 1; return x + 2 * (b - a);
        case -2: hitA = hitB = 1; return x - 2 * (b - a);
        default: return x;
    }
}
} // namespace

Acoustics computeAcoustics (const Room& r, const Listener& l, const AcousticsSettings& s)
{
    const auto& v = *r.v;
    Acoustics a;
    const double yaw = l.facingYaw * kPiV / 180.0;
    const Vec3 fwd { std::sin (yaw), -std::cos (yaw), 0 };
    const Vec3 right { std::cos (yaw), std::sin (yaw), 0 };
    const double width = clampv (s.width, 0, 1.5);

    // room decay and the critical distance (where the direct sound and the reverb are equally loud)
    const double rtRoom = v.rt60 * std::pow (r.size, 0.6);
    const double rt = std::max (0.1, rtRoom * clampv (s.decayMul, 0.25, 4));
    const double V = r.W * r.D * (v.outdoor ? 12.0 : r.H);
    a.criticalDistance = 0.057 * std::sqrt (v.pa.directivity * V / std::max (0.15, rtRoom));
    a.rtMid = rt;
    a.rtLow = rt * v.rtLowMul;
    a.rtHigh = rt * v.rtHighMul;
    a.fdnScale = clampv (std::cbrt (V) / 25.0, 0.35, 2.5);

    // pan law: azimuth -> (left, right) ear gains
    auto panGains = [&] (const Vec3& d, double& gl, double& gr, double& az)
    {
        az = std::atan2 (d.dot (right), d.dot (fwd));
        const double p = clampv (std::sin (az) * width, -1, 1);
        gl = std::sqrt (0.5 * (1 - p)) * std::sqrt (2.0);
        gr = std::sqrt (0.5 * (1 + p)) * std::sqrt (2.0);
        // keep a little of each speaker in both ears when Width is 0 (mono)
    };

    double minDelay = 1e9, dsum = 0;
    double dist[2];
    for (int sp = 0; sp < 2; ++sp)
    {
        const Vec3 d = r.speaker[sp] - l.pos;
        dist[sp] = std::max (0.5, d.length());
        dsum += dist[sp];
        double gl, gr, az;
        panGains (d, gl, gr, az);
        const double gDist = std::min (4.0, a.criticalDistance / dist[sp]);
        a.dirGain[sp][0] = gl * gDist;
        a.dirGain[sp][1] = gr * gDist;
        const double itd = 0.09 * std::sin (az) / kSpeedOfSound * 1000.0;   // ms, positive = source on the right
        a.dirDelayMs[sp][0] = dist[sp] / kSpeedOfSound * 1000.0 + std::max (0.0, itd);
        a.dirDelayMs[sp][1] = dist[sp] / kSpeedOfSound * 1000.0 + std::max (0.0, -itd);

        // the speaker points at the middle of the crowd; beside / behind it you lose the top end
        const Vec3 aim = (Vec3 { r.speaker[sp].x * 0.3, r.D * 0.45, 1.6 } - r.speaker[sp]).normalised();
        const double cosT = clampv (aim.dot ((l.pos - r.speaker[sp]).normalised()), -1, 1);
        const double theta = std::acos (cosT) * 180.0 / kPiV;
        const double dirScale = 0.6 + v.pa.directivity / 24.0;
        a.offAxisDb[sp] = -22.0 * std::pow (clampv ((theta - 35.0) / 145.0, 0, 1), 1.1) * dirScale;
        a.offAxisBroadDb[sp] = -9.0 * clampv ((theta - 70.0) / 110.0, 0, 1);
        // a head shadow for speakers behind you
        if (std::cos (az) < 0) a.offAxisDb[sp] += -4.0 * -std::cos (az);
        for (int e = 0; e < 2; ++e) minDelay = std::min (minDelay, a.dirDelayMs[sp][e]);
    }
    a.distance = std::min (dist[0], dist[1]);

    // diffuse field level: everything is normalised so that direct + reverb carry about the same
    // power at every viewpoint (Level Match fine-tunes the rest)
    double late = gainOf (v.lateTrimDb) * (v.outdoor ? 0.35 : 1.0);
    double directPow = 0;
    for (int sp = 0; sp < 2; ++sp)
        directPow += 0.5 * (a.dirGain[sp][0] * a.dirGain[sp][0] + a.dirGain[sp][1] * a.dirGain[sp][1]) * gainOf (a.offAxisBroadDb[sp]) * gainOf (a.offAxisBroadDb[sp]);
    const double norm = 1.0 / std::sqrt (std::max (1e-6, directPow * 0.5 + late * late));
    for (int sp = 0; sp < 2; ++sp)
        for (int e = 0; e < 2; ++e)
        {
            a.dirGain[sp][e] *= norm;
            a.dirDelayMs[sp][e] -= minDelay;
        }
    a.lateGain = late * norm;

    // air absorption over the average path
    const double dAvg = dsum * 0.5;
    const double airMul = clampv (s.airMul, 0, 3);
    a.airShelfDb = -std::min (36.0, 0.075 * dAvg * airMul);
    a.airLpHz = clampv (20000.0 / (1.0 + dAvg * airMul / 150.0), 2000, 20000);

    // early reflections: image sources up to second order
    const double xa = -r.W * 0.5, xb = r.W * 0.5, ya = r.stageBackY, yb = r.D, za = 0, zb = r.H;
    const double baseDelay = minDelay;
    double firstTap = 1e9;
    for (int sp = 0; sp < 2; ++sp)
    {
        const Vec3 src = r.speaker[sp];
        for (int nx = -2; nx <= 2; ++nx)
            for (int ny = -2; ny <= 2; ++ny)
                for (int nz = -2; nz <= 2; ++nz)
                {
                    const int order = std::abs (nx) + std::abs (ny) + std::abs (nz);
                    if (order == 0 || order > 2) continue;
                    if (v.outdoor && (nx != 0 || ny != 0 || nz != -1)) continue;   // open air: only the ground
                    int ax, bx, ay, by, az, bz;
                    const Vec3 img { imageCoord (src.x, xa, xb, nx, ax, bx), imageCoord (src.y, ya, yb, ny, ay, by), imageCoord (src.z, za, zb, nz, az, bz) };
                    double g = std::pow (v.reflSide, ax + bx) * std::pow (v.reflFront, ay) * std::pow (v.reflBack, by)
                             * std::pow (v.reflFloor, az) * std::pow (v.reflCeiling, bz);
                    if (g < 1e-3) continue;
                    // you can't hear a reflection off a wall you're on the far side of
                    if (l.pos.y > yb && by > 0) continue;
                    const Vec3 d = img - l.pos;
                    const double rr = std::max (0.5, d.length());
                    const double delay = rr / kSpeedOfSound * 1000.0 - baseDelay;
                    if (delay > 300.0 || delay < 0.3) continue;
                    double gl, gr, azm;
                    panGains (d, gl, gr, azm);
                    const double amp = g * std::min (2.0, a.criticalDistance / rr) * norm * 0.8;
                    a.taps.push_back ({ sp, delay, amp * gl, amp * gr });
                    firstTap = std::min (firstTap, delay);
                }
    }
    std::sort (a.taps.begin(), a.taps.end(), [] (const Acoustics::Tap& p, const Acoustics::Tap& q) { return p.delayMs < q.delayMs; });
    if (a.taps.size() > 48) a.taps.resize (48);
    a.erLpHz = v.reflLpHz;
    a.preDelayMs = firstTap < 1e8 ? clampv (firstTap * 1.6 + 4.0, 4.0, 120.0) : 20.0;

    if (v.farSlapMs > 0)
    {
        // a distant reflector behind the crowd: closer to it means sooner and louder
        const double extra = std::max (0.0, (r.D * 2.0 - l.pos.y * 2.0)) / kSpeedOfSound * 1000.0;
        a.slapMs = clampv (v.farSlapMs * r.size * 0.6 + extra * 0.4, 60, 900);
        a.slapGain = v.farSlapGain * norm * std::min (2.0, a.criticalDistance / std::max (10.0, a.distance)) ;
        a.slapGain = std::min (a.slapGain, 0.3);
    }

    // bass build-up: axial room mode along the length plus pressure doubling near walls
    if (! v.outdoor)
    {
        const double L = r.D - r.stageBackY;
        int k = 1;
        while (k * kSpeedOfSound / (2 * L) < 35.0 && k < 64) ++k;
        a.bassHz = clampv (k * kSpeedOfSound / (2 * L), 30, 120);
        const double yRel = clampv ((l.pos.y - r.stageBackY) / L, 0, 1);
        const double press = std::fabs (std::cos (k * kPiV * yRel));
        double wall = 0;
        const double side = r.W * 0.5 - std::fabs (l.pos.x);
        if (side < 2.5) wall += 1.5 * (1 - side / 2.5);
        if (r.D - l.pos.y < 2.5 && l.pos.y <= r.D) wall += 2.0 * (1 - (r.D - l.pos.y) / 2.5);
        if (r.H - l.pos.z < 2.0) wall += 1.5 * (1 - (r.H - l.pos.z) / 2.0);
        a.bassDb = (v.modeBoostDb * (0.35 + 0.65 * press) + wall) * clampv (s.bassBuildMul, 0, 3);
    }
    else
    {
        // open air: only the closeness to the sub stacks
        a.bassHz = 55;
        a.bassDb = 3.0 * std::max (0.0, 1.0 - a.distance / 10.0) * clampv (s.bassBuildMul, 0, 3);
    }

    a.occlusionLpHz = l.occlusionLpHz;
    a.occlusionDb = l.occlusionDb;
    a.monitorGain = l.monitorGain;

    // the crowd around you
    static const double nearness[kNumViews] = { 1.0, 1.0, 0.8, 0.45, 0.3, 0.35, 0.75, 0.35 };
    const int view = [&] { for (int i = 0; i < kNumViews; ++i) if (std::strcmp (v.viewNames[i], l.name) == 0) return i; return 1; }();
    a.crowdNearness = nearness[view];
    a.crowdMuffleHz = l.occlusionLpHz > 0 ? l.occlusionLpHz * 2.5 : 0;
    (void) db;
    return a;
}

// ---------------------------------------------------------------- looks
const std::vector<Look>& looks()
{
    // clang-format off
    static const std::vector<Look> l = {
        { "Techno Bunker", { {Palette, 2}, {Wash, 0.35f}, {WashChase, 2}, {LaserPattern, 3}, {LaserColour, 2}, {LaserCount, 6}, {LaserSpeed, 0.6f},
                             {BeamMove, 0}, {BeamCount, 6}, {BeamSpeed, 0.5f}, {BeamWidth, 0.15f}, {StrobeMode, 0}, {StrobeDiv, 2}, {StrobeLevel, 0.7f},
                             {Haze, 0.8f}, {DryIce, 0.2f}, {LedWall, 4}, {MirrorBall, 0}, {Uv, 0.1f}, {Blinder, 0.6f} } },
        { "Acid House",    { {Palette, 1}, {Wash, 0.5f}, {WashChase, 1}, {LaserPattern, 2}, {LaserColour, 1}, {LaserCount, 10}, {BeamMove, 1},
                             {StrobeDiv, 3}, {StrobeLevel, 0.5f}, {Haze, 0.6f}, {LedWall, 3}, {MirrorBall, 0.3f}, {Uv, 0.4f} } },
        { "Trance Euphoria", { {Palette, 3}, {LaserPattern, 1}, {LaserCount, 16}, {LaserSpeed, 0.4f}, {LaserSpread, 0.8f}, {BeamMove, 4}, {BeamCount, 16},
                             {StrobeMode, 3}, {Blinder, 0.8f}, {Co2, 0.7f}, {Confetti, 0.5f}, {Haze, 0.6f}, {LedWall, 2} } },
        { "Gig Rock",      { {Palette, 7}, {LaserOn, 0}, {BeamMove, 3}, {BeamCount, 8}, {BeamWidth, 0.5f}, {Wash, 0.8f}, {WashChase, 0}, {StrobeMode, 2},
                             {StrobeLevel, 0.5f}, {Haze, 0.5f}, {LedWall, 5}, {Pyro, 0.4f}, {MirrorBall, 0} } },
        { "Arena Spectacular", { {Palette, 0}, {LaserPattern, 4}, {LaserCount, 20}, {LaserSpread, 1}, {BeamMove, 4}, {BeamCount, 24}, {StrobeDiv, 3},
                             {Blinder, 1}, {Pyro, 0.8f}, {Confetti, 0.8f}, {Co2, 0.8f}, {LedWall, 1}, {Haze, 0.7f} } },
        { "Cathedral Candles", { {Palette, 8}, {Wash, 0.7f}, {WashChase, 0}, {LaserPattern, 5}, {LaserCount, 4}, {LaserSpeed, 0.15f}, {BeamMove, 6},
                             {BeamCount, 10}, {BeamSpeed, 0.1f}, {StrobeOn, 0}, {Haze, 0.9f}, {DryIce, 0.5f}, {MirrorBall, 0}, {Uv, 0.3f}, {LedWall, 3}, {LedLevel, 0.4f} } },
        { "Festival Fireworks", { {Palette, 6}, {LaserPattern, 0}, {LaserCount, 24}, {BeamMove, 7}, {BeamCount, 24}, {StrobeMode, 0}, {Pyro, 1},
                             {Confetti, 0.7f}, {Co2, 0.6f}, {Blinder, 0.8f}, {LedWall, 1}, {MirrorBall, 0} } },
        { "Free Party UV", { {Palette, 4}, {Uv, 0.9f}, {LaserPattern, 6}, {LaserColour, 1}, {LaserCount, 3}, {BeamOn, 0}, {Wash, 0.4f}, {WashChase, 4},
                             {StrobeMode, 4}, {StrobeLevel, 0.4f}, {Haze, 0.7f}, {DryIce, 0.6f}, {LedWall, 0}, {MirrorBall, 0.2f} } },
        { "Strobe Tunnel", { {Palette, 3}, {StrobeMode, 0}, {StrobeDiv, 4}, {StrobeLevel, 0.9f}, {StrobeColour, 1}, {LaserPattern, 1}, {LaserColour, 3},
                             {LaserCount, 12}, {BeamMove, 5}, {Haze, 0.9f}, {LedWall, 4}, {MirrorBall, 0} } },
        { "Sunset Chill",  { {Palette, 5}, {Wash, 0.7f}, {WashChase, 3}, {ColourSpeed, 0.15f}, {LaserPattern, 2}, {LaserCount, 6}, {LaserSpeed, 0.2f},
                             {BeamMove, 6}, {BeamWidth, 0.6f}, {BeamSpeed, 0.1f}, {StrobeOn, 0}, {MirrorBall, 0.5f}, {Haze, 0.2f}, {DryIce, 0}, {LedWall, 5} } },
        { "Hardcore Rainbow", { {Palette, 6}, {LaserPattern, 7}, {LaserCount, 16}, {LaserSpeed, 0.9f}, {BeamMove, 3}, {BeamSpeed, 0.9f}, {StrobeMode, 1},
                             {StrobeRate, 12}, {Blinder, 0.9f}, {ColourSpeed, 0.8f}, {LedWall, 2} } },
        { "Minimal Dark",  { {Palette, 7}, {Brightness, 0.5f}, {Wash, 0.15f}, {LaserPattern, 5}, {LaserCount, 1}, {LaserColour, 4}, {BeamMove, 0},
                             {BeamCount, 4}, {BeamSpeed, 0.15f}, {StrobeMode, 2}, {Haze, 0.8f}, {LedWall, 0}, {MirrorBall, 0} } },
        { "Pink Paradise", { {Palette, 9}, {MirrorBall, 0.9f}, {LaserPattern, 0}, {BeamMove, 1}, {StrobeDiv, 2}, {Confetti, 0.4f}, {LedWall, 3} } },
        { "Blackout Strobe", { {Brightness, 0.9f}, {Wash, 0}, {LaserOn, 0}, {BeamOn, 0}, {StrobeMode, 1}, {StrobeRate, 15}, {StrobeLevel, 1}, {Haze, 1},
                             {LedWall, 0}, {MirrorBall, 0} } },
    };
    // clang-format on
    return l;
}

ParamValues lookValues (int lookIndex, const ParamValues& base)
{
    ParamValues v = base;
    const auto* defs = paramDefs();
    for (int i = 0; i < NumParams; ++i)
        if (isLightParam (i)) v[(size_t) i] = defs[i].def;
    const auto& ls = looks();
    if (lookIndex >= 0 && lookIndex < (int) ls.size())
        for (const auto& [idx, val] : ls[(size_t) lookIndex].values) v[(size_t) idx] = val;
    return v;
}
} // namespace vv
