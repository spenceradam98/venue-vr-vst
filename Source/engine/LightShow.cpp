#include "LightShow.h"
#include <algorithm>
#include <cmath>

namespace vv
{
namespace
{
constexpr double kDeg = kPiV / 180.0;
float clampf (float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
double fracd (double x) { return x - std::floor (x); }
Vec3 dirFrom (double azDeg, double elDeg)   // az: from +y (towards the crowd) towards +x, el: up
{
    const double a = azDeg * kDeg, e = elDeg * kDeg;
    return { std::sin (a) * std::cos (e), std::cos (a) * std::cos (e), std::sin (e) };
}
Vec3 dirPanTilt (double panDeg, double tiltDownDeg) { return dirFrom (panDeg, -tiltDownDeg); }

const Rgb kPalettes[10][4] = {
    { { 1, 0.1f, 0.2f }, { 0.1f, 1, 0.3f }, { 0.15f, 0.3f, 1 }, { 1, 0.1f, 0.9f } },
    { { 0.4f, 1, 0.1f }, { 0.9f, 1, 0.1f }, { 0.1f, 1, 0.6f }, { 1, 0.9f, 0.2f } },
    { { 1, 0.05f, 0.05f }, { 1, 0.25f, 0.1f }, { 0.8f, 0, 0.2f }, { 0.95f, 0.9f, 0.9f } },
    { { 0.3f, 0.7f, 1 }, { 0.6f, 0.9f, 1 }, { 0.1f, 0.3f, 1 }, { 0.9f, 0.95f, 1 } },
    { { 0.55f, 0.1f, 1 }, { 0.8f, 0.2f, 1 }, { 0.3f, 0.1f, 1 }, { 1, 0.3f, 0.9f } },
    { { 1, 0.45f, 0.1f }, { 1, 0.2f, 0.3f }, { 1, 0.75f, 0.2f }, { 0.7f, 0.2f, 0.6f } },
    { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, { 1, 1, 0 } },   // Rainbow: replaced by hues
    { { 1, 0.85f, 0.6f }, { 1, 0.9f, 0.75f }, { 1, 0.75f, 0.45f }, { 0.95f, 0.95f, 1 } },
    { { 1, 0.7f, 0.15f }, { 1, 0.55f, 0.05f }, { 1, 0.85f, 0.4f }, { 0.8f, 0.4f, 0.05f } },
    { { 1, 0.2f, 0.6f }, { 0.1f, 0.9f, 0.8f }, { 1, 0.4f, 0.8f }, { 0.2f, 0.7f, 1 } },
};
} // namespace

Rgb hsv (float h, float s, float v)
{
    h = (float) fracd (h) * 6.0f;
    const int i = (int) h;
    const float f = h - (float) i, p = v * (1 - s), q = v * (1 - s * f), t = v * (1 - s * (1 - f));
    switch (i % 6)
    {
        case 0: return { v, t, p };
        case 1: return { q, v, p };
        case 2: return { p, v, t };
        case 3: return { p, q, v };
        case 4: return { t, p, v };
        default: return { v, p, q };
    }
}

// ---------------------------------------------------------------- camera
Vec3 Camera::forward() const
{
    const double y = yawDeg * kDeg, p = pitchDeg * kDeg;
    return { std::sin (y) * std::cos (p), -std::cos (y) * std::cos (p), std::sin (p) };
}
Vec3 Camera::right() const { const double y = yawDeg * kDeg; return { std::cos (y), std::sin (y), 0 }; }
Vec3 Camera::up() const
{
    const double y = yawDeg * kDeg, p = pitchDeg * kDeg;
    return { -std::sin (y) * std::sin (p), std::cos (y) * std::sin (p), std::cos (p) };
}
Vec3 Camera::toCamera (const Vec3& w) const
{
    const Vec3 d = w - pos;
    return { d.dot (right()), d.dot (up()), d.dot (forward()) };
}
double Camera::focal (double w) const { return (w * 0.5) / std::tan (std::clamp (fovDeg, 20.0, 150.0) * 0.5 * kDeg); }
bool Camera::project (const Vec3& world, double w, double h, double& sx, double& sy, double& depth) const
{
    const Vec3 c = toCamera (world);
    depth = c.z;
    if (c.z < 0.05) return false;
    const double f = focal (w);
    sx = w * 0.5 + c.x / c.z * f;
    sy = h * 0.5 - c.y / c.z * f;
    return true;
}

Camera cameraFor (const Room& r, int view, double yawOffset, double pitchOffset, double fov)
{
    const Listener l = listenerAt (r, view);
    Camera c;
    c.pos = l.pos;
    Vec3 target { 0, r.stageBackY * 0.5, r.v->stageHeight + 2.8 };
    if (l.onStage) target = { 0, r.D * 0.45, 1.2 };
    if (view == 5) target = { 0, r.D * 0.3, 1.5 };
    const Vec3 d = target - l.pos;
    const double yaw = std::atan2 (d.x, -d.y) / kDeg;
    const double pitch = std::atan2 (d.z, std::sqrt (d.x * d.x + d.y * d.y)) / kDeg;
    c.yawDeg = yaw + yawOffset;
    c.pitchDeg = std::clamp (pitch * 0.85 + pitchOffset, -80.0, 80.0);
    c.fovDeg = fov;
    return c;
}

// ---------------------------------------------------------------- the show
float LightShow::rnd()
{
    rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
    return (float) ((rng >> 8) & 0xffff) / 65535.0f;
}

void LightShow::reset()
{
    f = ShowFrame();
    rng = 0x2545F491u;
    lastBeats = lastDrops = -1;
    lastBeatTime = -10; lastDropTime = -100; lastFlameTime = -100; colourPhase = 0; internalBeat = 0;
    puffTimer = 0; lastWholeBeat = -1; lastStrobeStep = -1; freeStrobePhase = 0;
    randomWash.clear();
}

double LightShow::trussHeight() const
{
    const double stageTop = room.v->stageHeight;
    if (room.v->outdoor) return stageTop + std::min (14.0, 6.0 + room.v->stageWidth * 0.15);
    return std::max (stageTop + 2.0, std::min (room.H - 0.4, stageTop + 7.0));
}

Vec3 LightShow::laserOrigin (int i, int n) const
{
    const double sw = std::min (room.v->stageWidth * std::sqrt (room.size), room.W) * 0.8;
    const double x = n <= 1 ? 0.0 : (-0.5 + (double) i / (n - 1)) * sw;
    return { x, -0.4, trussHeight() - 0.4 };
}

Vec3 LightShow::headPosition (int i, int n) const
{
    const double sw = std::min (room.v->stageWidth * std::sqrt (room.size) * 1.1, room.W * 0.95);
    const int perRow = n > 12 ? (n + 1) / 2 : n;
    const int row = i / std::max (1, perRow), k = i % std::max (1, perRow);
    const double x = perRow <= 1 ? 0.0 : (-0.5 + (double) k / (perRow - 1)) * sw;
    if (row == 0) return { x, -0.8, trussHeight() };
    return { x * 0.85, room.stageBackY + 1.0, room.v->stageHeight + 0.6 };   // floor row at the back of the stage
}

double LightShow::rayLength (const Vec3& o, const Vec3& d) const
{
    double t = 250.0;
    auto slab = [&] (double p, double dv, double lo, double hi)
    {
        if (dv > 1e-9) t = std::min (t, (hi - p) / dv);
        else if (dv < -1e-9) t = std::min (t, (lo - p) / dv);
    };
    if (room.v->outdoor)
    {
        if (d.z < -1e-9) t = std::min (t, -o.z / d.z);
        return std::max (0.5, t);
    }
    slab (o.x, d.x, -room.W * 0.5, room.W * 0.5);
    slab (o.y, d.y, room.stageBackY, room.D);
    slab (o.z, d.z, 0.0, room.H);
    return std::max (0.5, t);
}

void LightShow::update (const ShowInput& in)
{
    const auto& p = in.p;
    const double dt = std::clamp (in.dt, 0.0, 0.25);
    f.time += dt;
    const double t = f.time;

    // ---- the beat clock: host transport if synced and playing, else the detected beat
    if (p[BeatSync] > 0.5f && in.hostPlaying && in.hostBpm > 0)
    {
        f.bpm = in.hostBpm;
        f.beatPos = in.hostPpq;
        internalBeat = in.hostPpq;
    }
    else
    {
        f.bpm = in.detectedBpm > 40 ? in.detectedBpm : 128.0;
        internalBeat += dt * f.bpm / 60.0;
        if (lastBeats >= 0 && in.beats != lastBeats)
        {
            const double fr = fracd (internalBeat);
            internalBeat += fr > 0.5 ? (1 - fr) * 0.5 : -fr * 0.5;   // pull towards the kick
        }
        f.beatPos = internalBeat;
    }
    const bool newBeat = lastBeats >= 0 && in.beats != lastBeats;
    const bool newDrop = lastDrops >= 0 && in.drops != lastDrops;
    lastBeats = in.beats;
    if (newDrop) lastDropTime = t;
    lastDrops = in.drops;
    const double beatFrac = fracd (f.beatPos);
    const float clockPulse = (float) std::pow (1.0 - beatFrac, 3.0);
    const float react = p[React];
    f.musicLevel += (clampf (in.low * 1.3f + in.mid * 0.5f, 0, 1) - f.musicLevel) * (float) std::min (1.0, dt * 6.0);
    const float live = (1 - react) + react * (0.25f + 0.75f * f.musicLevel);
    f.pulse = clampf ((1 - react) * clockPulse * 0.5f + react * std::max (clockPulse * f.musicLevel, clampf (in.low * 1.2f, 0, 1)), 0, 1);
    const float B = p[LightsOn] > 0.5f ? (float) p[Brightness] : 0.0f;
    const double secsPerBeat = 60.0 / std::max (40.0, f.bpm);
    const double sinceDrop = t - lastDropTime;

    // ---- palette
    colourPhase += dt * p[ColourSpeed] * 0.35;
    const int pal = std::clamp ((int) std::lround (p[Palette]), 0, 9);
    const double cp = colourPhase * 4.0;
    const int shift = (int) std::floor (cp);
    const float blend = (float) fracd (cp);
    for (int k = 0; k < 4; ++k)
    {
        if (pal == 6) { f.palette[k] = hsv ((float) (k * 0.25 + colourPhase), 1, 1); continue; }
        const Rgb a = kPalettes[pal][(k + shift) & 3], b = kPalettes[pal][(k + shift + 1) & 3];
        f.palette[k] = a * (1 - blend) + b * blend;
    }

    const auto& v = *room.v;
    const double sw = std::min (v.stageWidth * std::sqrt (room.size), room.W);

    // ---- lasers
    f.lasers.clear();
    if (p[LightsOn] > 0.5f && p[LaserOn] > 0.5f && B > 0)
    {
        const int n = std::clamp ((int) std::lround (p[LaserCount]), 1, 24);
        const int pattern = std::clamp ((int) std::lround (p[LaserPattern]), 0, 7);
        const double s = 0.2 + p[LaserSpeed] * 2.5;
        const double spread = p[LaserSpread];
        const double aim = -12.0 + 37.0 * p[LaserHeight];
        const int colMode = std::clamp ((int) std::lround (p[LaserColour]), 0, 5);
        const float alpha = clampf (p[LaserLevel] * B * live * (0.65f + 0.35f * f.pulse), 0, 1);
        const Vec3 centre = laserOrigin (0, 1);
        const int beams = pattern == 5 ? std::min (72, n * 3) : n;
        const unsigned beatSeed = (unsigned) std::floor (f.beatPos);
        for (int i = 0; i < beams; ++i)
        {
            const double u = beams <= 1 ? 0.0 : -1.0 + 2.0 * i / (beams - 1);
            Vec3 o = centre, d;
            float a = alpha;
            switch (pattern)
            {
                case 0: d = dirFrom (u * spread * 60.0, aim + 6.0 * std::sin (t * s)); break;
                case 1: { const double ph = 2 * kPiV * i / beams + t * s, h = 4 + spread * 20; d = dirFrom (h * std::cos (ph), aim + 8 + h * std::sin (ph)); break; }
                case 2: d = dirFrom (u * spread * 65.0, std::max (aim, 2.0) + 3.0 * std::sin (t * s * 1.5 + i * 0.6)); break;
                case 3: o = laserOrigin (i, beams); d = dirFrom (std::sin (t * s * 1.3 + i * 1.1) * spread * 45.0, aim + 4.0 * std::sin (t * s * 0.7 + i)); break;
                case 4:
                {
                    const bool left = (i & 1) == 0;
                    o = { (left ? -0.45 : 0.45) * sw, -0.4, trussHeight() - 0.4 };
                    d = dirFrom ((left ? 1 : -1) * (15 + spread * 35) + 10 * std::sin (t * s + i), aim + 3 * std::sin (t * s * 0.5 + i));
                    break;
                }
                case 5: d = dirFrom (u * spread * 50.0, aim + 8.0 * std::sin (t * s * 0.3) + i * 0.02); a *= 0.45f; break;
                case 6:
                {
                    unsigned h = (beatSeed * 2654435761u) ^ (unsigned) (i * 40503u);
                    h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
                    const double az = ((h & 1023) / 1023.0 - 0.5) * 2 * spread * 70.0;
                    const double el = aim + (((h >> 10) & 1023) / 1023.0 - 0.3) * 25.0;
                    d = dirFrom (az, el);
                    a *= 0.5f + 0.5f * (float) std::fabs (std::sin (t * 9.0 + i * 1.7));
                    break;
                }
                case 7:
                default:
                {
                    const double ph = t * s * 2 + i * 0.5, h = (i + 1.0) / beams * (8 + spread * 30);
                    d = dirFrom (h * std::cos (ph), aim + 6 + h * std::sin (ph));
                    break;
                }
            }
            d = d.normalised();
            Rgb col;
            switch (colMode)
            {
                case 1: col = { 0.2f, 1, 0.25f }; break;
                case 2: col = { 1, 0.1f, 0.1f }; break;
                case 3: col = { 0.25f, 0.35f, 1 }; break;
                case 4: col = { 0.9f, 0.95f, 1 }; break;
                case 5: col = hsv ((float) ((double) i / beams + colourPhase), 1, 1); break;
                default: col = f.palette[i & 3]; break;
            }
            f.lasers.push_back ({ o, o + d * rayLength (o, d), col, a });
        }
    }

    // ---- moving heads
    f.heads.clear();
    if (p[LightsOn] > 0.5f && p[BeamOn] > 0.5f && B > 0)
    {
        const int n = std::clamp ((int) std::lround (p[BeamCount]), 2, 24);
        const int mode = std::clamp ((int) std::lround (p[BeamMove]), 0, 7);
        const double s = 0.15 + p[BeamSpeed] * 2.0;
        const float spreadDeg = 2.0f + p[BeamWidth] * 14.0f;
        const float alpha = clampf (p[BeamLevel] * B * live * (0.55f + 0.45f * (react * f.pulse + (1 - react))), 0, 1);
        const int barShift = (int) std::floor (f.beatPos / 4.0);
        for (int i = 0; i < n; ++i)
        {
            const Vec3 pos = headPosition (i, n);
            const bool floorRow = pos.z < trussHeight() - 1.0;
            const double u = n <= 1 ? 0.0 : -1.0 + 2.0 * i / (n - 1);
            double pan = 0, tilt = 40;
            Vec3 d;
            bool useDir = false;
            switch (mode)
            {
                case 0: pan = std::sin (t * s + i * 0.35) * 50; tilt = 35; break;
                case 1: { const double ph = t * s * 1.5 + i * 2 * kPiV / n; pan = std::cos (ph) * 30; tilt = 40 + std::sin (ph) * 20; break; }
                case 2: { const double ph = t * s + i * 0.5; pan = std::sin (ph) * 45; tilt = 35 + std::sin (2 * ph) * 20; break; }
                case 3: pan = 60 * std::sin (t * s * 1.7 + i * 1.3) * std::cos (t * s * 0.6 + i); tilt = 30 + 30 * std::sin (t * s * 2.3 + i * 0.9); break;
                case 4: pan = u * 50 * (0.6 + 0.4 * std::sin (t * s)); tilt = 20 + 25 * f.pulse; break;
                case 5: pan = std::sin (t * s * 0.8 + i * 0.25) * 55; tilt = 55 + 10 * std::sin (t * s * 1.3 + i); break;
                case 6: pan = u * 12; tilt = -75 + 5 * std::sin (t * s * 0.5 + i); break;
                case 7:
                default:
                {
                    const Vec3 target { std::sin (t * s) * room.W * 0.25, room.D * (0.4 + 0.2 * std::cos (t * s * 0.7)), 1.0 };
                    d = (target - pos).normalised();
                    useDir = true;
                    break;
                }
            }
            if (floorRow && ! useDir) tilt = -std::fabs (tilt) - 20;   // the floor row fires up into the haze
            if (! useDir) d = dirPanTilt (pan, tilt).normalised();
            f.heads.push_back ({ pos, d, spreadDeg, f.palette[(i + barShift) & 3], alpha, (int) std::lround (p[Gobo]) });
        }
    }

    // ---- washes (par cans on the truss)
    f.washes.clear();
    {
        const int n = 8;
        const int chase = std::clamp ((int) std::lround (p[WashChase]), 0, 4);
        const int whole = (int) std::floor (f.beatPos);
        if (newBeat || (int) randomWash.size() != n || whole != lastWholeBeat)
        {
            randomWash.resize ((size_t) n);
            for (auto& rw : randomWash) rw = (int) (rnd() * 4.0f) & 3;
        }
        lastWholeBeat = whole;
        for (int i = 0; i < n; ++i)
        {
            const Vec3 pos { (-0.5 + (i + 0.5) / n) * sw * 1.05, -0.6, trussHeight() - 0.2 };
            Rgb col = f.palette[i & 3];
            float lvl = 1;
            switch (chase)
            {
                case 0: col = f.palette[0]; break;
                case 1: lvl = ((int) std::floor (f.beatPos * 2) % n) == i ? 1.0f : 0.15f; break;
                case 2: lvl = 0.3f + 0.7f * f.pulse; col = f.palette[(whole & 3)]; break;
                case 3: col = hsv ((float) (i / (double) n + colourPhase), 0.9f, 1); lvl = 0.8f; break;
                default: col = f.palette[(size_t) randomWash[(size_t) i]]; lvl = 0.4f + 0.6f * (float) ((randomWash[(size_t) i] + i) % 3) / 2.0f; break;
            }
            f.washes.push_back ({ pos, col, clampf (lvl * p[Wash] * B * (0.4f + 0.6f * live), 0, 1) });
        }
    }

    // ---- strobes
    f.strobe = 0;
    f.sparkles.clear();
    if (p[LightsOn] > 0.5f && p[StrobeOn] > 0.5f && B > 0)
    {
        static const double perBeat[5] = { 0.25, 0.5, 1, 2, 4 };
        const int mode = std::clamp ((int) std::lround (p[StrobeMode]), 0, 4);
        const int div = std::clamp ((int) std::lround (p[StrobeDiv]), 0, 4);
        bool flash = false;
        const bool playing = f.musicLevel > 0.05f || react < 0.05f;
        auto stepFlash = [&] (double spb)
        {
            const int step = (int) std::floor (f.beatPos * spb);
            const bool fire = step != lastStrobeStep;
            lastStrobeStep = step;
            return fire;
        };
        switch (mode)
        {
            case 0: flash = stepFlash (perBeat[div]) && playing; break;
            case 1:
            {
                const double before = freeStrobePhase;
                freeStrobePhase += dt * p[StrobeRate];
                flash = std::floor (freeStrobePhase) != std::floor (before);
                break;
            }
            case 2: flash = stepFlash (4.0) && sinceDrop < 8 * secsPerBeat; break;
            case 3:
                if (in.breakdown && in.build > 0.15f) flash = stepFlash (1.0 + std::floor (in.build * 7.0));
                else flash = stepFlash (4.0) && sinceDrop < 2 * secsPerBeat;
                break;
            case 4:
            default:
            {
                const int k = (int) (p[StrobeRate] * dt * 3.0 * (playing ? 1.0 : 0.2) + rnd());
                for (int j = 0; j < k && j < 40; ++j)
                {
                    const Vec3 sp { (rnd() - 0.5) * sw * 1.1, -0.6, trussHeight() * (0.3 + 0.7 * rnd()) };
                    f.sparkles.push_back ({ sp, (0.4f + 0.6f * rnd()) * p[StrobeLevel] * B });
                }
                break;
            }
        }
        if (flash) f.strobe = clampf (p[StrobeLevel] * B, 0, 1);
        switch (std::clamp ((int) std::lround (p[StrobeColour]), 0, 3))
        {
            case 1: f.strobeCol = { 0.75f, 0.85f, 1 }; break;
            case 2: f.strobeCol = f.palette[(size_t) (std::max (0, lastStrobeStep) & 3)]; break;
            case 3: f.strobeCol = { 0.6f, 0.3f, 1 }; break;
            default: f.strobeCol = { 1, 1, 1 }; break;
        }
    }

    // ---- drop effects
    const float dropEnv = (float) std::exp (-std::max (0.0, sinceDrop) / 0.8);
    f.blinder = p[LightsOn] > 0.5f ? clampf (dropEnv * p[Blinder] * B, 0, 1) : 0.0f;
    f.uv = p[LightsOn] > 0.5f ? (float) p[Uv] : 0.0f;
    const bool peakBar = newBeat && ((int) std::floor (f.beatPos) % 32 == 0) && in.intensity > 0.9f;
    if (newDrop || peakBar) lastFlameTime = t;
    f.flames.clear();
    f.co2.clear();
    if (p[LightsOn] > 0.5f)
    {
        const double sinceFlame = t - lastFlameTime;
        const float flameEnv = (float) std::exp (-std::max (0.0, sinceFlame) / 1.0) * p[Pyro];
        if (flameEnv > 0.01f)
            for (int i = 0; i < 6; ++i)
                f.flames.push_back ({ { (-0.5 + (i + 0.5) / 6.0) * sw, -0.2, v.stageHeight }, flameEnv * (0.7f + 0.3f * (float) std::sin (t * 23 + i * 2.1)) });
        const float jetEnv = (float) std::exp (-std::max (0.0, sinceDrop) / 1.6) * p[Co2];
        if (jetEnv > 0.01f && sinceDrop < 4.0)
            for (int i = 0; i < 4; ++i)
                f.co2.push_back ({ { (i < 2 ? -1 : 1) * sw * (0.35 + 0.1 * (i & 1)), -0.3, v.stageHeight }, jetEnv });
    }

    // confetti
    if (newDrop && p[Confetti] > 0.01f && p[LightsOn] > 0.5f)
    {
        const int k = (int) (250 * p[Confetti]);
        for (int i = 0; i < k && f.confetti.size() < 600; ++i)
            f.confetti.push_back ({ { (rnd() - 0.5) * sw * 1.2, rnd() * room.D * 0.15, trussHeight() + 1.0 + rnd() * 3.0 },
                                    hsv (rnd(), 0.8f, 1), rnd() * 6.28f });
    }
    for (auto& c : f.confetti)
    {
        c.pos.z -= dt * (0.7 + 0.2 * std::sin (c.spin));
        c.pos.y += dt * (0.8 + p[FogDrift]);
        c.pos.x += dt * 0.4 * std::sin (t * 1.3 + c.spin);
        c.spin += (float) dt * 5;
    }
    f.confetti.erase (std::remove_if (f.confetti.begin(), f.confetti.end(), [] (const ShowFrame::Confetto& c) { return c.pos.z < 0.05; }), f.confetti.end());

    // ---- atmosphere
    f.haze = p[Haze];
    f.dryIce = p[DryIce];
    f.fogDrift = p[FogDrift];
    f.fogColour = (int) std::lround (p[FogColour]);
    for (auto& pf : f.puffs)
    {
        pf.radius += (float) dt * 0.9f;
        pf.alpha *= (float) std::exp (-dt / 5.0);
        pf.pos.y += dt * p[FogDrift] * 1.2;
        pf.pos.z += dt * 0.15;
    }
    f.puffs.erase (std::remove_if (f.puffs.begin(), f.puffs.end(), [] (const ShowFrame::Puff& q) { return q.alpha < 0.02f; }), f.puffs.end());
    if (p[FogBursts] > 0.01f)
    {
        const double everyBeats = 16.0 - 14.0 * p[FogBursts];
        puffTimer += dt / (everyBeats * secsPerBeat);
        const int bursts = newDrop ? 4 : (puffTimer >= 1.0 ? 2 : 0);
        if (puffTimer >= 1.0) puffTimer = 0;
        for (int i = 0; i < bursts && f.puffs.size() < 24; ++i)
            f.puffs.push_back ({ { (rnd() < 0.5 ? -1 : 1) * sw * (0.3 + 0.2 * rnd()), -0.5 + rnd() * 1.5, v.stageHeight + 0.5 }, 1.0f, 0.55f * p[FogBursts] });
    }

    // ---- LED wall, mirror ball
    f.ledMode = p[LightsOn] > 0.5f ? (int) std::lround (p[LedWall]) : 0;
    f.ledLevel = p[LedLevel] * (p[LightsOn] > 0.5f ? std::max (0.3f, B) : 0.15f);
    std::copy (std::begin (in.spectrum), std::end (in.spectrum), std::begin (f.spectrum));
    std::copy (std::begin (in.wave), std::end (in.wave), std::begin (f.wave));
    f.mirrorBall = p[LightsOn] > 0.5f ? p[MirrorBall] * B : 0.0f;
    f.mirrorAngle += (float) dt * 0.5f;

    // ---- the colour the show throws on the room
    Rgb amb;
    float tot = 0;
    for (const auto& w : f.washes) { amb = amb + w.col * w.level; tot += w.level; }
    for (const auto& h : f.heads) { amb = amb + h.col * (h.alpha * 0.25f); tot += h.alpha * 0.25f; }
    amb = amb + Rgb { 0.5f, 0.2f, 1.0f } * (f.uv * 0.6f);
    tot += f.uv * 0.6f;
    f.ambient = tot > 0 ? amb * (1.0f / tot) : Rgb { 0.2f, 0.2f, 0.25f };
    f.ambientLevel = clampf (tot / 6.0f, 0, 1);

    // ---- the crowd
    const float cheer = (float) std::exp (-std::max (0.0, sinceDrop) / 4.0);
    f.cheer = cheer;
    f.crowdSize = p[CrowdSize];
    f.crowdEnergy = clampf (p[CrowdEnergy] * (0.25f + 0.75f * clampf (in.intensity, 0, 1)) * (0.3f + 0.7f * f.musicLevel) + cheer * 0.3f, 0, 1);
    f.handsUp = clampf (p[Hands] * (0.3f + 0.7f * clampf (in.intensity, 0, 1)) + cheer * 0.7f * (0.3f + p[Hands]), 0, 1);
    f.phones = p[Phones];
}
} // namespace vv
