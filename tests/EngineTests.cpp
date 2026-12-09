// Engine tests: the parameter table and presets, every venue and viewpoint is geometrically sane,
// the acoustics behave like the rooms they model (direct vs reverb with distance, decay per venue,
// walls in the way, air absorption, booth monitors), the audio path is safe for a master insert
// (dry at Mix 0, bypass, level match, limiter, no clicks when switching venue, stable at every
// sample rate), the crowd and the music analysis (tempo, drops), the light show and the camera,
// and CPU headroom.
#include "Engine.h"
#include "LightShow.h"
#include <chrono>
#include <cstdio>
#include <set>
#include <string>

using namespace vv;

static int failures = 0, checks = 0;
#define CHECK(cond, ...) do { ++checks; if (! (cond)) { ++failures; std::printf ("FAIL %s:%d: ", __FILE__, __LINE__); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static double fs = 48000;

static ParamValues defaults()
{
    ParamValues v {};
    for (int i = 0; i < NumParams; ++i) v[(size_t) i] = paramDefs()[i].def;
    return v;
}

static ParamValues quiet()   // defaults with the crowd off, so the music path can be measured
{
    auto v = defaults();
    v[CrowdLevel] = kCrowdOffDb;
    return v;
}

static void init (Engine& e, const ParamValues& v, double rate = fs)
{
    for (int i = 0; i < NumParams; ++i) e.setParam (i, v[(size_t) i]);
    e.prepare (rate, 256);
}

static std::vector<float> run (Engine& e, const std::vector<float>& inL, const std::vector<float>* inR = nullptr, std::vector<float>* outR = nullptr, int block = 256)
{
    std::vector<float> l = inL, r = inR ? *inR : inL;
    for (size_t pos = 0; pos < l.size(); pos += (size_t) block)
        e.process (l.data() + pos, r.data() + pos, l.data() + pos, r.data() + pos, (int) std::min<size_t> ((size_t) block, l.size() - pos));
    if (outR) *outR = r;
    return l;
}

static std::vector<float> sine (double freq, double peakDb, double seconds, double rate = fs)
{
    std::vector<float> x ((size_t) (seconds * rate));
    const double a = dbToGain (peakDb);
    for (size_t i = 0; i < x.size(); ++i) x[i] = (float) (a * std::sin (2 * kPi * freq * (double) i / rate));
    return x;
}

static std::vector<float> noise (double rmsDb, double seconds, unsigned seed = 1, double rate = fs)
{
    std::vector<float> x ((size_t) (seconds * rate));
    unsigned s = seed;
    const double a = dbToGain (rmsDb) * std::sqrt (3.0);
    for (auto& v : x) { s = s * 1664525u + 1013904223u; v = (float) (a * ((double) (s >> 8) / 8388608.0 - 1.0)); }
    return x;
}

static std::vector<float> pink (double rmsDbWanted, double seconds, unsigned seed = 1)
{
    auto w = noise (0, seconds, seed);
    double b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
    for (auto& v : w)
    {
        const double x = v;
        b0 = 0.99886 * b0 + x * 0.0555179; b1 = 0.99332 * b1 + x * 0.0750759; b2 = 0.96900 * b2 + x * 0.1538520;
        b3 = 0.86650 * b3 + x * 0.3104856; b4 = 0.55000 * b4 + x * 0.5329522; b5 = -0.7616 * b5 - x * 0.0168980;
        v = (float) (b0 + b1 + b2 + b3 + b4 + b5 + b6 + x * 0.5362); b6 = x * 0.115926;
    }
    double s = 0; for (auto v : w) s += (double) v * v;
    const double g = dbToGain (rmsDbWanted) / std::sqrt (s / (double) w.size());
    for (auto& v : w) v = (float) (v * g);
    return w;
}

static double rmsDb (const std::vector<float>& x, size_t from = 0, size_t to = 0)
{
    if (to == 0 || to > x.size()) to = x.size();
    double s = 0;
    for (size_t i = from; i < to; ++i) s += (double) x[i] * x[i];
    return gainToDb (std::sqrt (s / (double) std::max<size_t> (1, to - from)));
}

static double peakAbs (const std::vector<float>& x)
{
    double p = 0; for (auto v : x) p = std::max (p, (double) std::fabs (v)); return p;
}

// Level of a steady sine (frequency f) through the engine at a venue + view, measured late.
static double toneLevel (int venueIdx, int view, double f, ParamValues v = quiet())
{
    v[Venue] = (float) venueIdx; v[View] = (float) view;
    v[LevelMatch] = 0; v[Safety] = 0;
    Engine e; init (e, v);
    auto out = run (e, sine (f, -20, 3.0));
    return rmsDb (out, (size_t) (2.0 * fs));
}

// ---------------------------------------------------------------- tests
static void testParamTable()
{
    std::set<std::string> ids;
    for (int i = 0; i < NumParams; ++i)
    {
        const auto& d = paramDefs()[i];
        CHECK (ids.insert (d.id).second, "duplicate id %s", d.id);
        CHECK (d.def >= d.min && d.def <= d.max, "%s default out of range", d.id);
        CHECK (paramIndex (d.id) == i, "paramIndex(%s)", d.id);
        if (d.kind == Kind::Choice)
        {
            int n = 1; for (const char* c = d.choices; *c; ++c) n += *c == '|';
            CHECK (n == (int) d.max + 1, "%s has %d choices but max %g", d.id, n, (double) d.max);
        }
    }
    int lightParams = 0;
    for (int i = 0; i < NumParams; ++i) lightParams += isLightParam (i) ? 1 : 0;
    CHECK (lightParams >= 40, "only %d light-show settings", lightParams);
    CHECK (NumParams >= 70, "only %d parameters", (int) NumParams);
}

static void testVenueGeometry()
{
    for (int vi = 0; vi < kNumVenues; ++vi)
        for (double size : { 0.6, 1.0, 1.6 })
        {
            const Room r = makeRoom (vi, size);
            const auto& v = *r.v;
            CHECK (r.W > 5 && r.D > 5, "%s too small", v.name);
            for (int sp = 0; sp < 2; ++sp)
                CHECK (std::fabs (r.speaker[sp].x) < r.W * 0.5 && (v.outdoor || r.speaker[sp].z < r.H), "%s speaker outside", v.name);
            for (int view = 0; view < kNumViews; ++view)
            {
                const Listener l = listenerAt (r, view);
                CHECK (l.name && *l.name, "%s view %d unnamed", v.name, view);
                CHECK (std::fabs (l.pos.x) <= r.W * 0.5, "%s %s outside the side walls", v.name, l.name);
                CHECK (l.pos.z > 1.0, "%s %s below the floor", v.name, l.name);
                if (view <= 6)
                {
                    if (! v.outdoor || view != 3) CHECK (l.pos.y <= r.D + 1e-9, "%s %s past the back (y %.1f D %.1f)", v.name, l.name, l.pos.y, r.D);
                    if (! v.outdoor) CHECK (l.pos.z < r.H, "%s %s through the roof", v.name, l.name);
                }
                if (view == 4 || view == 5) CHECK (l.pos.y < 0 && l.onStage, "%s %s not on stage", v.name, l.name);
                if (view == 7) CHECK (l.pos.y > r.D, "%s %s not outside", v.name, l.name);
            }
        }
}

static double directPower (const Acoustics& a)
{
    double p = 0;
    for (int s = 0; s < 2; ++s) for (int e = 0; e < 2; ++e) p += a.dirGain[s][e] * a.dirGain[s][e] * dbToGain (2 * a.offAxisBroadDb[s]);
    return p;
}

static void testAcoustics()
{
    for (int vi = 0; vi < kNumVenues; ++vi)
    {
        const Room r = makeRoom (vi, 1.0);
        const auto& v = *r.v;
        const Acoustics front = computeAcoustics (r, listenerAt (r, 0), {});
        const Acoustics back = computeAcoustics (r, listenerAt (r, 2), {});
        const double drrFront = directPower (front) / (front.lateGain * front.lateGain + 1e-12);
        const double drrBack = directPower (back) / (back.lateGain * back.lateGain + 1e-12);
        CHECK (drrFront > drrBack, "%s: front row should be drier than the back (%.2f vs %.2f)", v.name, drrFront, drrBack);
        CHECK (back.airShelfDb < front.airShelfDb, "%s: the back should lose more top end", v.name);
        CHECK (front.preDelayMs > 0 && front.preDelayMs < 130, "%s pre-delay %.1f", v.name, front.preDelayMs);
        for (int s = 0; s < 2; ++s) for (int e = 0; e < 2; ++e) CHECK (front.dirDelayMs[s][e] >= 0, "negative delay");
        const Acoustics booth = computeAcoustics (r, listenerAt (r, 4), {});
        const Acoustics floor = computeAcoustics (r, listenerAt (r, 1), {});
        CHECK (booth.offAxisDb[0] < floor.offAxisDb[0] - 3, "%s: behind the PA should be duller (%.1f vs %.1f)", v.name, booth.offAxisDb[0], floor.offAxisDb[0]);
        CHECK (booth.monitorGain > 0.5, "%s: booth monitors", v.name);
        const Acoustics outside = computeAcoustics (r, listenerAt (r, 7), {});
        if (v.outsideThroughWall) CHECK (outside.occlusionLpHz > 0 && outside.occlusionLpHz < 500, "%s: outside should be muffled", v.name);
        if (v.outdoor)
        {
            CHECK (front.taps.size() <= 2, "%s open air should only have the ground bounce (%d taps)", v.name, (int) front.taps.size());
            CHECK (front.bassDb < 4, "%s open air bass build-up", v.name);
        }
        else
        {
            CHECK (front.taps.size() >= 20, "%s only %d reflections", v.name, (int) front.taps.size());
            CHECK (std::fabs (floor.bassDb) < 15, "%s bass build-up %.1f", v.name, floor.bassDb);
        }
        // decay knob
        AcousticsSettings longer; longer.decayMul = 2;
        CHECK (computeAcoustics (r, listenerAt (r, 1), longer).rtMid > floor.rtMid * 1.9, "%s decay knob", v.name);
    }
    const Room club = makeRoom (0, 1), cath = makeRoom (5, 1), fest = makeRoom (6, 1);
    CHECK (computeAcoustics (cath, listenerAt (cath, 1), {}).rtMid > 4 * computeAcoustics (club, listenerAt (club, 1), {}).rtMid, "cathedral vs club decay");
    CHECK (computeAcoustics (fest, listenerAt (fest, 1), {}).slapGain > 0, "festival hillside echo");
    // size scales the room and its decay
    const Room small = makeRoom (1, 0.6), big = makeRoom (1, 1.6);
    CHECK (computeAcoustics (big, listenerAt (big, 1), {}).rtMid > computeAcoustics (small, listenerAt (small, 1), {}).rtMid, "size vs decay");
}

static void testDryAndBypass()
{
    auto v = quiet();
    v[Mix] = 0;
    Engine e; init (e, v);
    auto in = noise (-12, 1.0, 7);
    auto out = run (e, in);
    double err = 0; for (size_t i = 0; i < in.size(); ++i) err = std::max (err, (double) std::fabs (out[i] - in[i]));
    CHECK (err < 1e-5, "Mix 0 should be the dry signal (err %g)", err);

    v = quiet(); v[Bypass] = 1;
    Engine b; init (b, v);
    out = run (b, in);
    err = 0; for (size_t i = 0; i < in.size(); ++i) err = std::max (err, (double) std::fabs (out[i] - in[i]));
    CHECK (err < 1e-5, "Bypass should pass the input untouched (err %g)", err);
}

static void testZeroLatency()
{
    auto v = quiet(); v[LevelMatch] = 0; v[Safety] = 0; v[View] = 0; v[PaColour] = 0;
    Engine e; init (e, v);
    std::vector<float> imp ((size_t) fs, 0.0f); imp[0] = 1.0f;
    std::vector<float> r;
    auto l = run (e, imp, nullptr, &r);
    int first = -1;
    for (int i = 0; i < 200; ++i) if (std::fabs (l[(size_t) i]) > 0.02 || std::fabs (r[(size_t) i]) > 0.02) { first = i; break; }
    CHECK (first >= 0 && first <= 3, "the nearest speaker should arrive at once (first %d)", first);
}

// K-weighted level (BS.1770 pre-filter) over the last 3 seconds
static double kDb (const std::vector<float>& x)
{
    Biquad sh, hp; sh.highShelf (fs, 1500, 4.0); hp.highpass (fs, 38, 0.5);
    std::vector<float> y (x.size());
    for (size_t i = 0; i < x.size(); ++i) y[i] = (float) hp.process (sh.process (x[i]));
    return rmsDb (y, y.size() - (size_t) (3 * fs));
}

static void testLevelMatch()
{
    const auto in = pink (-18, 8.0, 3);
    for (int vi = 0; vi < kNumVenues; ++vi)
        for (int view : { 0, 1, 2, 4, 7 })
        {
            auto v = quiet(); v[Venue] = (float) vi; v[View] = (float) view;
            Engine e; init (e, v);
            auto out = run (e, in);
            const double d = kDb (out) - kDb (in);
            if (view == 7) { CHECK (d < -3.0, "%s / %s: outside should stay quieter (%.2f dB)", venue (vi).name, venue (vi).viewNames[view], d); continue; }
            CHECK (std::fabs (d) < 1.5, "%s / %s: level match off by %.2f dB", venue (vi).name, venue (vi).viewNames[view], d);
        }
}

static void testStability()
{
    for (double rate : { 44100.0, 48000.0, 96000.0 })
        for (int vi = 0; vi < kNumVenues; ++vi)
            for (int view = 0; view < kNumViews; ++view)
            {
                auto v = defaults(); v[Venue] = (float) vi; v[View] = (float) view;
                v[PaDrive] = 1; v[Sub] = 12; v[RoomLevel] = 12; v[Decay] = 2; v[CrowdLevel] = 0;
                Engine e; init (e, v, rate);
                auto in = noise (-6, 1.5, (unsigned) (vi * 13 + view), rate);
                auto out = run (e, in);
                bool finite = true; for (auto x : out) finite = finite && std::isfinite (x);
                CHECK (finite, "%s %s at %g: not finite", venue (vi).name, venue (vi).viewNames[view], rate);
                CHECK (peakAbs (out) <= 0.9661, "%s %s at %g: limiter let %.3f through", venue (vi).name, venue (vi).viewNames[view], rate, peakAbs (out));
            }
    // odd block sizes and blocks bigger than prepare() announced
    Engine e; init (e, defaults());
    auto in = noise (-12, 1.0, 9);
    for (int block : { 1, 7, 333, 2048 })
    {
        auto out = run (e, in, nullptr, nullptr, block);
        bool finite = true; for (auto x : out) finite = finite && std::isfinite (x);
        CHECK (finite, "block %d", block);
    }
}

static void testDecayPerVenue()
{
    auto tail = [] (int vi)
    {
        auto v = quiet(); v[Venue] = (float) vi; v[View] = 1; v[LevelMatch] = 0; v[Safety] = 0;
        Engine e; init (e, v);
        auto burst = noise (-6, 0.3, 5);
        burst.resize ((size_t) (4 * fs), 0.0f);
        auto out = run (e, burst);
        return rmsDb (out, (size_t) (1.8 * fs), (size_t) (2.3 * fs)) - rmsDb (out, (size_t) (0.1 * fs), (size_t) (0.3 * fs));
    };
    const double club = tail (0), cath = tail (5), fest = tail (6);
    CHECK (cath > club + 20, "cathedral tail (%.1f dB) should outlast the club (%.1f dB)", cath, club);
    CHECK (club > -200 && fest < cath, "festival tail %.1f", fest);
}

static void testWallsAndAir()
{
    // smoking area: highs vanish far more than lows compared with the dancefloor
    const double hiIn = toneLevel (0, 1, 4000), loIn = toneLevel (0, 1, 80);
    const double hiOut = toneLevel (0, 7, 4000), loOut = toneLevel (0, 7, 80);
    CHECK ((hiIn - hiOut) > (loIn - loOut) + 15, "outside the door: highs lost %.1f, lows lost %.1f", hiIn - hiOut, loIn - loOut);
    // festival: the back of the field is duller than the front
    const double tiltFront = toneLevel (6, 0, 10000) - toneLevel (6, 0, 1000);
    const double tiltBack = toneLevel (6, 2, 10000) - toneLevel (6, 2, 1000);
    CHECK (tiltBack < tiltFront - 3, "air absorption: front tilt %.1f, back tilt %.1f", tiltFront, tiltBack);
    // the booth: monitors keep the top end
    auto v = quiet(); v[Venue] = 2;
    const double boothTilt = toneLevel (2, 4, 8000, v) - toneLevel (2, 4, 500, v);
    v[View] = 4;
    CHECK (boothTilt > -20, "booth monitors should keep some top end (%.1f)", boothTilt);
}

static void testMonoPa()
{
    auto v = quiet(); v[MonoPa] = 1; v[View] = 1; v[LevelMatch] = 0;
    Engine e; init (e, v);
    auto l = noise (-12, 3.0, 2);
    std::vector<float> zero (l.size(), 0.0f), r;
    auto outL = run (e, l, &zero, &r);
    const double dl = rmsDb (outL, (size_t) fs), dr = rmsDb (r, (size_t) fs);
    CHECK (std::fabs (dl - dr) < 2.0, "mono PA: a left-only input should reach both ears (%.1f vs %.1f)", dl, dr);
}

static void testVenueSwitchNoClick()
{
    auto v = quiet(); v[LevelMatch] = 0;
    Engine e; init (e, v);
    auto in = sine (220, -12, 4.0);
    std::vector<float> out = in;
    double maxJump = 0, steadyJump = 0;
    for (size_t pos = 0; pos < in.size(); pos += 256)
    {
        if (pos == (size_t) (1.5 * fs) / 256 * 256) e.setParam (Venue, 5);
        if (pos == (size_t) (2.5 * fs) / 256 * 256) e.setParam (View, 7);
        e.process (out.data() + pos, out.data() + pos, out.data() + pos, out.data() + pos, (int) std::min<size_t> (256, in.size() - pos));
    }
    for (size_t i = (size_t) (0.8 * fs); i < (size_t) (1.4 * fs); ++i) steadyJump = std::max (steadyJump, (double) std::fabs (out[i] - out[i - 1]));
    for (size_t i = (size_t) (1.4 * fs); i < out.size(); ++i) maxJump = std::max (maxJump, (double) std::fabs (out[i] - out[i - 1]));
    CHECK (maxJump < steadyJump * 2.5 + 1e-3, "switching venue / view clicks (jump %.4f vs steady %.4f)", maxJump, steadyJump);
}

static void testCrowd()
{
    auto v = defaults(); v[CrowdLevel] = -12; v[Mix] = 1;
    Engine e; init (e, v);
    std::vector<float> silence ((size_t) (3 * fs), 0.0f);
    auto out = run (e, silence);
    const double lvl = rmsDb (out, (size_t) fs);
    CHECK (lvl > -60 && lvl < -10, "crowd ambience level %.1f dB", lvl);

    v[CrowdLevel] = kCrowdOffDb;
    Engine q; init (q, v);
    out = run (q, silence);
    CHECK (peakAbs (out) < 1e-6, "crowd off should be silent (%.2g)", peakAbs (out));

    // outside the door the crowd is muffled
    auto bright = [&] (int view)
    {
        auto w = defaults(); w[CrowdLevel] = -12; w[View] = (float) view;
        Engine c; init (c, w);
        auto o = run (c, silence);
        Biquad hp; hp.highpass (fs, 3000, 0.7);
        std::vector<float> h (o.size());
        for (size_t i = 0; i < o.size(); ++i) h[i] = (float) hp.process (o[i]);
        return rmsDb (h, (size_t) fs) - rmsDb (o, (size_t) fs);
    };
    CHECK (bright (7) < bright (1) - 10, "the crowd outside should be muffled (%.1f vs %.1f)", bright (7), bright (1));
}

// four-on-the-floor kicks at a tempo, optionally without kicks between two times (a breakdown)
static std::vector<float> kicks (double bpm, double seconds, double breakFrom = -1, double breakTo = -1)
{
    std::vector<float> x ((size_t) (seconds * fs), 0.0f);
    const double period = 60.0 / bpm;
    Rng r (3);
    for (size_t i = 0; i < x.size(); ++i)
    {
        const double t = (double) i / fs;
        const double ph = std::fmod (t, period);
        const bool inBreak = t >= breakFrom && t < breakTo;
        double k = inBreak ? 0.0 : 0.8 * std::exp (-ph / 0.12) * std::sin (2 * kPi * (50 + 80 * std::exp (-ph / 0.02)) * ph);
        const double hh = std::fmod (t + period / 2, period);
        k += 0.08 * r.bi() * std::exp (-hh / 0.02);   // off-beat hats all the way through
        x[i] = (float) k;
    }
    return x;
}

static void testAnalyser()
{
    Analyser a; a.prepare (fs);
    MusicFeatures mf;
    auto x = kicks (128, 12);
    for (size_t pos = 0; pos < x.size(); pos += 256)
        a.process (x.data() + pos, x.data() + pos, (int) std::min<size_t> (256, x.size() - pos), mf);
    const int expected = (int) (12 * 128 / 60.0);
    CHECK (std::abs (mf.beats.load() - expected) <= 3, "beats %d, expected ~%d", mf.beats.load(), expected);
    CHECK (std::fabs (mf.detectedBpm.load() - 128) < 3, "tempo %.1f", (double) mf.detectedBpm.load());
    CHECK (mf.drops.load() == 0, "no drop in a steady groove (%d)", mf.drops.load());

    Analyser b; b.prepare (fs);
    MusicFeatures m2;
    auto y = kicks (140, 24, 9.0, 16.0);
    for (size_t pos = 0; pos < y.size(); pos += 256)
        b.process (y.data() + pos, y.data() + pos, (int) std::min<size_t> (256, y.size() - pos), m2);
    CHECK (m2.drops.load() == 1, "a breakdown then kicks should be one drop (%d)", m2.drops.load());
}

static void testLightShow()
{
    const Room room = makeRoom (2, 1.0);
    LightShow show; show.setRoom (room); show.reset();
    ShowInput in; in.p = defaults(); in.dt = 1.0 / 60.0;
    in.hostPlaying = true; in.hostBpm = 120; in.low = 0.6f; in.mid = 0.4f; in.intensity = 1;
    in.p[StrobeMode] = 0; in.p[StrobeDiv] = 2;   // every beat
    int flashes = 0;
    for (int k = 0; k < 600; ++k)
    {
        in.hostPpq = k * in.dt * 2.0;   // 120 bpm
        show.update (in);
        if (show.frame().strobe > 0) ++flashes;
    }
    CHECK (std::abs (flashes - 20) <= 1, "beat-synced strobe at 1/4 and 120 bpm over 10 s: %d flashes", flashes);
    CHECK ((int) show.frame().lasers.size() == (int) in.p[LaserCount], "laser count %d", (int) show.frame().lasers.size());
    CHECK ((int) show.frame().heads.size() == (int) in.p[BeamCount], "head count");
    for (const auto& l : show.frame().lasers)
    {
        CHECK (std::fabs (l.end.x) <= room.W * 0.5 + 0.01 && l.end.y <= room.D + 0.01 && l.end.z <= room.H + 0.01 && l.end.z >= -0.01, "laser leaves the room");
        CHECK (l.alpha > 0 && l.alpha <= 1, "laser alpha");
    }

    // free-running strobe rate
    in.p[StrobeMode] = 1; in.p[StrobeRate] = 5;
    flashes = 0;
    for (int k = 0; k < 600; ++k) { show.update (in); if (show.frame().strobe > 0) ++flashes; }
    CHECK (std::abs (flashes - 50) <= 2, "5 Hz strobe over 10 s: %d", flashes);

    // every pattern and movement keeps its beams inside the venue
    for (int vi = 0; vi < kNumVenues; ++vi)
    {
        LightShow s; s.setRoom (makeRoom (vi, 1.3)); s.reset();
        const Room& r = s.getRoom();
        for (int pat = 0; pat < 8; ++pat)
        {
            in.p[LaserPattern] = (float) pat; in.p[BeamMove] = (float) pat; in.p[LaserCount] = 24; in.p[BeamCount] = 24;
            for (int k = 0; k < 30; ++k) s.update (in);
            for (const auto& l : s.frame().lasers)
            {
                if (r.v->outdoor) CHECK (l.end.z >= -0.01, "%s pattern %d laser below ground", r.v->name, pat);
                else CHECK (std::fabs (l.end.x) <= r.W * 0.5 + 0.01 && l.end.z <= r.H + 0.01 && l.end.y <= r.D + 0.01, "%s pattern %d laser outside", r.v->name, pat);
            }
            CHECK ((int) s.frame().heads.size() == 24, "heads");
        }
    }

    // switches
    in.p[LaserOn] = 0; in.p[BeamOn] = 0;
    show.update (in);
    CHECK (show.frame().lasers.empty() && show.frame().heads.empty(), "lasers / heads off");
    in.p[LightsOn] = 0; in.p[LaserOn] = 1;
    show.update (in);
    CHECK (show.frame().lasers.empty() && show.frame().strobe == 0, "light show off");

    // a drop fires the blinders, pyro, CO2 and confetti
    in.p = defaults(); in.p[Pyro] = 1; in.p[Co2] = 1; in.p[Confetti] = 1; in.p[Blinder] = 1;
    show.update (in);
    in.drops += 1;
    show.update (in);
    CHECK (show.frame().blinder > 0.5f, "blinder on drop %.2f", (double) show.frame().blinder);
    CHECK (! show.frame().flames.empty() && ! show.frame().co2.empty(), "pyro / co2 on drop");
    CHECK (show.frame().confetti.size() > 100, "confetti on drop (%d)", (int) show.frame().confetti.size());
    for (int k = 0; k < 60 * 20; ++k) show.update (in);
    CHECK (show.frame().confetti.empty(), "confetti should land");
    CHECK (show.frame().blinder < 0.01f, "blinder should fade");

    // every look sets known values
    for (int lk = 0; lk < (int) looks().size(); ++lk)
    {
        const auto lv = lookValues (lk, defaults());
        for (int i = 0; i < NumParams; ++i)
            CHECK (lv[(size_t) i] >= paramDefs()[i].min && lv[(size_t) i] <= paramDefs()[i].max, "look %s param %s out of range", looks()[(size_t) lk].name, paramDefs()[i].id);
    }
    for (int vi = 0; vi < kNumVenues; ++vi) CHECK (venue (vi).houseLook < (int) looks().size(), "house look");
}

static void testCamera()
{
    for (int vi = 0; vi < kNumVenues; ++vi)
    {
        const Room r = makeRoom (vi, 1.0);
        for (int view = 0; view < kNumViews; ++view)
        {
            const Camera c = cameraFor (r, view, 0, 0, 75);
            double sx, sy, d;
            const Vec3 target = (view == 4 || view == 5) ? Vec3 { 0, r.D * 0.4, 1.2 } : Vec3 { 0, r.stageBackY * 0.5, r.v->stageHeight + 2.8 };
            const bool ok = c.project (target, 1000, 600, sx, sy, d);
            CHECK (ok && sx > 150 && sx < 850 && sy > 0 && sy < 600, "%s %s: the stage / crowd should be in view (%.0f, %.0f)", r.v->name, r.v->viewNames[view], sx, sy);
        }
    }
    const Room r = makeRoom (0, 1.0);
    const Camera c = cameraFor (r, 1, 180, 0, 75);
    double sx, sy, d;
    CHECK (! c.project ({ 0, r.stageBackY * 0.5, 2 }, 1000, 600, sx, sy, d), "looking around 180 degrees puts the stage behind you");
}

static void testPresets()
{
    std::set<std::string> names;
    std::set<int> venuesUsed;
    for (const auto& p : factoryPresets())
    {
        CHECK (names.insert (p.name).second, "duplicate preset %s", p.name.c_str());
        bool bankOk = false; for (const auto& b : presetBanks()) bankOk = bankOk || b == p.bank;
        CHECK (bankOk, "%s bank", p.name.c_str());
        for (const auto& [id, val] : p.values) CHECK (paramIndex (id.c_str()) >= 0, "%s unknown id %s", p.name.c_str(), id.c_str());
        const auto v = presetValues (p);
        for (int i = 0; i < NumParams; ++i)
            CHECK (v[(size_t) i] >= paramDefs()[i].min && v[(size_t) i] <= paramDefs()[i].max, "%s %s out of range", p.name.c_str(), paramDefs()[i].id);
        venuesUsed.insert ((int) v[Venue]);
        Engine e; init (e, v);
        auto out = run (e, noise (-14, 0.5, 4));
        bool finite = true; for (auto x : out) finite = finite && std::isfinite (x);
        CHECK (finite, "%s not finite", p.name.c_str());
    }
    CHECK ((int) venuesUsed.size() == kNumVenues, "presets cover %d of %d venues", (int) venuesUsed.size(), kNumVenues);
    CHECK (factoryPresets().size() >= 24, "preset count");
}

static void testCpu()
{
    double worst = 0;
    for (int vi : { 1, 4, 5 })
    {
        auto v = defaults(); v[Venue] = (float) vi; v[View] = 1; v[CrowdLevel] = -12;
        Engine e; init (e, v);
        auto in = noise (-12, 10.0, 11);
        const auto t0 = std::chrono::steady_clock::now();
        run (e, in);
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        worst = std::max (worst, sec / 10.0);
    }
    std::printf ("CPU: worst venue uses %.1f%% of one core at 48 kHz (stereo)\n", worst * 100);
    CHECK (worst < 0.25, "too slow: %.1f%% of real time", worst * 100);
}

int main()
{
    testParamTable();
    testVenueGeometry();
    testAcoustics();
    testDryAndBypass();
    testZeroLatency();
    testLevelMatch();
    testStability();
    testDecayPerVenue();
    testWallsAndAir();
    testMonoPa();
    testVenueSwitchNoClick();
    testCrowd();
    testAnalyser();
    testLightShow();
    testCamera();
    testPresets();
    testCpu();
    std::printf ("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
