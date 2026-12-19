// Larger effect blocks reused by several algorithms.
#pragma once
#include "Dsp.h"

namespace rsp {

// Chorus geometry shared by all chorus-type blocks (assumed until measured).
struct ChorusVoice
{
    static constexpr float kCenterMs = 3.0f;   // shortest sweep point after pre-delay
    static constexpr float kMaxDepthMs = 6.0f; // sweep width at Depth 100%
};

// ---------------------------------------------------------------------------
// Phaser: chain of first-order allpasses with resonance feedback.
struct PhaserCore
{
    int stages = 8; bool spread = false, split = false;
    float z[12] = {}; float fbState = 0;

    void reset() { std::fill (std::begin (z), std::end (z), 0.0f); fbState = 0; }
    float stage (int i, float x, float hz)
    {
        const float t = std::tan (kPi * clampf (hz, 20.0f, 20000.0f) / kFs);
        const float a = (t - 1.0f) / (t + 1.0f);
        const float y = a * x + z[i];
        z[i] = flushDenormal (x - a * y);
        return y;
    }
    float process (float x, float hz, float res)
    {
        float y = x + res * fbState;
        for (int i = 0; i < stages; ++i)
        {
            float f = hz;
            if (spread) f *= 1.0f + 0.35f * static_cast<float> (i);
            if (split && i >= 6) f *= 2.0f;
            y = stage (i, y, f);
        }
        fbState = clampf (y, -2.0f, 2.0f);
        return y;
    }
};

// ---------------------------------------------------------------------------
// Flanger: short modulated delay with resonance. "Unmixed" feeds back only the
// delayed signal; "Mixed" feeds back the sum of direct and delayed.
struct FlangerCore
{
    DelayLine d; float last = 0;
    FlangerCore() { d.init (20.0f); }
    void reset() { d.clear(); last = 0; }
    float process (float x, float delaySamples, float res, bool unmixed)
    {
        const float y = d.read (delaySamples);
        const float fbSrc = unmixed ? y : 0.5f * (x + y);
        d.push (clampf (x + res * fbSrc, -2.0f, 2.0f));
        last = y;
        return y;
    }
};

// ---------------------------------------------------------------------------
// Enhancer: high band, gently saturated and phase-shifted, added back.
struct EnhancerCore
{
    Biquad hp; Allpass ap; bool on = true; float bal = 0.5f;
    EnhancerCore() { ap.init (7, 0.5f); }
    void set (float hz, float balance) { hp.highPass (hz, 0.7071f); bal = balance; }
    void reset() { hp.reset(); ap.clear(); }
    float process (float x)
    {
        if (! on) return x;
        const float h = hp.process (x);
        const float e = ap.process (std::tanh (3.0f * h) / 3.0f + h);
        return (1.0f - bal) * x + bal * (x + 1.5f * e);
    }
};

// ---------------------------------------------------------------------------
// Pitch shifter: two read heads sweeping a delay window, crossfaded.
// High Quality uses a long window (steadier pitch, more latency);
// High Speed a short one. Window lengths are assumptions to be measured.
struct PitchShifterCore
{
    DelayLine d; float phase = 0, ratio = 1, windowS = 2400;
    PitchShifterCore() { d.init (1400.0f); }
    void reset() { d.clear(); phase = 0; }
    void set (int semis, int fine, bool highQuality)
    {
        const float st = static_cast<float> (semis) + static_cast<float> (fine) / 100.0f;
        ratio = std::pow (2.0f, clampf (st, -24.0f, 24.0f) / 12.0f);
        windowS = msToSamples (highQuality ? 60.0f : 20.0f);
    }
    // Writes x; returns the shifted signal read preDelay samples later.
    float process (float x, float preDelaySamples)
    {
        d.push (x);
        phase += (1.0f - ratio) / windowS;
        phase -= std::floor (phase);
        const float p2 = phase + 0.5f - std::floor (phase + 0.5f);
        const float a = d.read (preDelaySamples + 1.0f + phase * windowS);
        const float b = d.read (preDelaySamples + 1.0f + p2 * windowS);
        const float ga = std::sin (kPi * phase), gb = std::sin (kPi * p2);
        return a * ga + b * gb;
    }
};

// ---------------------------------------------------------------------------
// Gate on the reverb output, keyed by the input (Hall 1, Room 1, Plate 1).
struct ReverbGate
{
    float threshold = 0.1f, holdS = 0, attackC = 0, releaseC = 0, leftover = 0;
    float env = 0, gain = 0; int holdCount = 0; bool on = false;
    EnvFollower det;
    void set (int thresholdPct, float holdSeconds, float attackSeconds, float releaseSeconds, int leftoverPct)
    {
        threshold = dbToGain (-60.0f + 0.6f * static_cast<float> (thresholdPct)); // 1..100% over -60..0 dB (assumed)
        holdS = holdSeconds; attackC = onePoleCoef (attackSeconds / 4.0f); releaseC = onePoleCoef (releaseSeconds / 4.0f);
        leftover = pct (leftoverPct);
        det.set (0.0005f, 0.02f);
    }
    float next (float key)
    {
        if (! on) return 1.0f;
        const float e = det.process (key);
        if (e >= threshold) holdCount = static_cast<int> (holdS * kFs);
        const bool open = holdCount > 0;
        if (holdCount > 0) --holdCount;
        const float target = open ? 1.0f : 0.0f;
        gain = target + (open ? attackC : releaseC) * (gain - target);
        return leftover + (1.0f - leftover) * gain;
    }
};

} // namespace rsp
