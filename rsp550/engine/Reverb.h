// Reverb core shared by the hall, room, plate, modulation and multi algorithms.
//
// Structure: pre-delay -> input diffusers -> 8-line feedback delay network
// (Householder matrix) with per-line decay set from Reverb Time and a high
// shelf set from HF Damp, plus a separate early-reflection tap set with its
// own pre-delay. Line lengths, reflection patterns and tone per type are
// first estimates; they are tuned against recordings of the unit.
#pragma once
#include "Dsp.h"

namespace rsp {

enum class ReverbType { Hall1, Hall2, Hall3, Room1, Room2, Plate1, Plate2, Generic };

class ReverbCore
{
public:
    static constexpr int kLines = 8;

    ReverbCore() { setType (ReverbType::Generic); }

    void setType (ReverbType t)
    {
        type = t;
        // Base line lengths in ms (mutually prime-ish), scaled per type.
        static const float base[kLines] = { 29.7f, 37.1f, 41.1f, 43.7f, 53.3f, 59.9f, 67.7f, 79.3f };
        float scale = 1.0f, erSpan = 60.0f; int erTaps = 12; unsigned seed = 1;
        toneShelfDb = 0; toneMidDb = 0;
        switch (t)
        {
            case ReverbType::Hall1:  scale = 1.35f; erSpan = 90; erTaps = 16; seed = 11; break;
            case ReverbType::Hall2:  scale = 1.15f; erSpan = 70; erTaps = 14; seed = 12; toneMidDb = 2.5f; break;
            case ReverbType::Hall3:  scale = 1.25f; erSpan = 80; erTaps = 18; seed = 13; toneShelfDb = 2.5f; break;
            case ReverbType::Room1:  scale = 0.45f; erSpan = 30; erTaps = 12; seed = 21; break;
            case ReverbType::Room2:  scale = 0.55f; erSpan = 35; erTaps = 12; seed = 22; toneMidDb = 2.0f; break;
            case ReverbType::Plate1: scale = 0.6f;  erSpan = 10; erTaps = 6;  seed = 31; toneShelfDb = 3.0f; break;
            case ReverbType::Plate2: scale = 0.7f;  erSpan = 10; erTaps = 6;  seed = 32; toneMidDb = 2.0f; break;
            case ReverbType::Generic: scale = 1.0f; erSpan = 50; erTaps = 10; seed = 41; break;
        }
        plate = t == ReverbType::Plate1 || t == ReverbType::Plate2;
        for (int i = 0; i < kLines; ++i)
        {
            lenS[i] = msToSamples (base[i] * scale);
            lines[i].init (base[i] * scale * 1.1f + 12.0f);
        }
        // Early reflections: deterministic pseudo-random pattern per type.
        nEr = erTaps;
        unsigned x = seed * 2654435761u;
        for (int i = 0; i < nEr; ++i)
        {
            x = x * 1664525u + 1013904223u;
            const float u = static_cast<float> ((x >> 8) & 0xFFFF) / 65535.0f;
            const float tms = erSpan * (static_cast<float> (i) + 0.3f + 0.7f * u) / static_cast<float> (nEr);
            erTime[i] = msToSamples (tms);
            erGain[i] = (0.9f - 0.6f * static_cast<float> (i) / static_cast<float> (nEr)) * ((x & 0x100) ? 1.0f : -1.0f);
            erSide[i] = (x & 0x200) ? 0 : 1;
        }
        for (int c = 0; c < 2; ++c)
        {
            toneShelf[c].highShelf (5000.0f, toneShelfDb);
            toneMid[c].peak (900.0f, 0.8f, toneMidDb);
        }
        static const int apLen[4] = { 142, 107, 379, 277 };
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 4; ++i)
                diff[c][i].init (apLen[i] + c * 23, 0.6f);
        preL.init (460.0f); preR.init (460.0f); erLine.init (460.0f + erSpan + 10.0f);
        reset();
    }

    // time: seconds; pre: ms; hff/hfl: HF Damp indices; diffusion: 0.1..1.2;
    // lpfHz/hpfHz: 0 = Thru.
    void set (float timeS, float preMs, int hff, int hfl, float diffusion, float erPreMs, float erLevel, float lpfHz = 0, float hpfHz = 0)
    {
        preS = msToSamples (preMs);
        erPreS = msToSamples (erPreMs);
        erLvl = erLevel;
        const float dampDb = tables::hfDampDb (hfl);
        const float hfRatio = dampDb >= 0 ? 1.0f : dbToGain (dampDb); // HF decay time as a fraction of the LF time
        const float dampHz = tables::hfDampHz (hff);
        const float t = std::max (timeS, 0.05f);
        for (int i = 0; i < kLines; ++i)
        {
            const float lf = std::pow (10.0f, -3.0f * lenS[i] / (t * kFs));
            const float hf = std::pow (10.0f, -3.0f * lenS[i] / (t * hfRatio * kFs));
            g[i] = lf;
            const float shelfDb = gainToDb (hf / lf);
            if (shelfDb < -0.01f && ! (plate && dampDb >= 0)) { damp[i].highShelf (dampHz, shelfDb, 0.7f); dampOn[i] = true; }
            else dampOn[i] = false;
        }
        const float d = clampf (diffusion, 0.1f, 1.2f);
        apGain = 0.35f + 0.35f * std::min (d, 1.0f);
        width = clampf (d / 1.2f, 0.0f, 1.0f);
        for (int c = 0; c < 2; ++c) for (auto& a : diff[c]) a.g = apGain;
        lpfOn = lpfHz > 0; hpfOn = hpfHz > 0;
        for (int c = 0; c < 2; ++c) { if (lpfOn) lpf[c].lowPass (lpfHz); if (hpfOn) hpf[c].highPass (hpfHz); }
    }

    void setModulation (float hz, float depthMs, bool sine) { modLfo.setHz (hz); modLfo.sine = sine; modDepth = msToSamples (depthMs); }

    void reset()
    {
        for (auto& l : lines) l.clear();
        for (auto& f : damp) f.reset();
        preL.clear(); preR.clear(); erLine.clear();
        for (int c = 0; c < 2; ++c) for (auto& a : diff[c]) a.clear();
    }

    // Produces the late reverb (tailL/R) and the early reflections (erL/R).
    void process (float inL, float inR, float& tailL, float& tailR, float& erL, float& erR)
    {
        preL.push (inL); preR.push (inR);
        float xl = preL.read (std::max (1.0f, preS)), xr = preR.read (std::max (1.0f, preS));
        for (int i = 0; i < 4; ++i) { xl = diff[0][i].process (xl); xr = diff[1][i].process (xr); }

        // Early reflections from their own pre-delay.
        erLine.push (0.5f * (inL + inR));
        erL = erR = 0;
        for (int i = 0; i < nEr; ++i)
        {
            const float y = erLine.read (erPreS + erTime[i] + 1.0f) * erGain[i];
            if (erSide[i]) erL += y; else erR += y;
        }
        erL *= erLvl * 0.5f; erR *= erLvl * 0.5f;

        // FDN.
        const float m = modDepth > 0 ? modLfo.next() : 0.0f;
        float y[kLines], sum = 0;
        for (int i = 0; i < kLines; ++i)
        {
            const float mod = modDepth > 0 ? modDepth * (1.0f + modLfo.valueAtOffset (static_cast<float> (i) / kLines)) : 0.0f;
            y[i] = (modDepth > 0 ? lines[i].read (lenS[i] - mod) : lines[i].readInt (static_cast<int> (lenS[i])));
            if (dampOn[i]) y[i] = damp[i].process (y[i]);
            y[i] *= g[i];
            sum += y[i];
        }
        (void) m;
        const float h = 2.0f / kLines * sum;
        for (int i = 0; i < kLines; ++i)
        {
            const float in = (i & 1) ? xr : xl;
            lines[i].push (flushDenormal (clampf (y[i] - h + 0.35f * in, -4.0f, 4.0f)));
        }
        float l = y[0] - y[2] + y[4] - y[6] + 0.5f * (y[1] + y[5]);
        float r = y[1] - y[3] + y[5] - y[7] + 0.5f * (y[2] + y[6]);
        // Diffusion widens the tail: blend toward mono at low settings.
        const float mid = 0.5f * (l + r), side = 0.5f * (l - r) * (0.3f + 0.7f * width);
        l = mid + side; r = mid - side;
        float o[2] = { l * 0.5f, r * 0.5f };
        for (int c = 0; c < 2; ++c)
        {
            if (toneShelfDb != 0) o[c] = toneShelf[c].process (o[c]);
            if (toneMidDb != 0) o[c] = toneMid[c].process (o[c]);
            if (lpfOn) o[c] = lpf[c].process (o[c]);
            if (hpfOn) o[c] = hpf[c].process (o[c]);
        }
        tailL = o[0]; tailR = o[1];
    }

private:
    ReverbType type = ReverbType::Generic;
    DelayLine lines[kLines]; Biquad damp[kLines]; bool dampOn[kLines] = {};
    float lenS[kLines] = {}, g[kLines] = {};
    Allpass diff[2][4]; float apGain = 0.6f, width = 1.0f;
    DelayLine preL, preR, erLine; float preS = 0, erPreS = 0, erLvl = 0;
    int nEr = 0; float erTime[24] = {}, erGain[24] = {}; int erSide[24] = {};
    Biquad toneShelf[2], toneMid[2], lpf[2], hpf[2];
    float toneShelfDb = 0, toneMidDb = 0; bool lpfOn = false, hpfOn = false, plate = false;
    Lfo modLfo; float modDepth = 0;
};

} // namespace rsp
