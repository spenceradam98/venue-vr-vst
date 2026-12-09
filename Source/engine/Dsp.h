// Small DSP building blocks for Venue VR. Plain C++17, scalar code only (no SIMD intrinsics),
// so it runs on any x86-64 (macOS 11 Intel) or arm64 machine.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace vv
{
constexpr double kPi = 3.14159265358979323846;

inline double dbToGain (double db) { return std::pow (10.0, db / 20.0); }
inline double gainToDb (double g, double floorDb = -120.0) { return g > 0 ? std::max (floorDb, 20.0 * std::log10 (g)) : floorDb; }
inline double clampd (double x, double lo, double hi) { return x < lo ? lo : (x > hi ? hi : x); }

// RBJ biquad, transposed direct form II, double state.
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    void reset() { z1 = z2 = 0; }
    inline double process (double x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void norm (double B0, double B1, double B2, double A0, double A1, double A2)
    {
        b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0;
    }
    static double w0 (double fs, double fc) { return 2.0 * kPi * clampd (fc, 5.0, fs * 0.47) / fs; }

    void lowpass (double fs, double fc, double q)
    {
        const double w = w0 (fs, fc), c = std::cos (w), al = std::sin (w) / (2 * q);
        norm ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void highpass (double fs, double fc, double q)
    {
        const double w = w0 (fs, fc), c = std::cos (w), al = std::sin (w) / (2 * q);
        norm ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void allpass (double fs, double fc, double q)
    {
        const double w = w0 (fs, fc), c = std::cos (w), al = std::sin (w) / (2 * q);
        norm (1 - al, -2 * c, 1 + al, 1 + al, -2 * c, 1 - al);
    }
    void peak (double fs, double fc, double q, double db)
    {
        const double A = std::pow (10.0, db / 40.0), w = w0 (fs, fc), c = std::cos (w), al = std::sin (w) / (2 * q);
        norm (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    // shelves with slope S = 1
    void lowShelf (double fs, double fc, double db)
    {
        const double A = std::pow (10.0, db / 40.0), w = w0 (fs, fc), c = std::cos (w), al = std::sin (w) / 2 * std::sqrt (2.0);
        const double sa = 2 * std::sqrt (A) * al;
        norm (A * ((A + 1) - (A - 1) * c + sa), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - sa),
              (A + 1) + (A - 1) * c + sa, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - sa);
    }
    void highShelf (double fs, double fc, double db)
    {
        const double A = std::pow (10.0, db / 40.0), w = w0 (fs, fc), c = std::cos (w), al = std::sin (w) / 2 * std::sqrt (2.0);
        const double sa = 2 * std::sqrt (A) * al;
        norm (A * ((A + 1) + (A - 1) * c + sa), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - sa),
              (A + 1) - (A - 1) * c + sa, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - sa);
    }
    // keep the state when coefficients move (used for smoothed parameter changes)
    template <typename F> void redesign (F&& f) { const double s1 = z1, s2 = z2; f (*this); z1 = s1; z2 = s2; }
};

// 4th-order Linkwitz-Riley crossover: two cascaded Butterworth sections per side. LP + HP sums to
// a 2nd-order all-pass at the crossover frequency, so the split bands add back with flat magnitude.
struct LR4
{
    Biquad lp[2], hp[2];
    void set (double fs, double fc)
    {
        const double q = 0.70710678118654752;
        for (auto& b : lp) { const double z1 = b.z1, z2 = b.z2; b.lowpass (fs, fc, q); b.z1 = z1; b.z2 = z2; }
        for (auto& b : hp) { const double z1 = b.z1, z2 = b.z2; b.highpass (fs, fc, q); b.z1 = z1; b.z2 = z2; }
    }
    void reset() { for (auto& b : lp) b.reset(); for (auto& b : hp) b.reset(); }
    inline void split (double x, double& lo, double& hi)
    {
        lo = lp[1].process (lp[0].process (x));
        hi = hp[1].process (hp[0].process (x));
    }
    inline double high (double x) { return hp[1].process (hp[0].process (x)); }
};

// 8th-order Linkwitz-Riley crossover (48 dB/oct): each side is a 4th-order Butterworth squared.
// Steep slopes are what make a kill sound like a kill. LP + HP sums to a 4th-order all-pass.
struct LR8
{
    static constexpr double kQ[2] = { 0.54119610014619698, 1.30656296487637653 };   // Butterworth-4 sections
    Biquad lp[4], hp[4];
    void set (double fs, double fc)
    {
        for (int i = 0; i < 4; ++i)
        {
            const double q = kQ[i % 2];
            Biquad& a = lp[i]; Biquad& b = hp[i];
            const double az1 = a.z1, az2 = a.z2, bz1 = b.z1, bz2 = b.z2;
            a.lowpass (fs, fc, q); b.highpass (fs, fc, q);
            a.z1 = az1; a.z2 = az2; b.z1 = bz1; b.z2 = bz2;
        }
    }
    void reset() { for (auto& b : lp) b.reset(); for (auto& b : hp) b.reset(); }
    inline void split (double x, double& lo, double& hi)
    {
        lo = x; hi = x;
        for (auto& b : lp) lo = b.process (lo);
        for (auto& b : hp) hi = b.process (hi);
    }
};

// The all-pass an LR8 crossover adds at fc (two 2nd-order all-passes with the Butterworth-4 Qs).
struct LR8Allpass
{
    Biquad ap[2];
    void set (double fs, double fc)
    {
        for (int i = 0; i < 2; ++i)
        {
            const double z1 = ap[i].z1, z2 = ap[i].z2;
            ap[i].allpass (fs, fc, LR8::kQ[i]);
            ap[i].z1 = z1; ap[i].z2 = z2;
        }
    }
    void reset() { for (auto& b : ap) b.reset(); }
    inline double process (double x) { return ap[1].process (ap[0].process (x)); }
};

// The all-pass an LR4 crossover adds at fc, used to keep the low band in phase with mid + high.
struct LR4Allpass
{
    Biquad ap;
    void set (double fs, double fc) { const double z1 = ap.z1, z2 = ap.z2; ap.allpass (fs, fc, 0.70710678118654752); ap.z1 = z1; ap.z2 = z2; }
    void reset() { ap.reset(); }
    inline double process (double x) { return ap.process (x); }
};

// Topology-preserving state-variable filter (Zavalishin). Stable under fast cutoff modulation,
// which is what a one-knob sweep needs.
struct Svf
{
    double ic1 = 0, ic2 = 0;
    void reset() { ic1 = ic2 = 0; }
    // returns low-pass and high-pass for cutoff g = tan(pi fc / fs) and damping k = 1/Q
    inline void process (double x, double g, double k, double& lp, double& hp)
    {
        const double a1 = 1.0 / (1.0 + g * (g + k)), a2 = g * a1, a3 = g * a2;
        const double v3 = x - ic2;
        const double v1 = a1 * ic1 + a2 * v3;
        const double v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0 * v1 - ic1;
        ic2 = 2.0 * v2 - ic2;
        lp = v2;
        hp = x - k * v1 - v2;
    }
};

// One-pole parameter smoother.
struct Smoothed
{
    double v = 0, target = 0, a = 0.999;
    void setTime (double fs, double sec) { a = std::exp (-1.0 / (std::max (1.0e-4, sec) * fs)); }
    void snap (double x) { v = target = x; }
    inline double next() { v = target + a * (v - target); return v; }
};

// Linear slew limiter: moves toward the target by at most `step` per sample.
struct Slew
{
    double v = 0, target = 0, step = 0.01;
    void setTime (double fs, double sec) { step = 1.0 / std::max (1.0, sec * fs); }
    void snap (double x) { v = target = x; }
    inline double next()
    {
        const double d = target - v;
        v = std::fabs (d) <= step ? target : v + (d > 0 ? step : -step);
        return v;
    }
};

// Delay line with a power-of-two buffer and linear-interpolated reads.
struct DelayLine
{
    std::vector<float> buf;
    int mask = 0, pos = 0;
    void init (int maxSamples)
    {
        int n = 1; while (n < maxSamples + 2) n <<= 1;
        buf.assign ((size_t) n, 0.0f); mask = n - 1; pos = 0;
    }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); }
    inline void push (double x) { pos = (pos + 1) & mask; buf[(size_t) pos] = (float) x; }
    // delay in samples (>= 1 after a push)
    inline double read (double d) const
    {
        const int i = (int) d; const double f = d - i;
        const double a = buf[(size_t) ((pos - i) & mask)], b = buf[(size_t) ((pos - i - 1) & mask)];
        return a + f * (b - a);
    }
    inline double readInt (int d) const { return buf[(size_t) ((pos - d) & mask)]; }
};

// Schroeder all-pass diffuser.
struct Diffuser
{
    DelayLine d; int len = 1; double g = 0.6;
    void init (int maxLen) { d.init (maxLen); }
    inline double process (double x)
    {
        const double v = d.readInt (len - 1 < 0 ? 0 : len - 1);
        const double w = x + g * v;
        d.push (w);
        return v - g * w;
    }
};
} // namespace vv
