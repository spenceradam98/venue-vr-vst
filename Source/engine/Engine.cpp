#include "Engine.h"
#include <algorithm>
#include <cstring>

namespace vv
{
namespace
{
inline double onePoleCoef (double fs, double sec) { return std::exp (-1.0 / (std::max (1e-5, sec) * fs)); }

void bandpass (Biquad& b, double fs, double fc, double q)
{
    const double w = Biquad::w0 (fs, fc), c = std::cos (w), al = std::sin (w) / (2 * q);
    b.norm (al, 0, -al, 1 + al, -2 * c, 1 - al);
}

// Bypass-able biquad design: unity
void unity (Biquad& b) { b.norm (1, 0, 0, 1, 0, 0); }

// One-pole low-pass coefficient a (y = (1-a) x + a y) whose gain at w is `target` (0 < target <= 1).
double onePoleForGain (double w, double target)
{
    if (target >= 0.999) return 0.0;
    double lo = 0.0, hi = 0.9999;
    for (int i = 0; i < 40; ++i)
    {
        const double a = 0.5 * (lo + hi);
        const double g = (1 - a) / std::sqrt (1 - 2 * a * std::cos (w) + a * a);
        if (g > target) lo = a; else hi = a;
    }
    return 0.5 * (lo + hi);
}
} // namespace

// ================================================================ Analyser
void Analyser::prepare (double sampleRate)
{
    fs = sampleRate;
    lowLp.lowpass (fs, 150, 0.707);
    bandpass (midBp, fs, 900, 0.6);
    highHp.highpass (fs, 4000, 0.707);
    for (int b = 0; b < 16; ++b)
    {
        const double fc = 40.0 * std::pow (12000.0 / 40.0, b / 15.0);
        bandpass (specBp[b], fs, fc, 2.0);
    }
    aFastA = onePoleCoef (fs, 0.003);
    aFastR = onePoleCoef (fs, 0.06);
    aSlow = onePoleCoef (fs, 0.35);
    aEnv = onePoleCoef (fs, 0.12);
    aSlow2 = onePoleCoef (fs, 1.0);
    aPeak = onePoleCoef (fs, 15.0);
    aSpec = onePoleCoef (fs, 0.08);
    reset();
}

void Analyser::reset()
{
    lowLp.reset(); midBp.reset(); highHp.reset();
    for (auto& b : specBp) b.reset();
    std::fill (std::begin (specEnv), std::end (specEnv), 0.0);
    envLow = envMid = envHigh = fastLow = slowLow = lowSlow2 = highSlow = 0;
    peakLow = 1e-4;
    sampleCount = 0; lastBeat = -1000000; breakdownSince = -1; inBreakdown = false;
    ioiN = ioiPos = 0;
    waveDecim = wavePos = 0; waveAcc = 0;
    std::fill (std::begin (waveBuf), std::end (waveBuf), 0.0f);
}

void Analyser::process (const float* inL, const float* inR, int n, MusicFeatures& out)
{
    const int decim = std::max (1, (int) (fs / 1280.0));
    const long long refractory = (long long) (0.23 * fs);
    for (int i = 0; i < n; ++i)
    {
        const double m = 0.5 * ((double) inL[i] + (double) inR[i]);
        const double lo = std::fabs (lowLp.process (m));
        const double md = std::fabs (midBp.process (m));
        const double hi = std::fabs (highHp.process (m));

        fastLow = lo > fastLow ? lo + aFastA * (fastLow - lo) : lo + aFastR * (fastLow - lo);
        slowLow = fastLow + aSlow * (slowLow - fastLow);
        lowSlow2 = lo + aSlow2 * (lowSlow2 - lo);
        highSlow = hi + aSlow2 * (highSlow - hi);
        peakLow = std::max (lowSlow2, peakLow * aPeak);
        envLow = lo > envLow ? lo : lo + aEnv * (envLow - lo);
        envMid = md > envMid ? md : md + aEnv * (envMid - md);
        envHigh = hi > envHigh ? hi : hi + aEnv * (envHigh - hi);

        if ((i & 1) == 0)
            for (int b = 0; b < 16; ++b)
            {
                const double v = std::fabs (specBp[b].process (m));
                specEnv[b] = v > specEnv[b] ? v : v + aSpec * aSpec * (specEnv[b] - v);
            }
        else
            for (int b = 0; b < 16; ++b) specBp[b].process (m);

        // kick onsets
        if (fastLow > 1.45 * slowLow + 1e-4 && fastLow > 0.015 && sampleCount - lastBeat > refractory)
        {
            const double gap = (double) (sampleCount - lastBeat) / fs;
            if (gap > 0.25 && gap < 1.2) { ioi[ioiPos] = gap; ioiPos = (ioiPos + 1) % 8; ioiN = std::min (8, ioiN + 1); }
            lastBeat = sampleCount;
            ++beats;
        }

        // breakdowns and drops: the low end falls away for a while, then slams back
        if (peakLow > 0.004)
        {
            const double ratio = lowSlow2 / peakLow;
            if (! inBreakdown)
            {
                if (ratio < 0.3) { if (breakdownSince < 0) breakdownSince = sampleCount; }
                else breakdownSince = -1;
                if (breakdownSince >= 0 && (double) (sampleCount - breakdownSince) / fs > 2.0)
                {
                    inBreakdown = true;
                    highAtBreakStart = highSlow;
                }
            }
            else if (ratio > 0.6)
            {
                inBreakdown = false;
                breakdownSince = -1;
                ++drops;
            }
        }

        waveAcc += m;
        if (++waveDecim >= decim)
        {
            waveBuf[wavePos] = (float) (waveAcc / decim);
            wavePos = (wavePos + 1) & 63;
            waveAcc = 0; waveDecim = 0;
        }
        ++sampleCount;
    }

    auto shape = [] (double x) { return (float) std::min (1.5, x * 2.5); };
    out.low.store (shape (envLow));
    out.mid.store (shape (envMid * 1.6));
    out.high.store (shape (envHigh * 3.0));
    out.intensity.store ((float) std::min (1.5, lowSlow2 / std::max (1e-4, peakLow)));
    out.breakdown.store (inBreakdown);
    out.build.store (inBreakdown && breakdownSince >= 0 ? (float) std::min (1.0, (double) (sampleCount - breakdownSince) / fs / 10.0) : 0.0f);
    out.beats.store (beats);
    out.drops.store (drops);
    for (int b = 0; b < 16; ++b) out.spectrum[b].store ((float) std::min (1.5, specEnv[b] * 4.0));
    for (int k = 0; k < 64; ++k) out.wave[k].store (waveBuf[(wavePos + k) & 63]);
    if (ioiN >= 3)
    {
        double s[8];
        std::copy (ioi, ioi + ioiN, s);
        std::sort (s, s + ioiN);
        double bpm = 60.0 / s[ioiN / 2];
        while (bpm < 80) bpm *= 2;
        while (bpm > 180) bpm *= 0.5;
        out.detectedBpm.store ((float) bpm);
    }
}

// ================================================================ Crowd
void Crowd::prepare (double sampleRate, int maxBlock)
{
    fs = sampleRate;
    tmp.assign ((size_t) std::max (1, maxBlock) * 2, 0.0f);
    reset();
}

void Crowd::reset()
{
    rng = Rng (12345);
    for (int i = 0; i < kTalkers; ++i)
    {
        auto& t = talkers[i];
        t = Talker();
        t.fc = t.fcTarget = 400 + 1600 * rng.uni();
        t.pan = rng.bi() * 0.9;
        t.timer = rng.uni() * 0.5;
        t.pitch = 110 + 150 * rng.uni();
        t.level = 0.6 + 0.4 * rng.uni();
    }
    for (auto& w : woos) w = Woo();
    for (auto& w : whistles) w = Whistle();
    for (auto& h : hissF) h.reset();
    thumpLp.lowpass (fs, 120, 0.7);
    thumpLp.reset();
    for (auto& m : muffle) { m.lowpass (fs, 20000, 0.7); m.reset(); }
    thumpEnv = thumpPhase = cheerEnv = cheerTarget = cheerLife = level = 0;
    randomEventTimer = 2.0;
}

void Crowd::onBeat (double strength)
{
    if (set.levelDb <= kCrowdOffDb) return;
    thumpEnv = std::max (thumpEnv, std::min (1.0, strength) * set.energy * set.size);
    if (rng.uni() < 0.015 * set.energy) startWhistle();
}

void Crowd::onDrop()
{
    if (set.levelDb <= kCrowdOffDb || set.react <= 0.01) return;
    startCheer (0.6 + 0.4 * set.react);
    const int nw = 1 + (int) (set.react * 2.5);
    for (int i = 0; i < nw; ++i) startWhistle();
}

void Crowd::startCheer (double strength)
{
    cheerTarget = std::max (cheerTarget, strength);
    cheerLife = std::max (cheerLife, 1.8 + 2.0 * rng.uni());
    for (auto& w : woos)
    {
        if (w.active && w.life > 0.5) continue;
        w.active = true;
        w.life = 1.2 + 2.2 * rng.uni();
        w.target = 0.5 + 0.5 * rng.uni();
        w.pan = rng.bi() * 0.8;
        const double base = 260 + 260 * rng.uni();
        for (int k = 0; k < 6; ++k) { w.freq[k] = base * (1.0 + 0.04 * rng.bi()); w.phase[k] = rng.uni(); }
        w.f1.reset(); w.f2.reset();
    }
}

void Crowd::startWhistle()
{
    for (auto& w : whistles)
        if (! w.active)
        {
            w.active = true;
            w.freq = 1900 + 1200 * rng.uni();
            w.glide = (0.4 + 0.8 * rng.uni()) * (rng.uni() < 0.7 ? 1.0 : -0.5);
            w.life = 0.35 + 0.6 * rng.uni();
            w.env = 0; w.phase = 0; w.vib = rng.uni() * 6.28;
            w.pan = rng.bi() * 0.85;
            return;
        }
}

void Crowd::process (float* outL, float* outR, float* roomSend, int n, double musicLevel)
{
    const bool off = set.levelDb <= kCrowdOffDb;
    const double targetLevel = off ? 0.0 : dbToGain (set.levelDb) * (0.35 + 0.65 * set.nearness);
    const double dt = 1.0 / fs;
    const double aLvl = onePoleCoef (fs, 0.05);
    const int active = std::clamp ((int) std::lround (3 + 13 * set.size), 0, kTalkers);
    const double talkScale = 0.22 / std::sqrt ((double) std::max (1, active));
    const double envK = 1.0 - onePoleCoef (fs, 0.018);
    const double cheerAtk = 1.0 - onePoleCoef (fs, 0.25), cheerRel = 1.0 - onePoleCoef (fs, 1.0);
    const double thumpDecay = onePoleCoef (fs, 0.07);

    if (set.muffleHz > 0) for (auto& m : muffle) m.redesign ([&] (Biquad& b) { b.lowpass (fs, set.muffleHz, 0.7); });
    // the room-noise (hiss) of a cheering crowd
    const double gHiss = std::tan (kPi * 2600.0 / fs);

    // random events: an excited crowd whoops and whistles now and then
    randomEventTimer -= n * dt;
    if (randomEventTimer <= 0)
    {
        const double chance = set.energy * (0.3 + 0.7 * std::min (1.0, musicLevel * 2.0));
        if (! off && rng.uni() < chance)
        {
            if (rng.uni() < 0.55) startWhistle();
            else startCheer (0.25 + 0.3 * set.energy);
        }
        randomEventTimer = 1.0 + 5.0 * rng.uni() / (0.3 + set.energy);
    }

    for (int i = 0; i < n; ++i)
    {
        level = targetLevel + aLvl * (level - targetLevel);
        if (level < 1e-6 && off) { outL[i] += 0; roomSend[i] += 0; continue; }
        double l = 0, r = 0;

        // chatter: band-passed noise + a buzzy voice, gated into syllables
        for (int k = 0; k < active; ++k)
        {
            auto& t = talkers[k];
            t.timer -= dt;
            if (t.timer <= 0)
            {
                t.on = t.on > 0.5 ? 0.0 : 1.0;
                if (t.on > 0.5)
                {
                    t.timer = 0.07 + 0.22 * rng.uni();
                    t.fcTarget = 350 + 1900 * rng.uni();
                    t.pitch = 100 + 170 * rng.uni();
                }
                else t.timer = (0.05 + 0.45 * rng.uni()) * (1.6 - set.energy);
            }
            t.env += (t.on - t.env) * envK;
            t.fc += (t.fcTarget - t.fc) * 0.002;
            t.phase += t.pitch * dt; if (t.phase >= 1) t.phase -= 1;
            const double src = 0.65 * rng.bi() + 0.45 * (2 * t.phase - 1);
            double lp, hp;
            const double g = std::tan (kPi * std::min (t.fc, fs * 0.45) / fs);
            t.f.process (src, g, 0.35, lp, hp);
            const double bp = (src - lp - hp) / 0.35;
            const double v = bp * t.env * t.level * talkScale;
            l += v * std::sqrt (0.5 * (1 - t.pan));
            r += v * std::sqrt (0.5 * (1 + t.pan));
        }

        // cheers: many voices "wooo" with formants, plus the hiss of the shouting
        cheerLife -= dt;
        if (cheerLife <= 0) cheerTarget = 0;
        cheerEnv += (cheerTarget - cheerEnv) * (cheerTarget > cheerEnv ? cheerAtk : cheerRel);
        for (auto& w : woos)
        {
            if (! w.active) continue;
            w.life -= dt;
            const double tgt = w.life > 0 ? w.target : 0.0;
            w.env += (tgt - w.env) * (tgt > w.env ? cheerAtk * 1.5 : cheerRel);
            if (w.life <= 0 && w.env < 1e-4) { w.active = false; continue; }
            double s = 0;
            for (int k = 0; k < 6; ++k)
            {
                w.freq[k] *= 1.0 + 0.04 * dt;   // pitch rises as they shout
                w.phase[k] += w.freq[k] * dt; if (w.phase[k] >= 1) w.phase[k] -= 1;
                s += 2 * w.phase[k] - 1;
            }
            double lp1, hp1, lp2, hp2;
            w.f1.process (s, std::tan (kPi * 650.0 / fs), 0.25, lp1, hp1);
            w.f2.process (s, std::tan (kPi * 1100.0 / fs), 0.3, lp2, hp2);
            const double v = ((s - lp1 - hp1) / 0.25 * 0.5 + (s - lp2 - hp2) / 0.3 * 0.35) * w.env * 0.03;
            l += v * std::sqrt (0.5 * (1 - w.pan));
            r += v * std::sqrt (0.5 * (1 + w.pan));
        }
        {
            double hl, hh, hl2, hh2;
            const double nl = rng.bi(), nr = rng.bi();
            hissF[0].process (nl, gHiss, 0.8, hl, hh);
            hissF[1].process (nr, gHiss, 0.8, hl2, hh2);
            const double amt = cheerEnv * 0.12 * (0.4 + 0.6 * set.size);
            l += (nl - hl - hh) / 0.8 * amt;
            r += (nr - hl2 - hh2) / 0.8 * amt;
        }

        // whistles
        for (auto& w : whistles)
        {
            if (! w.active) continue;
            w.life -= dt;
            const double tgt = w.life > 0 ? 1.0 : 0.0;
            w.env += (tgt - w.env) * (1.0 - onePoleCoef (fs, tgt > 0 ? 0.02 : 0.05));
            if (w.life <= 0 && w.env < 1e-4) { w.active = false; continue; }
            w.freq *= 1.0 + w.glide * dt;
            w.vib += 2 * kPi * 6.0 * dt;
            w.phase += w.freq * (1.0 + 0.01 * std::sin (w.vib)) * dt; if (w.phase >= 1) w.phase -= 1;
            const double v = std::sin (2 * kPi * w.phase) * w.env * 0.05;
            l += v * std::sqrt (0.5 * (1 - w.pan));
            r += v * std::sqrt (0.5 * (1 + w.pan));
        }

        // the floor thuds as people jump on the kick
        thumpEnv *= thumpDecay;
        thumpPhase += 52.0 * dt; if (thumpPhase >= 1) thumpPhase -= 1;
        const double th = thumpLp.process (std::sin (2 * kPi * thumpPhase) * thumpEnv * 0.05 * set.nearness);
        l += th; r += th;

        l *= level; r *= level;
        if (set.muffleHz > 0) { l = muffle[0].process (l) * 0.6; r = muffle[1].process (r) * 0.6; }
        outL[i] += (float) l;
        outR[i] += (float) r;
        roomSend[i] += (float) ((l + r) * 0.35);
    }
}

// ================================================================ Engine
bool Engine::ConfigKey::operator!= (const ConfigKey& o) const
{
    return venue != o.venue || view != o.view || size != o.size || decay != o.decay || air != o.air || bass != o.bass || width != o.width;
}

Engine::Engine()
{
    const auto* defs = paramDefs();
    for (int i = 0; i < NumParams; ++i) values[(size_t) i] = defs[i].def;
}

Engine::ConfigKey Engine::currentKey() const
{
    auto q = [] (float v, float step) { return std::round (v / step) * step; };
    return { (int) std::lround (values[Venue]), (int) std::lround (values[View]), q (values[Size], 0.02f), q (values[Decay], 0.01f),
             q (values[Air], 0.01f), q (values[BassBuild], 0.01f), 1.0f };
}

void Engine::prepare (double sampleRate, int block)
{
    fs = sampleRate;
    maxBlock = std::max (16, block);
    for (auto& l : spkLine) l.init ((int) (0.45 * fs) + 64);
    pre.init ((int) (0.2 * fs) + 8);
    static const int diffLen[4] = { 142, 107, 379, 277 };
    for (int i = 0; i < 4; ++i) { diff[i].init ((int) (diffLen[i] * fs / 44100.0) + 4); diff[i].len = (int) (diffLen[i] * fs / 44100.0); diff[i].g = 0.62; }
    for (auto& l : line) l.init ((int) (0.25 * fs) + 64);
    slapLine.init ((int) (1.0 * fs) + 8);
    wetL.assign ((size_t) maxBlock, 0); wetR.assign ((size_t) maxBlock, 0);
    crowdSend.assign ((size_t) maxBlock, 0);
    dryL.assign ((size_t) maxBlock, 0); dryR.assign ((size_t) maxBlock, 0);

    analyser.prepare (fs);
    crowd.prepare (fs, maxBlock);

    for (auto* s : { &mix, &outGain, &roomLvl, &erLvl, &drive, &widthS, &monoS, &monGain, &lateG, &slapG, &bypassS }) s->setTime (fs, 0.03);
    bypassS.setTime (fs, 0.02);
    swapFade.setTime (fs, 0.04);
    aRms = onePoleCoef (fs, 2.0);
    aLimRel = onePoleCoef (fs, 0.15);
    aMatch = onePoleCoef (fs, 0.6);

    // high-pass + presence lift: a rough loudness weighting for Level Match
    for (int c = 0; c < 2; ++c)
    {
        // K-weighting (ITU-R BS.1770 pre-filter): a +4 dB shelf above ~1.5 kHz and a 38 Hz high-pass
        kIn[c][0].highShelf (fs, 1500, 4.0); kOut[c][0].highShelf (fs, 1500, 4.0);
        kIn[c][1].highpass (fs, 38, 0.5); kOut[c][1].highpass (fs, 38, 0.5);
    }
    splitA = std::exp (-2.0 * kPi * 400.0 / fs);
    configured = false;
    reset();
}

void Engine::reset()
{
    for (auto& l : spkLine) l.clear();
    pre.clear();
    for (auto& d : diff) d.d.clear();
    for (auto& l : line) l.clear();
    slapLine.clear();
    for (int c = 0; c < 2; ++c)
    {
        for (auto& b : paHp[c]) b.reset();
        for (auto& b : paTop[c]) b.reset();
        paSub[c].reset(); paMid[c].reset(); paHorn[c].reset();
        offAxisF[c][0].reset(); offAxisF[c][1].reset();
        airShelf[c].reset(); airLp[c].reset(); erLp[c].reset();
        bass[c].reset(); occl[c][0].reset(); occl[c][1].reset(); monHp[c].reset();
        for (int k = 0; k < 2; ++k) { kIn[c][k].reset(); kOut[c][k].reset(); }
    }
    slapLp.reset();
    std::fill (std::begin (lpState), std::end (lpState), 0.0);
    std::fill (std::begin (splitState), std::end (splitState), 0.0);
    rmsIn = rmsOut = 0; matchCur = 1; limGain = 1;
    analyser.reset();
    crowd.reset();
    lastBeats = lastDrops = 0;

    mix.snap (values[Mix]);
    outGain.snap (dbToGain (values[OutGain]));
    roomLvl.snap (dbToGain (values[RoomLevel]));
    erLvl.snap (dbToGain (values[Early]));
    drive.snap (values[PaDrive]);
    widthS.snap (values[Width]);
    monoS.snap (values[MonoPa] > 0.5f ? 1 : 0);
    bypassS.snap (values[Bypass] > 0.5f ? 1 : 0);
    swapFade.snap (1);
    swapPending = false;
    configure();
    monGain.snap (ac.monitorGain);
    lateG.snap (ac.lateGain);
    slapG.snap (ac.slapGain);
    paColourCur = -1;
    designPa();
}

void Engine::designPa()
{
    const double c = std::clamp ((double) values[PaColour], 0.0, 1.0);
    const double sub = values[Sub];
    if (std::fabs (c - paColourCur) < 1e-4 && std::fabs (sub - subCur) < 1e-4 && configured) return;
    paColourCur = c; subCur = sub;
    const auto& pa = venue (venueIdx).pa;
    const double hp = 10.0 + (pa.hpHz - 10.0) * c;
    const double top = std::min (fs * 0.45, 22000.0 * (1 - c) + pa.topHz * c);
    for (int ch = 0; ch < 2; ++ch)
    {
        paHp[ch][0].redesign ([&] (Biquad& b) { b.highpass (fs, hp, 0.54); });
        paHp[ch][1].redesign ([&] (Biquad& b) { b.highpass (fs, hp, 1.31); });
        paSub[ch].redesign ([&] (Biquad& b) { b.peak (fs, pa.subHz, 0.9, pa.subDb * c + sub); });
        paMid[ch].redesign ([&] (Biquad& b) { b.peak (fs, pa.midHz, pa.midQ, pa.midDb * c); });
        paHorn[ch].redesign ([&] (Biquad& b) { b.peak (fs, pa.hornHz, 1.2, pa.hornDb * c); });
        paTop[ch][0].redesign ([&] (Biquad& b) { b.lowpass (fs, top, 0.54); });
        paTop[ch][1].redesign ([&] (Biquad& b) { b.lowpass (fs, top, 1.31); });
    }
}

void Engine::configure()
{
    key = currentKey();
    const bool venueChanged = ! configured || venueIdx != key.venue;
    venueIdx = std::clamp (key.venue, 0, kNumVenues - 1);
    viewIdx = std::clamp (key.view, 0, kNumViews - 1);
    const Room room = makeRoom (venueIdx, key.size);
    const Listener lis = listenerAt (room, viewIdx);
    AcousticsSettings s;
    s.decayMul = key.decay; s.airMul = key.air; s.bassBuildMul = key.bass; s.width = 1.0;
    ac = computeAcoustics (room, lis, s);

    for (int sp = 0; sp < 2; ++sp)
        for (int e = 0; e < 2; ++e)
        {
            dirDelayCur[sp][e] = std::max (1.0, ac.dirDelayMs[sp][e] * 0.001 * fs + 1.0);
            dirGainCur[sp][e] = ac.dirGain[sp][e] * dbToGain (ac.offAxisBroadDb[sp]);
            offAxisF[sp][e].redesign ([&] (Biquad& b) { b.highShelf (fs, 2500, ac.offAxisDb[sp]); });
        }
    for (int c = 0; c < 2; ++c)
    {
        airShelf[c].redesign ([&] (Biquad& b) { b.highShelf (fs, 6000, ac.airShelfDb); });
        airLp[c].redesign ([&] (Biquad& b) { b.lowpass (fs, std::min (fs * 0.45, ac.airLpHz), 0.707); });
        erLp[c].redesign ([&] (Biquad& b) { b.lowpass (fs, std::min (fs * 0.45, ac.erLpHz), 0.707); });
        bass[c].redesign ([&] (Biquad& b) { b.peak (fs, ac.bassHz, 1.3, ac.bassDb); });
        if (ac.occlusionLpHz > 0)
        {
            occl[c][0].redesign ([&] (Biquad& b) { b.lowpass (fs, ac.occlusionLpHz, 0.707); });
            occl[c][1].redesign ([&] (Biquad& b) { b.lowpass (fs, ac.occlusionLpHz * 1.4, 0.707); });
        }
        else { unity (occl[c][0]); unity (occl[c][1]); }
        monHp[c].redesign ([&] (Biquad& b) { b.highpass (fs, 70, 0.707); });
    }
    occlGainCur = dbToGain (ac.occlusionDb);

    taps.clear();
    const double maxTap = 0.44 * fs;
    for (const auto& t : ac.taps)
    {
        const double d = t.delayMs * 0.001 * fs + 1.0;
        if (d < maxTap) taps.push_back ({ t.spk, d, t.gainL, t.gainR });
    }

    // late reverb: line lengths from the room's size, two-band decay per line
    static const double baseMs[kLines] = { 29.7, 37.1, 41.1, 43.7, 53.3, 59.9, 67.7, 73.1 };
    const double w6k = 2.0 * kPi * std::min (6000.0, fs * 0.4) / fs;
    for (int i = 0; i < kLines; ++i)
    {
        lineLen[i] = std::min (0.24 * fs, baseMs[i] * ac.fdnScale * 0.001 * fs);
        const double sec = lineLen[i] / fs;
        gMid[i] = std::pow (10.0, -3.0 * sec / std::max (0.05, ac.rtMid));
        gLow[i] = std::pow (10.0, -3.0 * sec / std::max (0.05, ac.rtLow));
        const double gHigh = std::pow (10.0, -3.0 * sec / std::max (0.05, ac.rtHigh));
        dampA[i] = onePoleForGain (w6k, std::min (1.0, gHigh / gMid[i]));
    }
    lateG.target = ac.lateGain;
    slapG.target = ac.slapGain;
    slapLp.redesign ([&] (Biquad& b) { b.lowpass (fs, 2200, 0.707); });
    monGain.target = ac.monitorGain;
    configured = true;
    if (venueChanged) { paColourCur = -1; designPa(); }
}

void Engine::process (const float* inL, const float* inR, float* outL, float* outR, int numSamples)
{
    int pos = 0;
    while (pos < numSamples)
    {
        const int n = std::min (maxBlock, numSamples - pos);
        processChunk (inL + pos, inR + pos, outL + pos, outR + pos, n);
        pos += n;
    }
}

void Engine::processChunk (const float* inL, const float* inR, float* outL, float* outR, int n)
{
    // ---- parameters
    const ConfigKey want = currentKey();
    if (want != key)
    {
        const bool structural = want.venue != key.venue || want.view != key.view || want.size != key.size;
        if (structural) { swapPending = true; swapFade.target = 0; }
        else if (! swapPending) configure();   // decay / air / bass: retune in place
    }
    if (swapPending && swapFade.v <= 0.0)
    {
        configure();
        for (auto& l : spkLine) l.clear();
        pre.clear();
        for (auto& d : diff) d.d.clear();
        for (auto& l : line) l.clear();
        slapLine.clear();
        std::fill (std::begin (lpState), std::end (lpState), 0.0);
        std::fill (std::begin (splitState), std::end (splitState), 0.0);
        lateG.snap (ac.lateGain); slapG.snap (ac.slapGain); monGain.snap (ac.monitorGain);
        swapPending = false;
        swapFade.target = 1;
    }
    designPa();
    mix.target = values[Mix];
    outGain.target = dbToGain (values[OutGain]);
    roomLvl.target = dbToGain (values[RoomLevel]);
    erLvl.target = dbToGain (values[Early]);
    drive.target = values[PaDrive];
    widthS.target = values[Width];
    monoS.target = values[MonoPa] > 0.5f ? 1 : 0;
    bypassS.target = values[Bypass] > 0.5f ? 1 : 0;
    const bool levelMatch = values[LevelMatch] > 0.5f;
    const bool safety = values[Safety] > 0.5f;

    // ---- keep a copy of the input (in-place safe)
    std::copy (inL, inL + n, dryL.begin());
    std::copy (inR, inR + n, dryR.begin());

    // ---- music analysis drives the crowd and the light show
    analyser.process (dryL.data(), dryR.data(), n, features);
    const int b = features.beats.load(), d = features.drops.load();
    const double musicLevel = features.low.load();
    if (b != lastBeats) { crowd.onBeat (std::min (1.0, musicLevel * 1.5)); lastBeats = b; }
    if (d != lastDrops) { crowd.onDrop(); lastDrops = d; }

    Crowd::Settings cs;
    cs.levelDb = values[CrowdLevel];
    cs.size = values[CrowdSize]; cs.energy = values[CrowdEnergy]; cs.react = values[CrowdReact];
    cs.nearness = ac.crowdNearness; cs.muffleHz = ac.crowdMuffleHz;
    crowd.setSettings (cs);
    std::fill (crowdSend.begin(), crowdSend.begin() + n, 0.0f);
    std::fill (wetL.begin(), wetL.begin() + n, 0.0f);
    std::fill (wetR.begin(), wetR.begin() + n, 0.0f);
    // crowd goes into the wet buffers' own temporary first, mixed later
    std::vector<float>& cL = wetL; std::vector<float>& cR = wetR;
    crowd.process (cL.data(), cR.data(), crowdSend.data(), n, musicLevel);

    const double modInc = 2.0 * kPi * 0.6 / fs;
    float peakIn = 0, peakOut = 0;
    for (int i = 0; i < n; ++i)
    {
        const double xl = dryL[(size_t) i], xr = dryR[(size_t) i];
        peakIn = std::max (peakIn, (float) std::max (std::fabs (xl), std::fabs (xr)));

        // ---- the PA: voicing, drive, optional mono
        const double mono = monoS.next();
        double p[2] = { xl + (0.5 * (xl + xr) - xl) * mono, xr + (0.5 * (xl + xr) - xr) * mono };
        const double dr = drive.next();
        for (int c = 0; c < 2; ++c)
        {
            double v = paHp[c][1].process (paHp[c][0].process (p[c]));
            v = paHorn[c].process (paMid[c].process (paSub[c].process (v)));
            v = paTop[c][1].process (paTop[c][0].process (v));
            if (dr > 1e-3)
            {
                const double g = 1.0 + 7.0 * dr;
                const double sat = std::tanh (g * v) / g * std::sqrt (g);
                v += (sat - v) * std::min (1.0, dr * 4.0);
            }
            p[c] = v;
            spkLine[c].push (v);
        }

        // ---- direct sound: each speaker into each ear
        double dl = 0, drr = 0;
        for (int sp = 0; sp < 2; ++sp)
        {
            dl += offAxisF[sp][0].process (spkLine[sp].read (dirDelayCur[sp][0])) * dirGainCur[sp][0];
            drr += offAxisF[sp][1].process (spkLine[sp].read (dirDelayCur[sp][1])) * dirGainCur[sp][1];
        }
        dl = airLp[0].process (airShelf[0].process (dl));
        drr = airLp[1].process (airShelf[1].process (drr));

        // ---- early reflections
        double el = 0, er = 0;
        for (const auto& t : taps)
        {
            const double s = spkLine[t.spk].read (t.delay);
            el += s * t.gl; er += s * t.gr;
        }
        const double eg = erLvl.next();
        el = erLp[0].process (el) * eg;
        er = erLp[1].process (er) * eg;

        // ---- late reverb (8-line FDN, Householder feedback)
        const double pm = 0.5 * (p[0] + p[1]);
        pre.push (pm + crowdSend[(size_t) i]);
        double x = pre.read (std::max (1.0, ac.preDelayMs * 0.001 * fs));
        for (auto& df : diff) x = df.process (x);
        modPhase += modInc; if (modPhase > 2 * kPi) modPhase -= 2 * kPi;
        double o[kLines], sum = 0;
        for (int k = 0; k < kLines; ++k)
        {
            const double mod = k < 4 ? std::sin (modPhase + k * 1.7) * 0.0004 * fs : 0.0;
            double y = line[k].read (std::max (2.0, lineLen[k] + mod));
            // two-band decay: lows below ~400 Hz decay with rtLow, the rest with rtMid, darkening towards rtHigh
            splitState[k] = (1 - splitA) * y + splitA * splitState[k];
            const double lo = splitState[k], hi = y - lo;
            lpState[k] = (1 - dampA[k]) * hi + dampA[k] * lpState[k];
            o[k] = gLow[k] * lo + gMid[k] * lpState[k];
            sum += o[k];
        }
        const double hh = sum * (2.0 / kLines);
        static const double sgn[kLines] = { 1, -1, 1, 1, -1, 1, -1, -1 };
        for (int k = 0; k < kLines; ++k) line[k].push (o[k] - hh + x * sgn[k] * 0.35);
        const double lg = lateG.next() * roomLvl.next();
        double ll = (o[0] - o[2] + o[4] - o[6] + 0.5 * (o[1] + o[5])) * 0.5 * lg;
        double lr = (o[1] - o[3] + o[5] - o[7] + 0.5 * (o[2] + o[6])) * 0.5 * lg;

        // ---- distant slap (hillside, cliffs, the end of the tunnel)
        slapLine.push (pm);
        const double sg = slapG.next();
        if (sg > 1e-5)
        {
            const double sd = std::max (2.0, ac.slapMs * 0.001 * fs);
            const double s1 = slapLp.process (slapLine.read (sd));
            ll += s1 * sg; lr += slapLine.read (sd + 0.007 * fs) * sg * 0.8;
        }

        // ---- booth monitors / side fills: close, dry, clear
        const double mg = monGain.next();
        double ml = 0, mr = 0;
        if (mg > 1e-4) { ml = monHp[0].process (p[0]) * mg * 0.6; mr = monHp[1].process (p[1]) * mg * 0.6; }

        double wl = dl + el + ll + ml, wr = drr + er + lr + mr;

        // ---- the room's bass, walls in the way
        wl = bass[0].process (wl); wr = bass[1].process (wr);

        // ---- width
        const double w = widthS.next();
        const double mid = 0.5 * (wl + wr), side = 0.5 * (wl - wr) * w;
        wl = mid + side; wr = mid - side;

        // ---- level match (loudness of the venue vs the dry input), measured before any wall in the
        // way so that "outside the door" still sounds as far away as it is
        // (BS.1770 style: K-weighted, channel powers summed)
        const double kil = kIn[0][1].process (kIn[0][0].process (xl)), kir = kIn[1][1].process (kIn[1][0].process (xr));
        const double kol = kOut[0][1].process (kOut[0][0].process (wl)), kor = kOut[1][1].process (kOut[1][0].process (wr));
        const double pin = 0.5 * (kil * kil + kir * kir), pout = 0.5 * (kol * kol + kor * kor);
        rmsIn = pin + aRms * (rmsIn - pin);
        rmsOut = pout + aRms * (rmsOut - pout);
        double target = 1.0;
        if (levelMatch)
        {
            if (rmsIn > 1e-8 && rmsOut > 1e-10) target = std::clamp (std::sqrt (rmsIn / rmsOut), 0.125, 8.0);
            else target = matchCur;   // hold through silence
        }
        matchCur = target + aMatch * (matchCur - target);
        const double fade = swapFade.next();
        wl *= matchCur * fade; wr *= matchCur * fade;
        if (ac.occlusionLpHz > 0)
        {
            wl = occl[0][1].process (occl[0][0].process (wl));
            wr = occl[1][1].process (occl[1][0].process (wr));
        }
        wl *= occlGainCur; wr *= occlGainCur;

        // ---- crowd on top (already in wetL/R), mix, output
        wl += wetL[(size_t) i]; wr += wetR[(size_t) i];
        const double m = mix.next(), og = outGain.next();
        double yl = (xl * (1 - m) + wl * m) * og;
        double yr = (xr * (1 - m) + wr * m) * og;

        if (safety)
        {
            const double pk = std::max (std::fabs (yl), std::fabs (yr));
            const double ceil = 0.966;   // -0.3 dBFS
            const double tg = pk > ceil ? ceil / pk : 1.0;
            limGain = tg < limGain ? tg : tg + aLimRel * (limGain - tg);
            yl *= limGain; yr *= limGain;
        }
        else limGain = 1.0;

        const double by = bypassS.next();
        yl = yl + (xl - yl) * by;
        yr = yr + (xr - yr) * by;
        if (! std::isfinite (yl) || ! std::isfinite (yr)) { yl = xl; yr = xr; }
        outL[i] = (float) yl;
        outR[i] = (float) yr;
        peakOut = std::max (peakOut, (float) std::max (std::fabs (yl), std::fabs (yr)));
    }
    inPeak.store (std::max (inPeak.load(), peakIn));
    outPeak.store (std::max (outPeak.load(), peakOut));
    matchGainDb.store ((float) gainToDb (matchCur));
    limiterDb.store ((float) gainToDb (limGain));
}
} // namespace vv
