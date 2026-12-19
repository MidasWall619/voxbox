// RSP-550 emulation engine: shared constants and small helpers.
// The engine always runs at the hardware rate of 48 kHz; the plugin layer
// resamples host audio to and from this rate.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace rsp {

constexpr double kSampleRate = 48000.0;
constexpr float kFs = 48000.0f;
constexpr float kPi = 3.14159265358979f;
constexpr double kPiD = 3.14159265358979323846;
constexpr float kTwoPi = 6.28318530717959f;

inline float dbToGain (float db) { return std::pow (10.0f, db / 20.0f); }
inline float gainToDb (float g) { return 20.0f * std::log10 (std::max (g, 1.0e-9f)); }
inline float clampf (float v, float lo, float hi) { return std::min (hi, std::max (lo, v)); }
inline float msToSamples (float ms) { return ms * 0.001f * kFs; }

// Percent parameter (0..100) to 0..1.
inline float pct (int v) { return static_cast<float> (v) * 0.01f; }

// Hardware "Rate 1..100%" to Hz. The manuals give no Hz figures; this
// exponential law (0.05 Hz .. 10 Hz) is an assumption to be replaced by
// measurements of the unit.
inline float rateToHz (int rate, float minHz = 0.05f, float maxHz = 10.0f)
{
    const float t = clampf ((static_cast<float> (rate) - 1.0f) / 99.0f, 0.0f, 1.0f);
    return minHz * std::pow (maxHz / minHz, t);
}

// Hardware "1..100%" time constants (rise/fall/release) to seconds. Assumed law.
inline float pctToSeconds (int v, float minS, float maxS)
{
    const float t = clampf ((static_cast<float> (v) - 1.0f) / 99.0f, 0.0f, 1.0f);
    return minS * std::pow (maxS / minS, t);
}

// One-pole coefficient for a time constant in seconds.
inline float onePoleCoef (float seconds)
{
    if (seconds <= 0.0f) return 0.0f;
    return std::exp (-1.0f / (seconds * kFs));
}

// Simple linear parameter smoother (avoids zipper noise when values change;
// the hardware's firmware also ramps most parameter changes).
struct Smoothed
{
    float current = 0.0f, target = 0.0f, step = 0.0f;
    int remaining = 0;
    void reset (float v) { current = target = v; remaining = 0; }
    void set (float v, int rampSamples = 480)
    {
        target = v;
        if (rampSamples <= 0) { current = v; remaining = 0; return; }
        remaining = rampSamples;
        step = (target - current) / static_cast<float> (rampSamples);
    }
    float next()
    {
        if (remaining > 0) { current += step; if (--remaining == 0) current = target; }
        return current;
    }
};

// Denormal guard.
inline float flushDenormal (float v) { return std::abs (v) < 1.0e-20f ? 0.0f : v; }

} // namespace rsp
