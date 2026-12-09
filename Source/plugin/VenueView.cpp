#include "VenueView.h"
#include <algorithm>

using namespace juce;
using vv::Vec3;

namespace
{
constexpr float kNear = 0.12f;
constexpr double kDeg = vv::kPiV / 180.0;

struct QualitySpec { int fps; float res; int maxPeople; };
const QualitySpec kQuality[3] = { { 15, 0.4f, 700 }, { 24, 0.55f, 1200 }, { 30, 0.75f, 3200 } };

Colour shade (Colour c, float k) { return Colour::fromFloatRGBA (jlimit (0.0f, 1.0f, c.getFloatRed() * k), jlimit (0.0f, 1.0f, c.getFloatGreen() * k), jlimit (0.0f, 1.0f, c.getFloatBlue() * k), c.getFloatAlpha()); }

// surface colours per venue style: walls, floor, ceiling
struct Surfaces { Colour wall, floor, ceiling; };
Surfaces surfacesFor (vv::Style s)
{
    switch (s)
    {
        case vv::Style::Club: return { Colour (34, 30, 38), Colour (22, 22, 26), Colour (16, 16, 18) };
        case vv::Style::Warehouse: return { Colour (78, 76, 72), Colour (58, 58, 58), Colour (42, 42, 48) };
        case vv::Style::Superclub: return { Colour (38, 30, 56), Colour (24, 24, 34), Colour (18, 14, 30) };
        case vv::Style::Hall: return { Colour (70, 36, 32), Colour (66, 48, 32), Colour (34, 30, 30) };
        case vv::Style::Arena: return { Colour (44, 46, 56), Colour (38, 38, 44), Colour (22, 24, 30) };
        case vv::Style::Cathedral: return { Colour (128, 116, 98), Colour (96, 90, 80), Colour (88, 80, 70) };
        case vv::Style::Arches: return { Colour (104, 58, 42), Colour (54, 48, 44), Colour (96, 54, 40) };
        case vv::Style::Festival: return { Colour (0, 0, 0), Colour (18, 32, 18), Colour (0, 0, 0) };
        case vv::Style::Forest: return { Colour (0, 0, 0), Colour (22, 26, 16), Colour (0, 0, 0) };
        case vv::Style::Beach: default: return { Colour (0, 0, 0), Colour (78, 66, 48), Colour (0, 0, 0) };
    }
}

unsigned hash32 (unsigned x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x; }
float hashf (unsigned x) { return (float) (hash32 (x) & 0xffffff) / 16777215.0f; }
} // namespace

Colour VenueView::toColour (const vv::Rgb& c, float alpha)
{
    return Colour::fromFloatRGBA (jlimit (0.0f, 1.0f, c.r), jlimit (0.0f, 1.0f, c.g), jlimit (0.0f, 1.0f, c.b), jlimit (0.0f, 1.0f, alpha));
}

VenueView::VenueView (VenueVRProcessor& p) : proc (p)
{
    setOpaque (true);
    setMouseCursor (MouseCursor::DraggingHandCursor);
    lastTick = Time::getMillisecondCounterHiRes();
    rebuildIfNeeded();
    startTimerHz (fps);
}

VenueView::~VenueView() { stopTimer(); }

// ---------------------------------------------------------------- scene building
void VenueView::rebuildIfNeeded()
{
    const int venue = jlimit (0, vv::kNumVenues - 1, roundToInt (proc.param (vv::Venue)));
    const float size = proc.param (vv::Size);
    const int quality = jlimit (0, 2, roundToInt (proc.param (vv::Quality)));
    const float crowdSize = proc.param (vv::CrowdSize);
    if (venue == builtVenue && std::abs (size - builtSize) < 0.02f && quality == builtQuality && std::abs (crowdSize - builtCrowd) < 0.03f) return;
    const bool newRoom = venue != builtVenue || std::abs (size - builtSize) >= 0.02f;
    builtVenue = venue; builtSize = size; builtQuality = quality; builtCrowd = crowdSize;
    room = vv::makeRoom (venue, size);
    show.setRoom (room);
    if (newRoom) show.reset();
    fps = kQuality[quality].fps;
    if (isTimerRunning()) startTimerHz (fps);

    const auto& v = *room.v;
    vv::Rng r ((unsigned) (venue * 7919 + 17));
    people.clear();
    const bool outdoor = v.outdoor;
    const double area = room.W * room.D;
    int n = (int) std::min ((double) kQuality[quality].maxPeople, area * v.crowdDensity * crowdSize);
    if (crowdSize > 0.01f) n = std::max (n, 12);
    else n = 0;
    const double barY = room.D * 0.68;
    for (int i = 0; i < n * 3 && (int) people.size() < n; ++i)
    {
        Person p {};
        double x, y;
        if (outdoor)
        {
            y = 1.0 + (room.D - 1.0) * std::pow (r.uni(), 1.5);
            x = r.bi() * room.W * 0.5 * (0.35 + 0.65 * y / room.D);
        }
        else
        {
            y = 0.7 + (room.D - 1.4) * std::pow (r.uni(), 1.25);
            x = r.bi() * (room.W * 0.5 - 0.45);
            if (x < -(room.W * 0.5 - 2.6) && std::abs (y - barY) < 3.6) continue;   // the bar counter
        }
        p.pos = { x, y, 0 };
        p.height = (float) (1.55 + 0.35 * r.uni());
        p.phase = (float) r.uni();
        p.style = (float) r.uni();
        p.hue = (float) r.uni();
        p.shirt = (float) r.uni();
        p.phone = r.uni() < 0.5;
        p.onTier = false;
        people.push_back (p);
    }
    // arena: seats on the tiers along the sides
    tierDots.clear();
    if (v.style == vv::Style::Arena)
    {
        const int tierPeople = std::min (1500, (int) (kQuality[quality].maxPeople * 0.4 * crowdSize));
        for (int i = 0; i < tierPeople; ++i)
        {
            const double s = r.uni(), side = r.uni() < 0.5 ? -1 : 1;
            Person p {};
            p.pos = { side * (room.W * 0.5 - 14.0 * (1 - s) - 0.5), 2.0 + (room.D - 4.0) * r.uni(), 12.0 * s * room.size };
            p.height = (float) (1.2 + 0.2 * r.uni());
            p.phase = (float) r.uni(); p.style = (float) r.uni(); p.hue = (float) r.uni(); p.shirt = (float) r.uni();
            p.phone = r.uni() < 0.6; p.onTier = true;
            people.push_back (p);
        }
    }
    stars.clear();
    for (int i = 0; i < 260; ++i)
    {
        const double az = r.uni() * 2 * vv::kPiV, el = std::asin (0.02 + 0.98 * r.uni());
        stars.push_back ({ std::cos (el) * std::sin (az), std::cos (el) * std::cos (az), std::sin (el) });
    }
    trees.clear();
    if (v.style == vv::Style::Forest || v.style == vv::Style::Festival || v.style == vv::Style::Beach)
    {
        const int nt = v.style == vv::Style::Forest ? 140 : 24;
        for (int i = 0; i < nt; ++i)
        {
            if (v.style == vv::Style::Forest)
            {
                const double a = r.uni() * 2 * vv::kPiV, rad = 0.62 + 0.8 * r.uni();
                trees.push_back ({ std::sin (a) * room.W * rad, room.D * 0.45 + std::cos (a) * room.D * rad * 0.9, 8 + 10 * r.uni() });
            }
            else if (v.style == vv::Style::Beach)
                trees.push_back ({ (r.uni() < 0.5 ? -1 : 1) * room.W * (0.55 + 0.3 * r.uni()), room.D * r.uni() * 1.2, 6 + 4 * r.uni() });
            else
                trees.push_back ({ r.bi() * room.W * 2.0, room.D + 120 + 60 * r.uni(), 10 + 10 * r.uni() });   // the tree line behind the field
        }
    }
    mirrorDirs.clear();
    for (int i = 0; i < 140; ++i)
    {
        const double z = 1 - 2 * (i + 0.5) / 140.0, rr = std::sqrt (1 - z * z), phi = i * 2.399963;
        mirrorDirs.push_back ({ std::cos (phi) * rr, std::sin (phi) * rr, z });
    }
}

// ---------------------------------------------------------------- animation
void VenueView::timerCallback()
{
    const double now = Time::getMillisecondCounterHiRes();
    const double dt = jlimit (0.0, 0.2, (now - lastTick) * 0.001);
    lastTick = now;
    advance (dt);
    repaint();
}

void VenueView::advance (double dt)
{
    rebuildIfNeeded();
    vv::ShowInput in;
    if (useForcedInput) in = forced;
    else
    {
        auto& f = proc.getEngine().features;
        in.low = f.low.load(); in.mid = f.mid.load(); in.high = f.high.load();
        in.intensity = f.intensity.load(); in.build = f.build.load(); in.breakdown = f.breakdown.load();
        in.beats = f.beats.load(); in.drops = f.drops.load(); in.detectedBpm = f.detectedBpm.load();
        for (int b = 0; b < 16; ++b) in.spectrum[b] = f.spectrum[b].load();
        for (int k = 0; k < 64; ++k) in.wave[k] = f.wave[k].load();
        in.hostPlaying = proc.hostPlaying.load(); in.hostBpm = proc.hostBpm.load(); in.hostPpq = proc.hostPpq.load();
    }
    for (int i = 0; i < vv::NumParams; ++i) in.p[(size_t) i] = proc.param (i);
    in.dt = dt;
    show.update (in);
}

// ---------------------------------------------------------------- projection helpers
bool VenueView::proj (const Vec3& p, Point<float>& out, float& depth) const
{
    double sx, sy, d;
    const bool ok = cam.project (p, W, H, sx, sy, d);
    out = { (float) sx, (float) sy };
    depth = (float) d;
    return ok && d > kNear;
}

bool VenueView::clipSegment (Vec3& a, Vec3& b) const
{
    const double za = cam.toCamera (a).z, zb = cam.toCamera (b).z;
    if (za < kNear && zb < kNear) return false;
    if (za < kNear) a = a + (b - a) * ((kNear - za) / (zb - za));
    else if (zb < kNear) b = b + (a - b) * ((kNear - zb) / (za - zb));
    return true;
}

void VenueView::fillPoly (Graphics& g, std::vector<Vec3> pts, Colour c, Colour bottom) const
{
    // to camera space, clip against the near plane, project
    std::vector<Vec3> cs;
    cs.reserve (pts.size());
    for (const auto& p : pts) cs.push_back (cam.toCamera (p));
    std::vector<Vec3> clipped;
    for (size_t i = 0; i < cs.size(); ++i)
    {
        const Vec3& a = cs[i];
        const Vec3& b = cs[(i + 1) % cs.size()];
        const bool ina = a.z >= kNear, inb = b.z >= kNear;
        if (ina) clipped.push_back (a);
        if (ina != inb) clipped.push_back (a + (b - a) * ((kNear - a.z) / (b.z - a.z)));
    }
    if (clipped.size() < 3) return;
    const double f = cam.focal (W);
    Path path;
    for (size_t i = 0; i < clipped.size(); ++i)
    {
        const float x = (float) (W * 0.5 + clipped[i].x / clipped[i].z * f);
        const float y = (float) (H * 0.5 - clipped[i].y / clipped[i].z * f);
        if (i == 0) path.startNewSubPath (x, y); else path.lineTo (x, y);
    }
    path.closeSubPath();
    if (bottom.isTransparent() && bottom.getARGB() == 0) g.setColour (c);
    else
    {
        const auto bb = path.getBounds();
        g.setGradientFill (ColourGradient (c, 0, bb.getY(), bottom, 0, bb.getBottom(), false));
    }
    g.fillPath (path);
}

void VenueView::fillBox (Graphics& g, const Vec3& lo, const Vec3& hi, Colour c, float k) const
{
    struct Face { Vec3 n; std::array<Vec3, 4> p; float light; };
    const Face faces[6] = {
        { { 0, 0, 1 }, { { { lo.x, lo.y, hi.z }, { hi.x, lo.y, hi.z }, { hi.x, hi.y, hi.z }, { lo.x, hi.y, hi.z } } }, 1.0f },
        { { 0, 0, -1 }, { { { lo.x, lo.y, lo.z }, { lo.x, hi.y, lo.z }, { hi.x, hi.y, lo.z }, { hi.x, lo.y, lo.z } } }, 0.4f },
        { { 0, 1, 0 }, { { { lo.x, hi.y, lo.z }, { lo.x, hi.y, hi.z }, { hi.x, hi.y, hi.z }, { hi.x, hi.y, lo.z } } }, 0.85f },
        { { 0, -1, 0 }, { { { lo.x, lo.y, lo.z }, { hi.x, lo.y, lo.z }, { hi.x, lo.y, hi.z }, { lo.x, lo.y, hi.z } } }, 0.7f },
        { { 1, 0, 0 }, { { { hi.x, lo.y, lo.z }, { hi.x, hi.y, lo.z }, { hi.x, hi.y, hi.z }, { hi.x, lo.y, hi.z } } }, 0.6f },
        { { -1, 0, 0 }, { { { lo.x, lo.y, lo.z }, { lo.x, lo.y, hi.z }, { lo.x, hi.y, hi.z }, { lo.x, hi.y, lo.z } } }, 0.6f },
    };
    for (const auto& fc : faces)
    {
        const Vec3 centre = (fc.p[0] + fc.p[2]) * 0.5;
        if (fc.n.dot (cam.pos - centre) <= 0) continue;
        fillPoly (g, { fc.p[0], fc.p[1], fc.p[2], fc.p[3] }, shade (c, fc.light * k));
    }
}

void VenueView::drawLine3 (Graphics& g, const Vec3& a0, const Vec3& b0, Colour c, float thickM) const
{
    Vec3 a = a0, b = b0;
    if (! clipSegment (a, b)) return;
    Point<float> pa, pb; float da, db;
    proj (a, pa, da); proj (b, pb, db);
    const float px = (float) jlimit (0.6, 30.0, thickM * cam.focal (W) / std::max (0.3, 0.5 * (da + db)));
    g.setColour (c);
    g.drawLine ({ pa, pb }, px);
}

Colour VenueView::lit (Colour base, float amount) const
{
    const auto& f = show.frame();
    const float a = f.ambientLevel * amount;
    const float k = 0.28f + 0.75f * a;
    Colour c = shade (base, k);
    c = c.interpolatedWith (toColour (f.ambient), jlimit (0.0f, 0.6f, a * 0.45f));
    if (f.strobe > 0) c = c.interpolatedWith (toColour (f.strobeCol), f.strobe * 0.4f * amount);
    if (f.blinder > 0) c = c.interpolatedWith (Colour (255, 236, 200), f.blinder * 0.2f * amount);
    return c;
}

// ---------------------------------------------------------------- render
void VenueView::paint (Graphics& g)
{
    const int quality = jlimit (0, 2, roundToInt (proc.param (vv::Quality)));
    // render resolution: the quality setting's, lowered automatically if frames take too long
    const float budget = 600.0f / (float) kQuality[quality].fps;   // ms: leave the host's UI most of the frame
    if (renderMs > budget) adaptiveRes = std::max (0.45f, adaptiveRes * 0.9f);
    else if (renderMs < budget * 0.5f) adaptiveRes = std::min (1.0f, adaptiveRes * 1.03f);
    const float res = kQuality[quality].res * (useForcedInput ? 1.0f : adaptiveRes);
    const int w = jmax (32, roundToInt (getWidth() * res)), h = jmax (32, roundToInt (getHeight() * res));
    if (frame.getWidth() != w || frame.getHeight() != h) frame = Image (Image::RGB, w, h, false);
    const double t0 = Time::getMillisecondCounterHiRes();
    {
        Graphics fg (frame);
        render (fg, w, h);
    }
    renderMs = Time::getMillisecondCounterHiRes() - t0;
    g.setImageResamplingQuality (Graphics::mediumResamplingQuality);
    g.drawImage (frame, getLocalBounds().toFloat());
}

void VenueView::render (Graphics& g, int w, int h)
{
    rebuildIfNeeded();
    W = w; H = h;
    const auto& f = show.frame();
    const int view = jlimit (0, vv::kNumViews - 1, roundToInt (proc.param (vv::View)));
    const float drift = proc.param (vv::Drift);
    const double yaw = proc.param (vv::Yaw) + drift * 28.0 * std::sin (f.time * 0.13);
    const double pitch = proc.param (vv::Pitch) + drift * 6.0 * std::sin (f.time * 0.21);
    cam = vv::cameraFor (room, view, yaw, pitch, proc.param (vv::Fov));
    // head bob: you're dancing too
    const float hb = proc.param (vv::HeadBob) * (0.3f + 0.7f * f.musicLevel);
    const double beatFrac = f.beatPos - std::floor (f.beatPos);
    cam.pos.z += hb * 0.07 * std::sin (beatFrac * vv::kPiV);
    cam.pos.x += hb * 0.04 * std::sin (f.beatPos * vv::kPiV);
    cam.pitchDeg += hb * 1.2 * std::sin (beatFrac * vv::kPiV);

    drawSky (g);
    drawRoom (g);
    drawScenery (g);
    drawStage (g);
    drawLedWall (g);
    drawMirrorBall (g);
    drawWashes (g);
    drawBeams (g);
    drawLasers (g);
    drawCrowd (g);
    drawFog (g);
    drawEffects (g);
    drawHud (g);
}

void VenueView::drawSky (Graphics& g)
{
    const auto& v = *room.v;
    const auto& f = show.frame();
    if (! v.outdoor) { g.fillAll (Colour (6, 6, 9)); return; }
    // horizon line: a far point straight ahead at ground level
    const Vec3 fh { std::sin (cam.yawDeg * kDeg), -std::cos (cam.yawDeg * kDeg), 0 };
    Point<float> hp; float d;
    float hy = (float) H * 0.5f;
    if (proj (cam.pos + fh * 5000.0 - Vec3 { 0, 0, cam.pos.z }, hp, d)) hy = hp.y;
    Colour top (4, 6, 18), horizon (24, 22, 48);
    if (v.style == vv::Style::Beach) { top = Colour (10, 8, 30); horizon = Colour (80, 36, 60); }
    if (v.style == vv::Style::Forest) { top = Colour (2, 4, 10); horizon = Colour (14, 18, 30); }
    g.setGradientFill (ColourGradient (top, 0, std::min (0.0f, hy - H), horizon, 0, hy, false));
    g.fillAll();
    // stars
    for (size_t i = 0; i < stars.size(); ++i)
    {
        Point<float> sp;
        if (! proj (cam.pos + stars[i] * 2000.0, sp, d)) continue;
        if (sp.y > hy) continue;
        const float tw = 0.5f + 0.5f * (float) std::sin (f.time * (1.0 + (i % 7)) + i);
        g.setColour (Colours::white.withAlpha (0.25f + 0.5f * tw * (1.0f - f.ambientLevel * 0.5f)));
        const float s = (i % 11 == 0) ? 2.2f : 1.2f;
        g.fillRect (sp.x, sp.y, s * W / 900.0f + 0.6f, s * W / 900.0f + 0.6f);
    }
    // the moon
    if (v.style != vv::Style::Festival)
    {
        Point<float> mp;
        if (proj (cam.pos + Vec3 { 0.45, -0.75, 0.35 }.normalised() * 2000.0, mp, d))
        {
            const float rr = (float) (cam.focal (W) * 0.025);
            g.setGradientFill (ColourGradient (Colour (255, 250, 230).withAlpha (0.35f), mp.x, mp.y, Colours::transparentBlack, mp.x + rr * 5, mp.y, true));
            g.fillEllipse (mp.x - rr * 5, mp.y - rr * 5, rr * 10, rr * 10);
            g.setColour (Colour (250, 246, 226));
            g.fillEllipse (mp.x - rr, mp.y - rr, rr * 2, rr * 2);
        }
    }
    // ground below the horizon
    g.setColour (Colour (6, 8, 6));
    g.fillRect (0.0f, hy, (float) W, (float) H - hy + 1);
}

void VenueView::drawRoom (Graphics& g)
{
    const auto& v = *room.v;
    const auto s = surfacesFor (v.style);
    const double xa = -room.W * 0.5, xb = room.W * 0.5, ya = room.stageBackY, yb = room.D, zt = room.H;
    if (v.outdoor)
    {
        const double far = 3000;
        fillPoly (g, { { -far, ya - 60, 0 }, { far, ya - 60, 0 }, { far, far, 0 }, { -far, far, 0 } }, lit (s.floor, 0.5f));
        if (v.style == vv::Style::Beach)
        {
            // the sea beyond the sand, with the moon on it
            fillPoly (g, { { -far, yb + 25, 0.02 }, { far, yb + 25, 0.02 }, { far, far, 0.02 }, { -far, far, 0.02 } }, Colour (10, 18, 40));
            const auto& f = show.frame();
            for (int k = 0; k < 40; ++k)
            {
                const double y = yb + 30 + k * k * 1.2;
                const double x = 0.45 / 0.75 * (y - cam.pos.y) * -1 + cam.pos.x;
                Point<float> p; float d;
                if (proj ({ x + std::sin (f.time * 0.7 + k) * 2.0, y, 0.03 }, p, d))
                {
                    g.setColour (Colour (240, 230, 200).withAlpha (0.25f + 0.2f * (float) std::sin (f.time * 2 + k * 1.3)));
                    const float wdt = (float) (cam.focal (W) * 3.0 / d) + 1.0f;
                    g.fillRect (p.x - wdt, p.y, wdt * 2, 1.2f);
                }
            }
        }
        // a little perspective grid on the ground for depth
        g.setColour (Colours::white.withAlpha (0.025f));
        for (double y = 0; y < yb * 1.2; y += std::max (4.0, yb / 20)) drawLine3 (g, { xa * 1.3, y, 0.01 }, { xb * 1.3, y, 0.01 }, Colours::white.withAlpha (0.03f), 0.05f);
        return;
    }
    const Colour wall = lit (s.wall), floor = lit (s.floor, 0.8f), ceil = lit (s.ceiling, 0.6f);
    const bool vault = v.style == vv::Style::Arches;
    const double wallTop = vault ? room.H * 0.45 : zt;
    fillPoly (g, { { xa, ya, 0 }, { xb, ya, 0 }, { xb, yb, 0 }, { xa, yb, 0 } }, floor);
    // floor grid
    const double step = room.W > 40 ? 5.0 : 2.0;
    for (double y = std::ceil (ya / step) * step; y <= yb; y += step) drawLine3 (g, { xa, y, 0.01 }, { xb, y, 0.01 }, Colours::white.withAlpha (0.035f), 0.03f);
    for (double x = std::ceil (xa / step) * step; x <= xb; x += step) drawLine3 (g, { x, ya, 0.01 }, { x, yb, 0.01 }, Colours::white.withAlpha (0.035f), 0.03f);
    fillPoly (g, { { xa, ya, 0 }, { xa, yb, 0 }, { xa, yb, wallTop }, { xa, ya, wallTop } }, wall, shade (wall, 0.55f));
    fillPoly (g, { { xb, ya, 0 }, { xb, ya, wallTop }, { xb, yb, wallTop }, { xb, yb, 0 } }, wall, shade (wall, 0.55f));
    fillPoly (g, { { xa, yb, 0 }, { xa, yb, zt }, { xb, yb, zt }, { xb, yb, 0 } }, shade (wall, 0.9f), shade (wall, 0.5f));
    fillPoly (g, { { xa, ya, 0 }, { xb, ya, 0 }, { xb, ya, zt }, { xa, ya, zt } }, shade (wall, 0.8f), shade (wall, 0.45f));
    if (! vault)
        fillPoly (g, { { xa, ya, zt }, { xb, ya, zt }, { xb, yb, zt }, { xa, yb, zt } }, ceil);
    else
    {
        // barrel vault: brick ribs every few metres
        const int segs = 10;
        const double rz = room.H - wallTop;
        for (int k = 0; k < segs; ++k)
        {
            const double a0 = vv::kPiV * k / segs, a1 = vv::kPiV * (k + 1) / segs;
            const Vec3 p0 { -std::cos (a0) * room.W * 0.5, 0, wallTop + std::sin (a0) * rz }, p1 { -std::cos (a1) * room.W * 0.5, 0, wallTop + std::sin (a1) * rz };
            fillPoly (g, { { p0.x, ya, p0.z }, { p1.x, ya, p1.z }, { p1.x, yb, p1.z }, { p0.x, yb, p0.z } }, shade (ceil, 0.8f + 0.25f * (float) std::sin (a0 + 0.15)));
        }
        for (double y = 2; y < yb; y += 6)
            for (int k = 0; k < segs; ++k)
            {
                const double a0 = vv::kPiV * k / segs, a1 = vv::kPiV * (k + 1) / segs;
                drawLine3 (g, { -std::cos (a0) * room.W * 0.5, y, wallTop + std::sin (a0) * rz }, { -std::cos (a1) * room.W * 0.5, y, wallTop + std::sin (a1) * rz }, shade (wall, 0.6f), 0.35f);
            }
    }
}

void VenueView::drawScenery (Graphics& g)
{
    const auto& v = *room.v;
    const auto& f = show.frame();
    const auto s = surfacesFor (v.style);
    const double hw = room.W * 0.5;
    switch (v.style)
    {
        case vv::Style::Club:
            for (double x : { -hw * 0.55, hw * 0.35 }) drawLine3 (g, { x, room.stageBackY, room.H - 0.25 }, { x, room.D, room.H - 0.25 }, lit (Colour (60, 60, 64)), 0.25f);
            fillBox (g, { hw * 0.4, room.D * 0.55, 0 }, { hw * 0.4 + 0.5, room.D * 0.55 + 0.5, room.H }, lit (s.wall));
            break;
        case vv::Style::Warehouse:
            for (double y = room.D - 2; y > 4; y -= 12)
                for (double x : { -room.W * 0.28, room.W * 0.28 })
                    fillBox (g, { x - 0.3, y - 0.3, 0 }, { x + 0.3, y + 0.3, room.H }, lit (Colour (90, 88, 84)));
            for (double y = room.stageBackY; y < room.D; y += 6) drawLine3 (g, { -hw, y, room.H - 0.3 }, { hw, y, room.H - 0.3 }, lit (Colour (50, 50, 55)), 0.35f);
            for (double y = 6; y < room.D; y += 10)
                for (double x : { -hw + 0.02, hw - 0.02 })
                    fillPoly (g, { { x, y, room.H * 0.65 }, { x, y + 5, room.H * 0.65 }, { x, y + 5, room.H * 0.85 }, { x, y, room.H * 0.85 } }, Colour (30, 40, 70).withAlpha (0.8f));
            break;
        case vv::Style::Superclub:
        case vv::Style::Hall:
        {
            const double bz = v.upHighZ * std::min (1.0, room.size);
            const double depth = 3.0;
            const Colour bc = lit (s.wall.brighter (0.1f));
            fillBox (g, { -hw, room.D - depth, bz - 0.4 }, { hw, room.D, bz }, bc);
            if (v.style == vv::Style::Superclub)
            {
                fillBox (g, { -hw, room.D * 0.3, bz - 0.4 }, { -hw + depth, room.D - depth, bz }, bc);
                fillBox (g, { hw - depth, room.D * 0.3, bz - 0.4 }, { hw, room.D - depth, bz }, bc);
                const Colour strip = toColour (f.palette[1], 0.9f);
                drawLine3 (g, { -hw + depth, room.D * 0.3, bz - 0.1 }, { -hw + depth, room.D - depth, bz - 0.1 }, strip, 0.08f);
                drawLine3 (g, { hw - depth, room.D * 0.3, bz - 0.1 }, { hw - depth, room.D - depth, bz - 0.1 }, strip, 0.08f);
                drawLine3 (g, { -hw + depth, room.D - depth, bz - 0.1 }, { hw - depth, room.D - depth, bz - 0.1 }, strip, 0.08f);
            }
            else
            {
                const double sw = std::min (v.stageWidth * std::sqrt (room.size), room.W) * 0.5 + 0.5;
                fillBox (g, { -hw, -0.4, 0 }, { -sw, 0.0, room.H }, lit (s.wall, 0.8f), 0.9f);
                fillBox (g, { sw, -0.4, 0 }, { hw, 0.0, room.H }, lit (s.wall, 0.8f), 0.9f);
                fillBox (g, { -sw, -0.4, room.H * 0.82 }, { sw, 0.0, room.H }, lit (s.wall, 0.8f), 0.9f);
            }
            break;
        }
        case vv::Style::Arena:
        {
            // tiered seating up the side walls, with the roof truss grid above
            for (int side : { -1, 1 })
            {
                const double x0 = side * (hw - 14.0), x1 = side * hw;
                fillPoly (g, { { x0, 0, 0 }, { x0, room.D, 0 }, { x1, room.D, 12 * room.size }, { x1, 0, 12 * room.size } }, lit (Colour (34, 30, 40)));
                for (int k = 1; k < 10; ++k)
                {
                    const double fr = k / 10.0;
                    drawLine3 (g, { x0 + (x1 - x0) * fr, 0, 12 * room.size * fr }, { x0 + (x1 - x0) * fr, room.D, 12 * room.size * fr }, Colour (60, 60, 70).withAlpha (0.5f), 0.15f);
                }
            }
            for (double y = 0; y < room.D; y += 12) drawLine3 (g, { -hw, y, room.H - 1 }, { hw, y, room.H - 1 }, lit (Colour (70, 70, 80)), 0.5f);
            break;
        }
        case vv::Style::Cathedral:
        {
            const double px = room.W * 0.32;
            double prevY = -1;
            for (double y = 2.0; y < room.D - 2; y += 7.5)
            {
                for (int side : { -1, 1 })
                {
                    fillBox (g, { side * px - 0.7, y - 0.7, 0 }, { side * px + 0.7, y + 0.7, room.H * 0.62 }, lit (s.wall.brighter (0.15f)));
                    // stained glass between pillars
                    if (prevY > 0)
                    {
                        const double wx = side * (hw - 0.02);
                        const auto& c = f.palette[(size_t) ((int) (y / 7.5) & 3)];
                        const Colour glass = Colour::fromFloatRGBA (0.25f + 0.5f * c.r, 0.2f + 0.4f * c.g, 0.3f + 0.6f * c.b, 0.85f);
                        fillPoly (g, { { wx, prevY + 2, room.H * 0.35 }, { wx, y - 2, room.H * 0.35 }, { wx, y - 2, room.H * 0.62 }, { wx, prevY + 2, room.H * 0.62 } }, glass);
                    }
                    if (prevY > 0)
                    {
                        // a pointed arch between this pillar and the last
                        Vec3 last { side * px, prevY, room.H * 0.62 };
                        for (int k = 1; k <= 8; ++k)
                        {
                            const double t = k / 8.0;
                            const Vec3 p { side * px, prevY + (y - prevY) * t, room.H * 0.62 + std::sin (t * vv::kPiV) * room.H * 0.18 };
                            drawLine3 (g, last, p, lit (s.wall.brighter (0.1f)), 0.5f);
                            last = p;
                        }
                    }
                }
                prevY = y;
            }
            // rose window over the altar
            const Vec3 c { 0, room.stageBackY + 0.03, room.H * 0.72 };
            const double rr = std::min (5.0, room.W * 0.15);
            for (int k = 0; k < 12; ++k)
            {
                const double a0 = k * vv::kPiV / 6, a1 = (k + 1) * vv::kPiV / 6;
                const auto& pc = f.palette[(size_t) (k & 3)];
                fillPoly (g, { c, { c.x + std::cos (a0) * rr, c.y, c.z + std::sin (a0) * rr }, { c.x + std::cos (a1) * rr, c.y, c.z + std::sin (a1) * rr } },
                          Colour::fromFloatRGBA (0.3f + 0.6f * pc.r, 0.25f + 0.5f * pc.g, 0.3f + 0.6f * pc.b, 0.9f));
            }
            break;
        }
        case vv::Style::Arches:
            break;
        case vv::Style::Festival:
        {
            for (const auto& t : trees)
            {
                fillPoly (g, { { t.x - t.z * 0.6, t.y, 0 }, { t.x + t.z * 0.6, t.y, 0 }, { t.x, t.y, t.z } }, Colour (4, 8, 6));
            }
            // delay towers
            for (int side : { -1, 1 })
            {
                const Vec3 b { side * room.W * 0.16, room.D * 0.45, 0 };
                for (int k = 0; k < 4; ++k)
                {
                    const double dx = (k & 1) ? 1.0 : -1.0, dy = (k & 2) ? 1.0 : -1.0;
                    drawLine3 (g, { b.x + dx, b.y + dy, 0 }, { b.x + dx, b.y + dy, 14 }, lit (Colour (80, 80, 90)), 0.15f);
                }
                fillBox (g, { b.x - 0.7, b.y - 0.6, 10 }, { b.x + 0.7, b.y + 0.6, 13.5 }, Colour (16, 16, 18));
            }
            break;
        }
        case vv::Style::Forest:
        {
            std::vector<const Vec3*> order;
            for (const auto& t : trees) order.push_back (&t);
            std::sort (order.begin(), order.end(), [this] (const Vec3* a, const Vec3* b) { return (*a - cam.pos).length() > (*b - cam.pos).length(); });
            for (const auto* t : order)
            {
                const Colour c = lit (Colour (12, 20, 12), 0.6f);
                for (int k = 0; k < 3; ++k)
                {
                    const double base = t->z * (0.15 + 0.25 * k), top = t->z * (0.55 + 0.22 * k), wdt = t->z * (0.28 - 0.07 * k);
                    const Vec3 side = cam.right() * wdt;
                    fillPoly (g, { Vec3 { t->x, t->y, base } - side, Vec3 { t->x, t->y, base } + side, { t->x, t->y, top } }, shade (c, 0.8f + 0.15f * k));
                }
                drawLine3 (g, { t->x, t->y, 0 }, { t->x, t->y, t->z * 0.2 }, Colour (20, 14, 10), 0.4f);
            }
            // the fire by the bar
            const Vec3 fire { -(room.W * 0.5 - 2.0), room.D * 0.68 + 2.5, 0 };
            Point<float> fp; float d;
            if (proj (fire, fp, d))
            {
                const float rr = (float) (cam.focal (W) * 1.6 / d);
                const float flick = 0.8f + 0.2f * (float) std::sin (f.time * 17) * (float) std::sin (f.time * 7.3);
                g.setGradientFill (ColourGradient (Colour (255, 150, 40).withAlpha (0.55f * flick), fp.x, fp.y - rr * 0.4f, Colours::transparentBlack, fp.x, fp.y - rr * 2.5f, true));
                g.fillEllipse (fp.x - rr * 2.5f, fp.y - rr * 2.9f, rr * 5, rr * 5);
                g.setColour (Colour (255, 200, 80).withAlpha (0.9f));
                g.fillEllipse (fp.x - rr * 0.25f, fp.y - rr * 0.8f * flick, rr * 0.5f, rr * 0.8f * flick);
            }
            break;
        }
        case vv::Style::Beach:
        {
            for (const auto& t : trees)
            {
                Vec3 last { t.x, t.y, 0 };
                for (int k = 1; k <= 6; ++k)
                {
                    const double fr = k / 6.0;
                    const Vec3 p { t.x + std::sin (fr * 1.4) * 1.2 * (t.x > 0 ? -1 : 1), t.y, t.z * fr };
                    drawLine3 (g, last, p, Colour (20, 16, 12), 0.35f);
                    last = p;
                }
                for (int k = 0; k < 6; ++k)
                {
                    const double a = k * vv::kPiV / 3 + 0.3;
                    drawLine3 (g, last, last + Vec3 { std::cos (a) * 2.5, std::sin (a) * 1.0, -1.0 - 0.4 * (k & 1) }, Colour (10, 22, 12), 0.25f);
                }
            }
            break;
        }
    }

    // a bar along the left wall (indoors) or a tent (outdoors)
    const double barY = room.D * 0.68;
    if (! v.outdoor)
    {
        const double x0 = -hw, x1 = -hw + 1.6;
        fillBox (g, { x0, barY - 3.2, 0 }, { x1, barY + 3.2, 1.1 }, lit (Colour (60, 40, 30)));
        for (int k = 0; k < 10; ++k)
        {
            const double y = barY - 3 + k * 0.65;
            drawLine3 (g, { -hw + 0.05, y, 1.6 }, { -hw + 0.05, y, 1.95 }, Colour::fromHSV (hashf ((unsigned) k) , 0.7f, 0.8f, 0.9f), 0.08f);
        }
        drawLine3 (g, { -hw + 0.05, barY - 3.2, 2.2 }, { -hw + 0.05, barY + 3.2, 2.2 }, Colour (255, 180, 90).withAlpha (0.8f), 0.05f);
    }
    else
    {
        const Vec3 b { -(room.W * 0.5 - 4.0), barY, 0 };
        fillBox (g, { b.x - 3, b.y - 4, 0 }, { b.x + 3, b.y + 4, 3.0 }, lit (Colour (70, 60, 50), 0.5f));
        fillPoly (g, { { b.x - 3.5, b.y - 4.5, 3.0 }, { b.x + 3.5, b.y - 4.5, 3.0 }, { b.x, b.y - 4.5, 4.5 } }, lit (Colour (120, 100, 70), 0.5f));
        drawLine3 (g, { b.x - 3, b.y - 4.05, 2.6 }, { b.x + 3, b.y - 4.05, 2.6 }, Colour (255, 190, 100), 0.06f);
    }
}

void VenueView::drawStage (Graphics& g)
{
    const auto& v = *room.v;
    const auto& f = show.frame();
    const int view = jlimit (0, vv::kNumViews - 1, roundToInt (proc.param (vv::View)));
    const double sw = std::min (v.stageWidth * std::sqrt (room.size), room.W) * 0.5;
    const double sh = std::max (0.05, v.stageHeight), by = room.stageBackY;

    // outdoor stage structure: roof and wings
    if (v.outdoor && v.style == vv::Style::Festival)
    {
        const double roofZ = show.trussHeight() + 3.0;
        fillBox (g, { -sw - 3, by - 1, 0 }, { -sw - 1.5, 0.5, roofZ }, lit (Colour (30, 30, 36)));
        fillBox (g, { sw + 1.5, by - 1, 0 }, { sw + 3, 0.5, roofZ }, lit (Colour (30, 30, 36)));
        fillBox (g, { -sw - 3, by - 1, roofZ }, { sw + 3, 0.5, roofZ + 1.5 }, lit (Colour (26, 26, 32)));
        fillPoly (g, { { -sw - 1.5, by - 0.9, 0 }, { sw + 1.5, by - 0.9, 0 }, { sw + 1.5, by - 0.9, roofZ }, { -sw - 1.5, by - 0.9, roofZ } }, Colour (8, 8, 12));
        // side screens show the LED wall
    }
    else if (v.outdoor)
    {
        // a canopy over the rig / beach stage
        const double roofZ = sh + 4.5;
        for (int side : { -1, 1 }) drawLine3 (g, { side * (sw + 0.5), by, 0 }, { side * (sw + 0.5), by, roofZ }, Colour (40, 40, 44), 0.12f);
        fillPoly (g, { { -sw - 1, by - 0.5, roofZ }, { sw + 1, by - 0.5, roofZ }, { sw + 1, 1.0, roofZ - 0.8 }, { -sw - 1, 1.0, roofZ - 0.8 } }, lit (Colour (40, 36, 50), 0.6f));
    }

    // the deck
    if (v.stageHeight > 0.05) fillBox (g, { -sw, by, 0 }, { sw, 0, sh }, lit (Colour (28, 28, 32)));
    else fillPoly (g, { { -sw, by, 0.02 }, { sw, by, 0.02 }, { sw, 0, 0.02 }, { -sw, 0, 0.02 } }, lit (Colour (30, 26, 24), 0.7f));

    // truss with posts
    const double tz = show.trussHeight();
    const Colour metal = lit (Colour (110, 110, 118), 0.7f);
    drawLine3 (g, { -sw * 1.1, -0.7, tz + 0.2 }, { sw * 1.1, -0.7, tz + 0.2 }, metal, 0.18f);
    drawLine3 (g, { -sw * 1.1, -0.7, tz - 0.2 }, { sw * 1.1, -0.7, tz - 0.2 }, metal, 0.12f);
    if (! v.outdoor || v.style != vv::Style::Festival)
        for (double x : { -sw * 1.1, sw * 1.1 }) drawLine3 (g, { x, -0.7, 0 }, { x, -0.7, tz + 0.2 }, metal, 0.18f);

    // PA: ground stacks or flown line arrays
    for (int sp = 0; sp < 2; ++sp)
    {
        const Vec3 s = room.speaker[sp];
        const Colour box (14, 14, 16);
        if (v.pa.height < 4.0)
        {
            const double wdt = v.style == vv::Style::Forest ? 2.4 : 1.2;
            fillBox (g, { s.x - wdt * 0.5, s.y - 0.5, 0 }, { s.x + wdt * 0.5, s.y + 0.5, s.z + 0.9 }, box, 1.2f);
            // grilles
            for (double z = 0.4; z < s.z + 0.8; z += 0.55)
            {
                Point<float> p; float d;
                if (proj ({ s.x, s.y + 0.51, z }, p, d))
                {
                    const float rr = (float) (cam.focal (W) * 0.2 / d);
                    g.setColour (Colour (40, 40, 44).interpolatedWith (toColour (f.ambient), 0.2f * f.ambientLevel));
                    g.fillEllipse (p.x - rr, p.y - rr, rr * 2, rr * 2);
                    const float pump = f.pulse * 0.25f;
                    g.setColour (Colour (6, 6, 8));
                    g.fillEllipse (p.x - rr * (0.6f + pump), p.y - rr * (0.6f + pump), rr * (1.2f + 2 * pump), rr * (1.2f + 2 * pump));
                }
            }
        }
        else
        {
            for (int k = 0; k < 10; ++k)
            {
                const double z = s.z + 1.8 - k * 0.38, lean = k * k * 0.006;
                fillBox (g, { s.x - 0.55, s.y - 0.3 + lean, z - 0.34 }, { s.x + 0.55, s.y + 0.3 + lean, z }, box, 1.1f);
            }
            drawLine3 (g, { s.x, s.y, s.z + 1.8 }, { s.x, s.y, v.outdoor ? tz + 2.5 : room.H }, Colour (60, 60, 60), 0.03f);
            // subs on the floor in front of the stage
            for (int k = 0; k < 3; ++k)
            {
                const double x = s.x * (0.35 + 0.22 * k);
                fillBox (g, { x - 0.6, 0.05, 0 }, { x + 0.6, 0.9, 0.7 }, box);
            }
        }
    }

    // DJ booth and the DJ
    const double boothY = by * 0.45;
    if (view != 4)
    {
        Person dj {};
        dj.pos = { 0, boothY - 0.1, sh };
        dj.height = 1.8f; dj.phase = 0.3f; dj.style = 0.95f; dj.shirt = 0.2f;
        Point<float> feet, head; float d1, d2;
        const double bounce = 0.05 * std::abs (std::sin (f.beatPos * vv::kPiV));
        if (proj (dj.pos + Vec3 { 0, 0, bounce }, feet, d1) && proj (dj.pos + Vec3 { 0, 0, bounce + dj.height }, head, d2))
            drawPerson (g, dj, feet, feet.y - head.y, d1);
    }
    fillBox (g, { -1.3, boothY + 0.35, sh }, { 1.3, boothY + 1.0, sh + 1.05 }, lit (Colour (24, 24, 30)));
    // the decks' lights
    for (int k = 0; k < 4; ++k)
    {
        Point<float> p; float d;
        if (proj ({ -0.9 + k * 0.6, boothY + 0.6, sh + 1.07 }, p, d))
        {
            const float rr = (float) jlimit (1.0, 20.0, cam.focal (W) * 0.06 / d);
            g.setColour ((k & 1 ? Colour (80, 200, 255) : Colour (255, 120, 40)).withAlpha (0.9f));
            g.fillEllipse (p.x - rr, p.y - rr * 0.5f, rr * 2, rr);
        }
    }
}

void VenueView::renderLedImage()
{
    const auto& f = show.frame();
    if (ledImg.isNull()) ledImg = Image (Image::RGB, 320, 160, true);
    Graphics g (ledImg);
    g.fillAll (Colours::black);
    const float L = f.ledLevel;
    if (f.ledMode == 0 || L <= 0.001f) return;
    const float w = 320, h = 160;
    auto pc = [&] (int k, float a = 1.0f) { return toColour (f.palette[(size_t) (k & 3)] * L, a); };
    switch (f.ledMode)
    {
        case 1:
            for (int b = 0; b < 16; ++b)
            {
                const float v = jlimit (0.02f, 1.0f, f.spectrum[b]);
                const float bw = w / 16.0f;
                for (int seg = 0; seg < (int) (v * 12); ++seg)
                {
                    g.setColour (pc (b / 4 + (seg > 8 ? 1 : 0)));
                    g.fillRect (b * bw + 2, h - (seg + 1) * (h / 12.5f), bw - 4, h / 12.5f - 2);
                }
            }
            break;
        case 2:
            for (int k = 0; k < 12; ++k)
            {
                const float t = (float) std::fmod (f.time * 0.4 + k / 12.0, 1.0);
                const float s = t * t;
                g.setColour (pc (k, 0.3f + 0.7f * t));
                g.drawRect (w * 0.5f - s * w * 0.55f, h * 0.5f - s * h * 0.55f, s * w * 1.1f, s * h * 1.1f, 1.0f + 6.0f * s);
            }
            break;
        case 3:
            for (int k = 0; k < 12; ++k)
            {
                const float a0 = (float) (f.time * 0.5 + k * vv::kPiV / 6), r = w * (0.4f + 0.3f * f.pulse);
                Path p;
                p.startNewSubPath (w * 0.5f, h * 0.5f);
                p.lineTo (w * 0.5f + r * std::cos (a0), h * 0.5f + r * std::sin (a0));
                p.lineTo (w * 0.5f + r * 0.6f * std::cos (a0 + 0.35f), h * 0.5f + r * 0.6f * std::sin (a0 + 0.35f));
                p.closeSubPath();
                g.setColour (pc (k, 0.75f));
                g.fillPath (p);
            }
            break;
        case 4:
        {
            const unsigned beat = (unsigned) std::floor (f.beatPos * 2);
            for (int y = 0; y < 8; ++y)
                for (int x = 0; x < 16; ++x)
                    if (hashf (beat * 131u + (unsigned) (y * 16 + x)) < 0.25f + 0.5f * f.pulse)
                    {
                        g.setColour (pc (x + y, 0.9f));
                        g.fillRect (x * w / 16 + 2, y * h / 8 + 2, w / 16 - 4, h / 8 - 4);
                    }
            break;
        }
        case 5:
        default:
        {
            Path p;
            for (int k = 0; k < 64; ++k)
            {
                const float x = k * w / 63.0f, y = h * 0.5f - jlimit (-1.0f, 1.0f, f.wave[k] * 2.5f) * h * 0.45f;
                if (k == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
            }
            g.setColour (pc (0, 0.25f)); g.strokePath (p, PathStrokeType (9.0f));
            g.setColour (pc (1, 0.6f)); g.strokePath (p, PathStrokeType (4.0f));
            g.setColour (Colours::white.withAlpha (0.8f * L)); g.strokePath (p, PathStrokeType (1.5f));
            break;
        }
    }
}

void VenueView::drawLedWall (Graphics& g)
{
    const auto& v = *room.v;
    const auto& f = show.frame();
    const double sw = std::min (v.stageWidth * std::sqrt (room.size), room.W) * 0.48;
    const double z0 = v.stageHeight + 0.6;
    const double z1 = v.outdoor ? z0 + std::min (12.0, sw * 0.6) : std::min (room.H - 0.6, z0 + sw * 0.55);
    const double y = room.stageBackY + 0.06;
    renderLedImage();
    auto place = [&] (Vec3 tl, Vec3 tr, Vec3 bl)
    {
        Point<float> a, b, c; float d1, d2, d3;
        if (proj (tl, a, d1) && proj (tr, b, d2) && proj (bl, c, d3))
        {
            g.setColour (Colour (6, 6, 8));
            Path frameP;
            const auto dd = b + (c - a);
            frameP.startNewSubPath (a); frameP.lineTo (b); frameP.lineTo (dd); frameP.lineTo (c); frameP.closeSubPath();
            g.fillPath (frameP);
            if (f.ledMode > 0)
            {
                g.setOpacity (1.0f);
                g.drawImageTransformed (ledImg, AffineTransform::fromTargetPoints (0.0f, 0.0f, a.x, a.y, 320.0f, 0.0f, b.x, b.y, 0.0f, 160.0f, c.x, c.y));
            }
        }
        else if (f.ledMode > 0) fillPoly (g, { tl, tr, tr + (bl - tl), bl }, toColour (f.palette[0], 0.6f * f.ledLevel));
    };
    place ({ -sw, y, z1 }, { sw, y, z1 }, { -sw, y, z0 });
    if (v.style == vv::Style::Festival || v.style == vv::Style::Arena)
        for (int side : { -1, 1 })
        {
            const double x = side * (sw + (v.style == vv::Style::Festival ? 8.0 : 6.0));
            place ({ x - 4, -0.5, z1 - 1 }, { x + 4, -0.5, z1 - 1 }, { x - 4, -0.5, z1 - 5.5 });
        }
}

void VenueView::drawWashes (Graphics& g)
{
    const auto& f = show.frame();
    const double sh = room.v->stageHeight;
    for (const auto& w : f.washes)
    {
        if (w.level < 0.01f) continue;
        Point<float> p, q; float d, dq;
        if (proj (w.pos, p, d))
        {
            const float rr = (float) jlimit (2.0, 60.0, cam.focal (W) * 0.35 / d);
            g.setGradientFill (ColourGradient (toColour (w.col, w.level), p.x, p.y, toColour (w.col, 0.0f), p.x + rr * 2.5f, p.y, true));
            g.fillEllipse (p.x - rr * 2.5f, p.y - rr * 2.5f, rr * 5, rr * 5);
        }
        // a pool of light on the stage floor
        if (proj ({ w.pos.x, room.stageBackY * 0.5, sh + 0.01 }, q, dq))
        {
            const float rr = (float) jlimit (2.0, 400.0, cam.focal (W) * 1.8 / dq);
            g.setGradientFill (ColourGradient (toColour (w.col, w.level * 0.35f), q.x, q.y, toColour (w.col, 0.0f), q.x + rr, q.y, true));
            g.fillEllipse (q.x - rr, q.y - rr * 0.35f, rr * 2, rr * 0.7f);
        }
    }
}

void VenueView::drawMirrorBall (Graphics& g)
{
    const auto& f = show.frame();
    if (f.mirrorBall < 0.01f || room.v->outdoor) return;
    const Vec3 ball { 0, room.D * 0.35, room.H - std::min (1.2, room.H * 0.25) };
    const double ca = std::cos (f.mirrorAngle), sa = std::sin (f.mirrorAngle);
    for (size_t i = 0; i < mirrorDirs.size(); ++i)
    {
        const Vec3& d0 = mirrorDirs[i];
        const Vec3 d { d0.x * ca - d0.y * sa, d0.x * sa + d0.y * ca, d0.z };
        const double L = show.rayLength (ball, d);
        Point<float> p; float dep;
        if (! proj (ball + d * L, p, dep)) continue;
        const float rr = (float) jlimit (0.6, 6.0, cam.focal (W) * 0.08 / dep);
        g.setColour (Colours::white.interpolatedWith (toColour (f.palette[i & 3]), 0.3f).withAlpha (0.65f * f.mirrorBall));
        g.fillEllipse (p.x - rr, p.y - rr, rr * 2, rr * 2);
    }
    Point<float> bp; float bd;
    if (proj (ball, bp, bd))
    {
        const float rr = (float) (cam.focal (W) * 0.45 / bd);
        g.setGradientFill (ColourGradient (Colours::white, bp.x - rr * 0.3f, bp.y - rr * 0.3f, Colour (60, 60, 70), bp.x + rr, bp.y + rr, true));
        g.fillEllipse (bp.x - rr, bp.y - rr, rr * 2, rr * 2);
        drawLine3 (g, ball, { ball.x, ball.y, room.H }, Colour (80, 80, 80), 0.02f);
    }
}

void VenueView::drawBeams (Graphics& g)
{
    const auto& f = show.frame();
    const float hz = 0.12f + 0.88f * f.haze;
    const double focal = cam.focal (W);
    for (const auto& hd : f.heads)
    {
        if (hd.alpha < 0.01f) continue;
        const double fullL = show.rayLength (hd.pos, hd.dir);
        const double L = std::min (fullL, 70.0);
        Vec3 a = hd.pos, b = hd.pos + hd.dir * L;
        const double endR = L * std::tan (hd.spreadDeg * 0.5 * kDeg);
        if (clipSegment (a, b))
        {
            Point<float> pa, pb; float da, db;
            proj (a, pa, da); proj (b, pb, db);
            auto dir = pb - pa;
            const float len = dir.getDistanceFromOrigin();
            if (len > 0.5f)
            {
                const Point<float> perp (-dir.y / len, dir.x / len);
                const float wa = (float) jlimit (0.8, 40.0, focal * 0.12 / da), wb = (float) jlimit (1.0, 2000.0, focal * endR / db);
                Path p;
                p.startNewSubPath (pa + perp * wa); p.lineTo (pb + perp * wb); p.lineTo (pb - perp * wb); p.lineTo (pa - perp * wa); p.closeSubPath();
                const float alpha = hd.alpha * hz * 0.5f * jlimit (0.12f, 1.0f, (float) W * 0.08f / wb);   // a beam sweeping past you is thin air, not a wall
                const auto bright = hd.col + vv::Rgb { 0.25f, 0.25f, 0.25f };
                g.setGradientFill (ColourGradient (toColour (bright, alpha), pa.x, pa.y, toColour (hd.col, 0.0f), pb.x, pb.y, false));
                g.fillPath (p);
                // a brighter core
                Path core;
                core.startNewSubPath (pa + perp * (wa * 0.4f)); core.lineTo (pb + perp * (wb * 0.25f)); core.lineTo (pb - perp * (wb * 0.25f)); core.lineTo (pa - perp * (wa * 0.4f)); core.closeSubPath();
                g.setGradientFill (ColourGradient (toColour (hd.col + vv::Rgb { 0.3f, 0.3f, 0.3f }, alpha * 0.9f), pa.x, pa.y, toColour (hd.col, 0.0f), pb.x, pb.y, false));
                g.fillPath (core);
            }
        }
        // the spot where it lands, with the gobo
        if (fullL <= 70.0)
        {
            Point<float> pe; float de;
            if (proj (hd.pos + hd.dir * fullL, pe, de))
            {
                const float rr = (float) jlimit (1.0, 500.0, focal * endR / de);
                g.setGradientFill (ColourGradient (toColour (hd.col, hd.alpha * 0.55f), pe.x, pe.y, toColour (hd.col, 0.0f), pe.x + rr * 1.3f, pe.y, true));
                g.fillEllipse (pe.x - rr * 1.3f, pe.y - rr * 0.6f, rr * 2.6f, rr * 1.2f);
                if (hd.gobo > 0)
                {
                    const int dots = hd.gobo == 2 ? 5 : (hd.gobo == 4 ? 3 : 7);
                    g.setColour (toColour (hd.col + vv::Rgb { 0.2f, 0.2f, 0.2f }, hd.alpha * 0.7f));
                    for (int k = 0; k < dots; ++k)
                    {
                        const float a = (float) (f.time * 1.5 + k * 2 * vv::kPiV / dots);
                        const float dr = rr * (hd.gobo == 3 ? 0.3f + 0.4f * hashf ((unsigned) k) : 0.55f);
                        g.fillEllipse (pe.x + dr * std::cos (a) - rr * 0.12f, pe.y + dr * 0.45f * std::sin (a) - rr * 0.06f, rr * 0.24f, rr * 0.12f);
                    }
                }
            }
        }
        // the fixture and its lens
        Point<float> pl; float dl;
        if (proj (hd.pos, pl, dl))
        {
            const float rr = (float) jlimit (1.0, 30.0, focal * 0.16 / dl);
            g.setColour (Colour (20, 20, 24));
            g.fillRect (pl.x - rr * 1.2f, pl.y - rr * 1.6f, rr * 2.4f, rr * 1.6f);
            g.setGradientFill (ColourGradient (Colours::white.withAlpha (hd.alpha), pl.x, pl.y, toColour (hd.col, 0.0f), pl.x + rr * 2.2f, pl.y, true));
            g.fillEllipse (pl.x - rr * 2.2f, pl.y - rr * 2.2f, rr * 4.4f, rr * 4.4f);
        }
    }
}

void VenueView::drawLasers (Graphics& g)
{
    const auto& f = show.frame();
    const float hz = 0.25f + 0.75f * f.haze;
    const float scale = (float) W / 900.0f;
    for (const auto& l : f.lasers)
    {
        if (l.alpha < 0.01f) continue;
        Vec3 a = l.origin, b = l.end;
        if (! clipSegment (a, b)) continue;
        Point<float> pa, pb; float da, db;
        proj (a, pa, da); proj (b, pb, db);
        const Line<float> ln (pa, pb);
        g.setColour (toColour (l.col, l.alpha * 0.10f * hz)); g.drawLine (ln, 7.0f * scale);
        g.setColour (toColour (l.col, l.alpha * 0.30f * hz)); g.drawLine (ln, 2.6f * scale);
        g.setColour (toColour (l.col + vv::Rgb { 0.35f, 0.35f, 0.35f }, l.alpha * (0.4f + 0.6f * hz))); g.drawLine (ln, std::max (0.7f, 1.0f * scale));
        // a hot dot where it hits a wall
        if (db > 0)
        {
            const float rr = 2.5f * scale;
            g.setColour (toColour (l.col + vv::Rgb { 0.4f, 0.4f, 0.4f }, l.alpha * 0.8f));
            g.fillEllipse (pb.x - rr, pb.y - rr, rr * 2, rr * 2);
        }
    }
    // laser projector heads
    if (! f.lasers.empty())
    {
        Point<float> p; float d;
        if (proj (show.laserOrigin (0, 1), p, d))
        {
            const float rr = (float) jlimit (1.0, 30.0, cam.focal (W) * 0.2 / d);
            g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.9f), p.x, p.y, toColour (f.lasers[0].col, 0.0f), p.x + rr * 3, p.y, true));
            g.fillEllipse (p.x - rr * 3, p.y - rr * 3, rr * 6, rr * 6);
        }
    }
}

void VenueView::drawCrowd (Graphics& g)
{
    struct Vis { const Person* p; float depth; };
    std::vector<Vis> vis;
    vis.reserve (people.size());
    for (const auto& p : people)
    {
        const Vec3 c = cam.toCamera (p.pos + Vec3 { 0, 0, p.height * 0.5 });
        if (c.z < 2.2 && ! p.onTier) continue;
        if (c.z < 5.0 && std::abs (c.x) < 1.6 && ! p.onTier) continue;   // a gap in front of you so you can see the stage
        const double dx = p.pos.x - cam.pos.x, dy = p.pos.y - cam.pos.y;
        if (dx * dx + dy * dy < 5.0 && ! p.onTier) continue;   // keep a little personal space around the camera
        if (std::abs (c.x) > c.z * 2.5 + 2) continue;           // well outside the view
        vis.push_back ({ &p, (float) c.z });
    }
    std::sort (vis.begin(), vis.end(), [] (const Vis& a, const Vis& b) { return a.depth > b.depth; });
    const auto& f = show.frame();
    const double beatFrac = f.beatPos - std::floor (f.beatPos);
    for (const auto& v : vis)
    {
        const Person& p = *v.p;
        const float energy = f.crowdEnergy * (0.5f + 0.5f * p.style);
        // jumpers leave the floor on the beat, the rest bounce
        const bool jumper = p.style > 0.72f;
        const double phase = beatFrac + p.phase * 0.12;
        const double hop = jumper ? 0.25 * energy * std::max (0.0, std::sin (phase * vv::kPiV * 2.0)) : 0.04 * energy * std::abs (std::sin (phase * vv::kPiV));
        Point<float> feet, head; float d1, d2;
        if (! proj (p.pos + Vec3 { 0, 0, hop }, feet, d1)) continue;
        if (! proj (p.pos + Vec3 { 0, 0, hop + p.height }, head, d2)) continue;
        const float px = feet.y - head.y;
        if (px < 0.8f) continue;
        if (feet.y < -px || head.y > H + px || feet.x < -px || feet.x > W + px) continue;
        drawPerson (g, p, feet, px, d1);
    }
}

void VenueView::drawPerson (Graphics& g, const Person& p, Point<float> feet, float px, float depth)
{
    const auto& f = show.frame();
    const float amb = f.ambientLevel;
    Colour body = Colour (10, 9, 14).interpolatedWith (toColour (f.ambient), 0.12f * amb);
    if (f.strobe > 0) body = body.interpolatedWith (Colour (90, 90, 100), f.strobe * 0.5f);
    if (f.blinder > 0) body = body.interpolatedWith (Colour (60, 54, 48), f.blinder * 0.3f);
    const float fog = jlimit (0.0f, 0.45f, depth / 160.0f) * (0.3f + 0.7f * f.haze);
    body = body.interpolatedWith (Colour (22, 20, 30).interpolatedWith (toColour (f.ambient), 0.25f), fog);
    const float x = feet.x;
    if (px >= 4.0f && px < 11.0f)
    {
        // middle distance: a quick silhouette, arms up if they're up
        const float bounceX = (float) std::sin ((f.beatPos + p.phase) * vv::kPiV) * 0.04f * px;
        g.setColour (body);
        g.fillRect (x - px * 0.11f + bounceX, feet.y - px * 0.8f, px * 0.22f, px * 0.8f);
        g.fillEllipse (x - px * 0.08f + bounceX, feet.y - px, px * 0.16f, px * 0.17f);
        if (p.style < f.handsUp)
        {
            g.fillRect (x - px * 0.16f + bounceX, feet.y - px * 1.12f, px * 0.05f, px * 0.36f);
            g.fillRect (x + px * 0.11f + bounceX, feet.y - px * 1.12f, px * 0.05f, px * 0.36f);
            if (p.phone && p.shirt < f.phones)
            {
                g.setColour (Colours::white.withAlpha (0.9f));
                g.fillRect (x + px * 0.11f + bounceX, feet.y - px * 1.18f, std::max (1.0f, px * 0.06f), std::max (1.0f, px * 0.08f));
            }
        }
        return;
    }
    if (px < 4.0f)
    {
        g.setColour (body);
        g.fillRect (x - px * 0.13f, feet.y - px, px * 0.26f, px);
        if (p.phone && p.shirt < f.phones)
        {
            g.setColour (Colours::white.withAlpha (0.9f));
            g.fillRect (x, feet.y - px * 1.15f, 1.0f, 1.0f);
        }
        return;
    }
    const double t = f.time;
    const double beat = f.beatPos + p.phase;
    const float energy = f.crowdEnergy * (0.5f + 0.5f * p.style);
    const float sway = (float) std::sin (beat * vv::kPiV) * 0.05f * px * (0.3f + energy);
    const float shoulderY = feet.y - px * 0.80f, hipY = feet.y - px * 0.47f;
    const float headR = px * 0.075f;
    const float cx = x + sway;
    // legs
    g.setColour (body);
    const float legW = std::max (1.0f, px * 0.05f);
    g.drawLine (cx - px * 0.05f, hipY, x - px * 0.07f, feet.y, legW);
    g.drawLine (cx + px * 0.05f, hipY, x + px * 0.07f, feet.y, legW);
    // torso and head
    g.fillRoundedRectangle (cx - px * 0.12f, shoulderY - px * 0.02f, px * 0.24f, hipY - shoulderY + px * 0.04f, px * 0.05f);
    if (f.uv > 0.3f && p.shirt > 0.62f)
    {
        g.setColour (Colour (210, 190, 255).withAlpha ((f.uv - 0.3f) * 0.8f));
        g.fillRoundedRectangle (cx - px * 0.10f, shoulderY + px * 0.02f, px * 0.20f, (hipY - shoulderY) * 0.6f, px * 0.04f);
        g.setColour (body);
    }
    const float headX = cx + sway * 0.4f, headY = shoulderY - headR * 1.25f;
    g.fillEllipse (headX - headR, headY - headR, headR * 2, headR * 2);
    // arms
    const float armW = std::max (1.0f, px * 0.035f);
    const bool handsUp = p.style < f.handsUp;
    const bool pump = ! handsUp && p.style > 0.55f && energy > 0.35f;
    for (int side : { -1, 1 })
    {
        const float sx = cx + side * px * 0.11f;
        float hx, hy;
        if (handsUp)
        {
            const float wave = (float) std::sin (t * 2.5 + p.phase * 6 + side) * 0.06f * px;
            hx = sx + side * px * 0.09f + wave; hy = feet.y - px * (1.12f + 0.04f * (float) std::sin (beat * vv::kPiV * 2));
        }
        else if (pump && side == 1)
        {
            const float up = (float) std::abs (std::sin (beat * vv::kPiV));
            hx = sx + px * 0.05f; hy = shoulderY - px * (0.05f + 0.3f * up);
        }
        else
        {
            const float swing = (float) std::sin (beat * vv::kPiV + side) * 0.08f * px * energy;
            hx = sx + side * px * 0.05f + swing; hy = hipY + px * 0.02f;
        }
        const float ex = (sx + hx) * 0.5f + side * px * 0.05f, ey = (shoulderY + hy) * 0.5f;
        g.drawLine (sx, shoulderY + armW * 0.5f, ex, ey, armW);
        g.drawLine (ex, ey, hx, hy, armW);
        if (px > 30) g.fillEllipse (hx - armW * 0.8f, hy - armW * 0.8f, armW * 1.6f, armW * 1.6f);
        if (handsUp && side == 1 && p.phone && p.shirt < f.phones)
        {
            g.setColour (Colours::white.withAlpha (0.85f));
            g.fillRect (hx - px * 0.025f, hy - px * 0.06f, px * 0.05f, px * 0.08f);
            g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.25f), hx, hy, Colours::transparentWhite, hx + px * 0.2f, hy, true));
            g.fillEllipse (hx - px * 0.2f, hy - px * 0.2f, px * 0.4f, px * 0.4f);
            g.setColour (body);
        }
    }
    // rim light from the stage
    if (amb > 0.05f && px > 10)
    {
        g.setColour (toColour (f.ambient, 0.45f * amb * (1.0f - fog)));
        Path rim;
        rim.addCentredArc (headX, headY, headR, headR, 0, -1.2f, 1.2f, true);
        g.strokePath (rim, PathStrokeType (std::max (0.8f, px * 0.008f)));
        g.drawLine (cx - px * 0.10f, shoulderY, cx + px * 0.10f, shoulderY, std::max (0.8f, px * 0.008f));
    }
}

void VenueView::drawFog (Graphics& g)
{
    const auto& f = show.frame();
    Colour fogC;
    switch (f.fogColour)
    {
        case 1: fogC = Colour (220, 220, 230); break;
        case 2: fogC = Colour (150, 180, 255); break;
        case 3: fogC = Colour (190, 140, 255); break;
        default: fogC = Colour (170, 170, 185).interpolatedWith (toColour (f.ambient), 0.6f * f.ambientLevel); break;
    }
    if (f.strobe > 0) fogC = fogC.interpolatedWith (Colours::white, f.strobe * 0.5f);
    // smoke-machine puffs
    for (const auto& pf : f.puffs)
    {
        Point<float> p; float d;
        if (! proj (pf.pos, p, d)) continue;
        const float rr = (float) jlimit (2.0, 2000.0, cam.focal (W) * pf.radius / d);
        g.setGradientFill (ColourGradient (fogC.withAlpha (pf.alpha * 0.55f), p.x, p.y, fogC.withAlpha (0.0f), p.x + rr, p.y, true));
        g.fillEllipse (p.x - rr, p.y - rr * 0.8f, rr * 2, rr * 1.6f);
    }
    // dry ice: a low blanket of mist over the floor, drifting
    if (f.dryIce > 0.01f)
    {
        const double xa = -room.W * 0.5, xb = room.W * 0.5, ya = room.stageBackY, yb = room.v->outdoor ? room.D * 0.7 : room.D;
        for (int k = 0; k < 4; ++k)
        {
            const double z = 0.12 + 0.22 * k + 0.05 * std::sin (f.time * (0.4 + f.fogDrift) + k);
            fillPoly (g, { { xa, ya, z }, { xb, ya, z }, { xb, yb, z }, { xa, yb, z } }, fogC.withAlpha (f.dryIce * (0.16f - 0.03f * k)));
        }
        // rolling clumps
        for (int k = 0; k < 14; ++k)
        {
            const double y = std::fmod (k * 7.3 + f.time * (0.3 + f.fogDrift * 1.5), std::max (4.0, yb - ya)) + ya;
            const Vec3 c { (hashf ((unsigned) k * 7u) - 0.5) * room.W, y, 0.4 };
            Point<float> p; float d;
            if (! proj (c, p, d)) continue;
            const float rr = (float) jlimit (2.0, 3000.0, cam.focal (W) * 2.5 / d);
            g.setGradientFill (ColourGradient (fogC.withAlpha (f.dryIce * 0.3f), p.x, p.y, fogC.withAlpha (0.0f), p.x + rr, p.y, true));
            g.fillEllipse (p.x - rr, p.y - rr * 0.35f, rr * 2, rr * 0.7f);
        }
    }
    // haze: the air itself glows with the show
    if (f.haze > 0.01f)
    {
        g.setColour (shade (fogC, 0.5f).withAlpha (f.haze * (0.02f + 0.06f * f.ambientLevel)));
        g.fillAll();
    }
}

void VenueView::drawEffects (Graphics& g)
{
    const auto& f = show.frame();
    const double focal = cam.focal (W);
    for (const auto& fl : f.flames)
    {
        Point<float> b, t; float d1, d2;
        if (! proj (fl.base, b, d1) || ! proj (fl.base + Vec3 { 0, 0, 3.5 * fl.level }, t, d2)) continue;
        const float wdt = (float) (focal * 0.6 / d1);
        const float hgt = b.y - t.y;
        g.setGradientFill (ColourGradient (Colour (255, 230, 120).withAlpha (fl.level), b.x, b.y, Colour (255, 60, 10).withAlpha (0.0f), b.x, t.y, false));
        g.fillEllipse (b.x - wdt, t.y, wdt * 2, hgt);
        g.setGradientFill (ColourGradient (Colour (255, 120, 40).withAlpha (0.35f * fl.level), b.x, b.y - hgt * 0.5f, Colours::transparentBlack, b.x + hgt, b.y - hgt * 0.5f, true));
        g.fillEllipse (b.x - hgt, b.y - hgt * 1.5f, hgt * 2, hgt * 2);
    }
    for (const auto& j : f.co2)
    {
        Point<float> b, t; float d1, d2;
        if (! proj (j.base, b, d1) || ! proj (j.base + Vec3 { 0, 0.8, 7.0 }, t, d2)) continue;
        const float wb = (float) (focal * 0.25 / d1), wt = (float) (focal * 1.8 / d2);
        Path p;
        p.startNewSubPath (b.x - wb, b.y); p.lineTo (t.x - wt, t.y); p.lineTo (t.x + wt, t.y); p.lineTo (b.x + wb, b.y); p.closeSubPath();
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.75f * j.level), b.x, b.y, Colours::white.withAlpha (0.0f), t.x, t.y, false));
        g.fillPath (p);
    }
    for (const auto& c : f.confetti)
    {
        Point<float> p; float d;
        if (! proj (c.pos, p, d)) continue;
        const float s = (float) jlimit (0.8, 8.0, focal * 0.06 / d);
        g.setColour (toColour (c.col, 0.9f));
        g.fillRect (p.x, p.y, s * (0.3f + 0.7f * std::abs (std::cos (c.spin))), s * 0.6f);
    }
    for (const auto& sp : f.sparkles)
    {
        Point<float> p; float d;
        if (! proj (sp.pos, p, d)) continue;
        const float rr = (float) jlimit (2.0, 40.0, focal * 0.35 / d);
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (sp.level), p.x, p.y, Colours::transparentWhite, p.x + rr, p.y, true));
        g.fillEllipse (p.x - rr, p.y - rr, rr * 2, rr * 2);
    }
    if (f.blinder > 0.01f)
    {
        Point<float> p; float d;
        Point<float> c ((float) W * 0.5f, (float) H * 0.4f);
        if (proj ({ 0, -0.5, show.trussHeight() - 1.0 }, p, d)) c = p;
        g.setGradientFill (ColourGradient (Colour (255, 240, 210).withAlpha (0.85f * f.blinder), c.x, c.y, Colour (255, 220, 180).withAlpha (0.0f), c.x + W * 0.7f, c.y, true));
        g.fillAll();
    }
    if (f.strobe > 0.01f)
    {
        g.setColour (toColour (f.strobeCol, f.strobe * 0.7f));
        g.fillAll();
    }
}

void VenueView::drawHud (Graphics& g)
{
    const auto& f = show.frame();
    const float s = (float) W / 1000.0f;
    // vignette (cached: a full-frame gradient is expensive in software)
    if (vignette.getWidth() != W || vignette.getHeight() != H)
    {
        vignette = Image (Image::ARGB, W, H, true);
        Graphics vg (vignette);
        vg.setGradientFill (ColourGradient (Colours::transparentBlack, W * 0.5f, H * 0.5f, Colours::black.withAlpha (0.55f), 0, 0, true));
        vg.fillAll();
    }
    g.drawImageAt (vignette, 0, 0);
    const int view = jlimit (0, vv::kNumViews - 1, roundToInt (proc.param (vv::View)));
    const auto& ac = proc.getEngine().acoustics();
    g.setColour (Colours::white.withAlpha (0.92f));
    g.setFont (FontOptions (22.0f * s, Font::bold));
    g.drawText (String (room.v->name).toUpperCase(), roundToInt (16 * s), roundToInt (10 * s), roundToInt (600 * s), roundToInt (26 * s), Justification::left);
    g.setFont (FontOptions (15.0f * s));
    g.setColour (Colour (120, 230, 255).withAlpha (0.9f));
    g.drawText (String (room.v->viewNames[view]), roundToInt (16 * s), roundToInt (36 * s), roundToInt (600 * s), roundToInt (20 * s), Justification::left);
    g.setColour (Colours::white.withAlpha (0.6f));
    g.setFont (FontOptions (12.0f * s));
    String info = "Decay " + String (ac.rtMid, 1) + " s   |   " + String (roundToInt (ac.distance)) + " m from the PA";
    if (ac.occlusionLpHz > 0) info << "   |   through the wall";
    g.drawText (info, roundToInt (16 * s), roundToInt (56 * s), roundToInt (600 * s), roundToInt (18 * s), Justification::left);

    // beat dots and tempo
    const int beatInBar = ((int) std::floor (f.beatPos) % 4 + 4) % 4;
    for (int k = 0; k < 4; ++k)
    {
        g.setColour (k == beatInBar ? Colour (255, 60, 160).withAlpha (0.4f + 0.6f * f.pulse) : Colours::white.withAlpha (0.18f));
        g.fillEllipse (W - (110 - k * 22) * s, 18 * s, 12 * s, 12 * s);
    }
    g.setColour (Colours::white.withAlpha (0.7f));
    g.setFont (FontOptions (13.0f * s, Font::bold));
    g.drawText (String (roundToInt (f.bpm)) + " BPM", roundToInt (W - 200 * s), roundToInt (36 * s), roundToInt (184 * s), roundToInt (18 * s), Justification::right);
    if (f.cheer > 0.4f)
    {
        g.setColour (Colour (255, 220, 60).withAlpha ((f.cheer - 0.4f) * 1.6f));
        g.setFont (FontOptions (28.0f * s, Font::bold));
        g.drawText ("DROP!", roundToInt (W - 200 * s), roundToInt (56 * s), roundToInt (184 * s), roundToInt (34 * s), Justification::right);
    }
    g.setColour (Colours::white.withAlpha (0.35f));
    g.setFont (FontOptions (11.0f * s));
    g.drawText ("Drag to look around   |   scroll to zoom   |   double-click for full view", roundToInt (16 * s), H - roundToInt (24 * s), roundToInt (600 * s), roundToInt (16 * s), Justification::left);
}

// ---------------------------------------------------------------- mouse
void VenueView::mouseDown (const MouseEvent& e)
{
    dragStart = e.position;
    yawAtDrag = proc.param (vv::Yaw);
    pitchAtDrag = proc.param (vv::Pitch);
    dragging = true;
    for (int id : { (int) vv::Yaw, (int) vv::Pitch })
        if (auto* p = proc.apvts.getParameter (vv::paramDefs()[id].id)) p->beginChangeGesture();
}

void VenueView::mouseDrag (const MouseEvent& e)
{
    if (! dragging) return;
    const float fov = proc.param (vv::Fov);
    const float degPerPx = fov / (float) jmax (100, getWidth());
    float yaw = yawAtDrag - (e.position.x - dragStart.x) * degPerPx;
    while (yaw > 180) yaw -= 360;
    while (yaw < -180) yaw += 360;
    const float pitch = jlimit (-30.0f, 45.0f, pitchAtDrag + (e.position.y - dragStart.y) * degPerPx);
    if (auto* p = proc.apvts.getParameter ("look_yaw")) p->setValueNotifyingHost (p->convertTo0to1 (yaw));
    if (auto* p = proc.apvts.getParameter ("look_pitch")) p->setValueNotifyingHost (p->convertTo0to1 (pitch));
}

void VenueView::mouseUp (const MouseEvent&)
{
    if (! dragging) return;
    dragging = false;
    for (int id : { (int) vv::Yaw, (int) vv::Pitch })
        if (auto* p = proc.apvts.getParameter (vv::paramDefs()[id].id)) p->endChangeGesture();
}

void VenueView::mouseDoubleClick (const MouseEvent&)
{
    if (onDoubleClick) onDoubleClick();
}

void VenueView::mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w)
{
    proc.setParamFromUi (vv::Fov, jlimit (50.0f, 110.0f, proc.param (vv::Fov) - w.deltaY * 20.0f));
}
