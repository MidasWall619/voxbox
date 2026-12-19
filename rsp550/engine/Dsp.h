// RSP-550 emulation engine: DSP building blocks shared by the algorithms.
#pragma once

#include "Common.h"
#include <array>
#include <vector>

namespace rsp {

// ---------------------------------------------------------------------------
// Biquad (RBJ cookbook), transposed direct form II.
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    float z1 = 0, z2 = 0;

    void reset() { z1 = z2 = 0; }
    float process (float x)
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        z1 = flushDenormal (z1); z2 = flushDenormal (z2);
        return y;
    }
    void setNormalized (double B0, double B1, double B2, double A0, double A1, double A2)
    {
        b0 = float (B0 / A0); b1 = float (B1 / A0); b2 = float (B2 / A0);
        a1 = float (A1 / A0); a2 = float (A2 / A0);
    }
    void bypass() { b0 = 1; b1 = b2 = a1 = a2 = 0; }
    void lowPass (float f, float q = 0.7071f)
    {
        const double w = 2.0 * kPiD * clampf (f, 10.0f, 23000.0f) / kSampleRate, c = std::cos (w), s = std::sin (w), al = s / (2.0 * q);
        setNormalized ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void highPass (float f, float q = 0.7071f)
    {
        const double w = 2.0 * kPiD * clampf (f, 10.0f, 23000.0f) / kSampleRate, c = std::cos (w), s = std::sin (w), al = s / (2.0 * q);
        setNormalized ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void bandPass (float f, float q)
    {
        const double w = 2.0 * kPiD * clampf (f, 10.0f, 23000.0f) / kSampleRate, c = std::cos (w), s = std::sin (w), al = s / (2.0 * q);
        setNormalized (al, 0, -al, 1 + al, -2 * c, 1 - al);
    }
    void peak (float f, float q, float gainDb)
    {
        const double A = std::pow (10.0, gainDb / 40.0), w = 2.0 * kPiD * f / kSampleRate, c = std::cos (w), s = std::sin (w), al = s / (2.0 * q);
        setNormalized (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    void lowShelf (float f, float gainDb, float slope = 1.0f)
    {
        const double A = std::pow (10.0, gainDb / 40.0), w = 2.0 * kPiD * f / kSampleRate, c = std::cos (w), s = std::sin (w);
        const double al = s / 2.0 * std::sqrt ((A + 1 / A) * (1 / slope - 1) + 2), sa = 2 * std::sqrt (A) * al;
        setNormalized (A * ((A + 1) - (A - 1) * c + sa), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - sa),
                       (A + 1) + (A - 1) * c + sa, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - sa);
    }
    void highShelf (float f, float gainDb, float slope = 1.0f)
    {
        const double A = std::pow (10.0, gainDb / 40.0), w = 2.0 * kPiD * f / kSampleRate, c = std::cos (w), s = std::sin (w);
        const double al = s / 2.0 * std::sqrt ((A + 1 / A) * (1 / slope - 1) + 2), sa = 2 * std::sqrt (A) * al;
        setNormalized (A * ((A + 1) + (A - 1) * c + sa), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - sa),
                       (A + 1) - (A - 1) * c + sa, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - sa);
    }
};

// One-pole low-pass / high-pass.
struct OnePole
{
    float a = 0, z = 0;
    void setLowPass (float f) { a = std::exp (-kTwoPi * clampf (f, 1.0f, 23000.0f) / kFs); }
    float lp (float x) { z = flushDenormal (x + a * (z - x)); return z; }
    float hp (float x) { return x - lp (x); }
    void reset() { z = 0; }
};

// ---------------------------------------------------------------------------
// Delay line with fractional (cubic Hermite) reads.
struct DelayLine
{
    std::vector<float> buf;
    int mask = 0, w = 0;

    void init (float maxMs)
    {
        int n = 1;
        const int need = static_cast<int> (msToSamples (maxMs)) + 8;
        while (n < need) n <<= 1;
        buf.assign (static_cast<size_t> (n), 0.0f);
        mask = n - 1; w = 0;
    }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); }
    void push (float x) { buf[static_cast<size_t> (w)] = x; w = (w + 1) & mask; }
    // Delay in samples, >= 1 (the sample pushed last is at delay 1).
    float readInt (int d) const { return buf[static_cast<size_t> ((w - d) & mask)]; }
    float read (float d) const
    {
        d = clampf (d, 1.0f, static_cast<float> (mask - 4));
        const int i = static_cast<int> (d);
        const float f = d - static_cast<float> (i);
        const float xm1 = readInt (i - 1 < 1 ? 1 : i - 1), x0 = readInt (i), x1 = readInt (i + 1), x2 = readInt (i + 2);
        const float c1 = 0.5f * (x1 - xm1), c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2, c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * f + c2) * f + c1) * f + x0;
    }
    float readMs (float ms) const { return read (msToSamples (ms)); }
};

// Schroeder allpass with a fixed delay.
struct Allpass
{
    DelayLine d; int len = 1; float g = 0.5f;
    void init (int samples, float gain) { d.init (static_cast<float> (samples + 4) * 1000.0f / kFs); len = samples; g = gain; }
    float process (float x)
    {
        const float delayed = d.readInt (len);
        const float v = x + g * delayed;
        d.push (v);
        return delayed - g * v;
    }
    void clear() { d.clear(); }
};

// ---------------------------------------------------------------------------
// LFO with triangle and sine shapes.
struct Lfo
{
    float phase = 0, inc = 0;
    bool sine = false;
    void setHz (float hz) { inc = hz / kFs; }
    void setPhase (float p) { phase = p - std::floor (p); }
    // Returns -1..1.
    float next()
    {
        const float p = phase;
        phase += inc; if (phase >= 1.0f) phase -= 1.0f;
        return shape (p);
    }
    float shape (float p) const
    {
        if (sine) return std::sin (kTwoPi * p);
        const float t = p + 0.25f; const float q = t - std::floor (t);
        return 4.0f * std::abs (q - 0.5f) - 1.0f;
    }
    float valueAtOffset (float offset) const { const float p = phase + offset; return shape (p - std::floor (p)); }
};

// ---------------------------------------------------------------------------
// Envelope follower (peak, separate attack and release).
struct EnvFollower
{
    float env = 0, att = 0, rel = 0;
    void set (float attackS, float releaseS) { att = onePoleCoef (attackS); rel = onePoleCoef (releaseS); }
    float process (float x)
    {
        const float a = std::abs (x);
        const float c = a > env ? att : rel;
        env = flushDenormal (a + c * (env - a));
        return env;
    }
};

// ---------------------------------------------------------------------------
// Value tables taken from the Algorithm Guide's ranges.
namespace tables {
// 3-band EQ middle frequency, 15 steps 250 Hz .. 6.3 kHz (ISO third-octave series).
inline float eqMidHz (int i)
{
    static const float t[15] = { 250, 315, 400, 500, 630, 800, 1000, 1250, 1600, 2000, 2500, 3150, 4000, 5000, 6300 };
    return t[std::clamp (i, 0, 14)];
}
// HF Damp frequency, 8 steps 2.0 .. 10 kHz.
inline float hfDampHz (int i)
{
    static const float t[8] = { 2000, 2500, 3150, 4000, 5000, 6300, 8000, 10000 };
    return t[std::clamp (i, 0, 7)];
}
// HF Damp level, 5 steps: -9 .. -1 dB then Thru. Intermediate values assumed.
inline float hfDampDb (int i)
{
    static const float t[5] = { -9, -6, -3, -1, 0 };
    return t[std::clamp (i, 0, 4)];
}
// Reverb/feedback filters: LPF 1.0 .. 20 kHz + Thru (index 14 = Thru).
inline float lpfHz (int i)
{
    static const float t[15] = { 1000, 1250, 1600, 2000, 2500, 3150, 4000, 5000, 6300, 8000, 10000, 12500, 16000, 20000, 0 };
    return t[std::clamp (i, 0, 14)];
}
// HPF Thru + 32 .. 800 Hz (index 0 = Thru).
inline float hpfHz (int i)
{
    static const float t[16] = { 0, 32, 40, 50, 63, 80, 100, 125, 160, 200, 250, 315, 400, 500, 630, 800 };
    return t[std::clamp (i, 0, 15)];
}
// Feedback HPF Thru + 20 .. 250 Hz (index 0 = Thru).
inline float fbHpfHz (int i)
{
    static const float t[13] = { 0, 20, 25, 32, 40, 50, 63, 80, 100, 125, 160, 200, 250 };
    return t[std::clamp (i, 0, 12)];
}
// Crossover 400 Hz .. 4 kHz.
// Crossover Frequency 0..8 = 400 Hz .. 4 kHz (9 steps; spacing assumed geometric).
inline float crossoverHz (int i)
{
    static const float t[9] = { 400, 530, 710, 950, 1300, 1700, 2200, 3000, 4000 };
    return t[std::clamp (i, 0, 8)];
}
// Gate step laws. End points are from the Algorithm Guide; the curve between
// them is assumed exponential until measured.
inline float expStep (int i, int lo, int hi, float a, float b)
{
    const float t = static_cast<float> (std::clamp (i, lo, hi) - lo) / static_cast<float> (hi - lo);
    return a * std::pow (b / a, t);
}
inline float gateHoldMs (int i) { return expStep (i, 0, 127, 100.0f, 7500.0f); }    // 100 ms .. 7.5 s
inline float gateAttackMs (int i) { return expStep (i, 1, 78, 10.0f, 1200.0f); }    // 10 ms .. 1.2 s
inline float gateReleaseMs (int i) { return expStep (i, 1, 121, 10.0f, 7500.0f); }  // 10 ms .. 7.5 s
// Reverb time index 1..247 to seconds, 0.1 .. 480 s. The unit's exact curve is
// unknown; this piecewise law hits both end points with 247 steps.
inline float reverbTimeS (int i)
{
    i = std::clamp (i, 1, 247);
    if (i <= 100) return 0.1f * static_cast<float> (i);                  // 0.1 .. 10.0 s
    if (i <= 140) return 10.0f + 0.5f * static_cast<float> (i - 100);    // .. 30 s
    if (i <= 210) return 30.0f + 1.0f * static_cast<float> (i - 140);    // .. 100 s
    return 100.0f + (380.0f / 37.0f) * static_cast<float> (i - 210);     // .. 480 s
}
} // namespace tables

// ---------------------------------------------------------------------------
// The unit's 3-band equalizer: low shelf 200 Hz, parametric mid, high shelf 8 kHz.
struct Eq3
{
    Biquad lo[2], mid[2], hi[2];
    float total = 1.0f;
    bool on = true;
    void set (int highIdx, int midFreqIdx, int midIdx, int lowIdx, int totalIdx)
    {
        auto db = [] (int v) { return (static_cast<float> (v) - 24.0f) * 0.5f; };
        for (int c = 0; c < 2; ++c)
        {
            lo[c].lowShelf (200.0f, db (lowIdx));
            mid[c].peak (tables::eqMidHz (midFreqIdx), 1.4f, db (midIdx));
            hi[c].highShelf (8000.0f, db (highIdx));
        }
        total = dbToGain (db (totalIdx));
    }
    float process (int ch, float x)
    {
        if (! on) return x;
        return hi[ch].process (mid[ch].process (lo[ch].process (x))) * total;
    }
    void reset() { for (int c = 0; c < 2; ++c) { lo[c].reset(); mid[c].reset(); hi[c].reset(); } }
};

// High-frequency damping used inside feedback loops: a high shelf at the
// chosen frequency with the chosen (negative) gain.
struct HfDamp
{
    Biquad f;
    bool thru = true;
    void set (int freqIdx, int levelIdx)
    {
        const float db = tables::hfDampDb (levelIdx);
        thru = db >= 0.0f;
        if (! thru) f.highShelf (tables::hfDampHz (freqIdx), db, 0.7f);
    }
    float process (float x) { return thru ? x : f.process (x); }
    void reset() { f.reset(); }
};

// Constant-power pan, 0..100 (0 = left, 50 = centre, 100 = right).
inline void panGains (int pan, float& l, float& r)
{
    const float p = clampf (pct (pan), 0.0f, 1.0f) * 0.5f * kPi;
    l = std::cos (p); r = std::sin (p);
}

// Linkwitz-Riley 4th-order crossover split.
struct Crossover
{
    Biquad lp1, lp2, hp1, hp2;
    void set (float f) { lp1.lowPass (f); lp2.lowPass (f); hp1.highPass (f); hp2.highPass (f); }
    void process (float x, float& low, float& high) { low = lp2.process (lp1.process (x)); high = hp2.process (hp1.process (x)); }
};

// Soft clip used for converter and analog stage overload.
inline float softClip (float x)
{
    if (x > 1.0f) return 1.0f;
    if (x < -1.0f) return -1.0f;
    return x;
}

} // namespace rsp
