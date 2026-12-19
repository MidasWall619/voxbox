// Reverb-family algorithms 161-171.
#include "Algorithms.h"
#include "Blocks.h"
#include "Reverb.h"

namespace rsp {

namespace {
int juce_round (float v) { return static_cast<int> (std::lround (v)); }
std::string msOrS (int v) { char b[16]; if (v >= 1000) std::snprintf (b, sizeof b, "%.2fs", v / 1000.0); else std::snprintf (b, sizeof b, "%dms", v); return b; }
} // namespace

// ---------------------------------------------------------------------------
// 161-167: Hall 1-3, Room 1-2, Plate 1-2.
class HallRoomPlate : public Algorithm
{
public:
    HallRoomPlate (int number, const char* name, ReverbType t, bool er, bool gate)
        : Algorithm (number, name, gate ? "Reverb + Gate + Equalizer" : "Reverb + Equalizer"), hasEr (er), hasGate (gate)
    {
        addReverbCore ("rev", "Reverb", 450, hasEr, true, false);
        addPct ("rev.level", "Reverb Level", "Reverb", 60);
        if (hasGate)
        {
            addSwitch ("gate.on", "Gate", "Gate", 0);
            addPct ("gate.thr", "Threshold Level", "Gate", 30, 1, 100);
            // Stored as the unit's step indices (Owner's Manual address tables).
            add ({ "gate.hold", "Hold Time", "Gate", 0, 127, 50, [] (int v) { return msOrS (juce_round (tables::gateHoldMs (v))); } });
            add ({ "gate.att", "Attack Time", "Gate", 1, 78, 3, [] (int v) { return msOrS (juce_round (tables::gateAttackMs (v))); } });
            add ({ "gate.rel", "Release Time", "Gate", 1, 121, 40, [] (int v) { return msOrS (juce_round (tables::gateReleaseMs (v))); } });
            addPct ("gate.left", "Leftover Level", "Gate", 0);
        }
        addEq();
        addLevels();
        core.setType (t);
    }
    void reset() override { core.reset(); eq.reset(); }
protected:
    void update() override
    {
        core.set (tables::reverbTimeS (get ("rev.time")), static_cast<float> (get ("rev.pre")), get ("rev.hff"), get ("rev.hfl"),
                  0.1f * static_cast<float> (get ("rev.diff")),
                  hasEr ? static_cast<float> (get ("rev.erpre")) : 10.0f, hasEr ? pct (get ("rev.erlvl")) : 0.35f);
        level = pct (get ("rev.level"));
        if (hasGate)
        {
            gate.on = get ("gate.on") != 0;
            gate.set (get ("gate.thr"), tables::gateHoldMs (get ("gate.hold")) * 0.001f, tables::gateAttackMs (get ("gate.att")) * 0.001f,
                      tables::gateReleaseMs (get ("gate.rel")) * 0.001f, get ("gate.left"));
        }
        applyEq (eq);
        direct = pct (get ("direct")); total = pct (get ("total"));
    }
    void render (float* l, float* r, int n, const PlayContext&) override
    {
        for (int s = 0; s < n; ++s)
        {
            float tl, tr, el, er;
            core.process (l[s], r[s], tl, tr, el, er);
            const float gg = hasGate ? gate.next (0.5f * (l[s] + r[s])) : 1.0f;
            // ER level follows Reverb Level; EQ affects only the late reverb.
            const float wl = (eq.process (0, tl) + el) * level * gg, wr = (eq.process (1, tr) + er) * level * gg;
            l[s] = (direct * l[s] + wl) * total;
            r[s] = (direct * r[s] + wr) * total;
        }
    }
private:
    bool hasEr, hasGate; ReverbCore core; ReverbGate gate; Eq3 eq;
    float level = 0.6f, direct = 1, total = 1;
};

// ---------------------------------------------------------------------------
// 168 / 169: Gate Reverb and Reverse Gate. A dense cluster of echoes spread
// over Gate Time with a fixed envelope, then cut; plus an optional accent echo.
class GateReverb : public Algorithm
{
public:
    explicit GateReverb (bool reverse)
        : Algorithm (reverse ? 169 : 168, reverse ? "Reverse Gate" : "Gate Reverb", reverse ? "Reverse Gate + Equalizer" : "Gate Reverb + Equalizer"),
          rev (reverse)
    {
        const std::string g = reverse ? "Reverse Gate" : "Gate Reverb";
        if (rev) addChoice ("gr.mode", "Gate Mode", g, { "Mode 1", "Mode 2" });
        else addChoice ("gr.mode", "Gate Mode", g, { "Mode 1", "Mode 2", "Mode 3" });
        addMs ("gr.time", "Gate Time", g, 10, 600, rev ? 350 : 200);
        addMs ("gr.pre", "Pre Delay", g, 0, 450, 0);
        add ({ "gr.density", "Density", g, 1, 20, 12, fmt::plain });
        addPct ("gr.thick", "Thickness", g, 70);
        addMs ("gr.accdly", "Accent Delay", g, 0, 200, 60);
        addPct ("gr.acclvl", "Accent Level", g, 0);
        addPct ("gr.level", "Reverb Level", g, 70);
        addEq();
        addLevels();
        for (auto& d : line) d.init (1300.0f);
        static const int apLen[3] = { 113, 337, 241 };
        for (int c = 0; c < 2; ++c) for (int i = 0; i < 3; ++i) ap[c][i].init (apLen[i] + 17 * c, 0.5f);
    }
    void reset() override { for (auto& d : line) d.clear(); eq.reset(); for (auto& a : ap) for (auto& x : a) x.clear(); }
protected:
    void update() override
    {
        mode = get ("gr.mode");
        const float gt = msToSamples (static_cast<float> (get ("gr.time")));
        const float pre = msToSamples (static_cast<float> (get ("gr.pre")));
        const float density = static_cast<float> (get ("gr.density")) / 20.0f;
        for (int c = 0; c < 2; ++c) for (auto& a : ap[c]) a.g = 0.25f + 0.45f * density;
        nTaps = 4 + static_cast<int> (pct (get ("gr.thick")) * 60.0f);
        unsigned x = 12345u;
        for (int i = 0; i < nTaps; ++i)
        {
            x = x * 1664525u + 1013904223u;
            const float u = static_cast<float> ((x >> 8) & 0xFFFF) / 65535.0f;
            const float pos = (static_cast<float> (i) + u) / static_cast<float> (nTaps); // 0..1 across the gate time
            taps[i].time = pre + 1.0f + pos * gt;
            float env;
            if (! rev) env = 1.0f - 0.25f * pos;                                // flat then cut
            else if (mode == 0) env = 0.15f + 0.85f * pos * pos;               // swell
            else env = pos < 0.5f ? 1.0f - 1.6f * pos : 0.2f + 1.6f * (pos - 0.5f); // fall then rise
            taps[i].gain = env * ((x & 0x100) ? 1.0f : -1.0f) / std::sqrt (static_cast<float> (nTaps)) * 2.0f;
            // Pan: modes 2 and 3 of Gate Reverb sweep the reverb across the image.
            float p = (x & 0x200) ? 0.2f : 0.8f;
            if (! rev && mode == 1) p = pos;
            if (! rev && mode == 2) p = 1.0f - pos;
            panGains (static_cast<int> (p * 100.0f), taps[i].gl, taps[i].gr);
        }
        accTime = pre + gt + msToSamples (static_cast<float> (get ("gr.accdly"))) + 1.0f;
        accLvl = pct (get ("gr.acclvl"));
        level = pct (get ("gr.level"));
        applyEq (eq);
        direct = pct (get ("direct")); total = pct (get ("total"));
    }
    void render (float* l, float* r, int n, const PlayContext&) override
    {
        const bool sweep = ! rev && mode > 0; // modes 2/3 expect identical L and R, process as mono
        for (int s = 0; s < n; ++s)
        {
            float in[2] = { l[s], r[s] };
            if (sweep) in[0] = in[1] = 0.5f * (l[s] + r[s]);
            for (int c = 0; c < 2; ++c) line[c].push (in[c]);
            float out[2] = {};
            for (int i = 0; i < nTaps; ++i)
            {
                if (sweep) { const float y = line[0].read (taps[i].time) * taps[i].gain; out[0] += y * taps[i].gl * 1.4f; out[1] += y * taps[i].gr * 1.4f; }
                else { out[0] += line[0].read (taps[i].time) * taps[i].gain; out[1] += line[1].read (taps[i].time) * taps[i].gain; }
            }
            for (int c = 0; c < 2; ++c)
            {
                float y = out[c];
                for (auto& a : ap[c]) y = a.process (y);
                y = y * level + line[c].read (accTime) * accLvl;
                out[c] = eq.process (c, y);
            }
            l[s] = (direct * l[s] + out[0]) * total;
            r[s] = (direct * r[s] + out[1]) * total;
        }
    }
private:
    bool rev; int mode = 0, nTaps = 0;
    struct Tap { float time = 1, gain = 0, gl = 0.7f, gr = 0.7f; } taps[64];
    DelayLine line[2]; Allpass ap[2][3]; Eq3 eq;
    float accTime = 1, accLvl = 0, level = 0.7f, direct = 1, total = 1;
};

// ---------------------------------------------------------------------------
// 170: Ambience: EQ, Edge Expander and an ambience-microphone room.
class Ambience : public Algorithm
{
public:
    Ambience() : Algorithm (170, "Ambience", "Equalizer + Edge Expander + Ambience")
    {
        addEq();
        addSwitch ("edge.on", "Edge Expander", "Edge Expander", 1);
        addPct ("edge.sens", "Sensitivity", "Edge Expander", 50);
        addPct ("edge.rel", "Release Time", "Edge Expander", 30);
        addPct ("edge.mix", "Mix Level", "Edge Expander", 40);
        addMs ("amb.pre", "Pre Delay", "Ambience", 0, 140, 12);
        addPct ("amb.er", "ER Level", "Ambience", 70);
        addPct ("amb.mix", "Mix Level", "Ambience", 60);
        addLevels();
        core.setType (ReverbType::Room1);
    }
    void reset() override { core.reset(); eq.reset(); }
protected:
    void update() override
    {
        applyEq (eq);
        edgeOn = get ("edge.on") != 0;
        edgeSens = pct (get ("edge.sens")); edgeMix = pct (get ("edge.mix"));
        for (int c = 0; c < 2; ++c) { fastEnv[c].set (0.0005f, 0.005f); slowEnv[c].set (0.01f, pctToSeconds (std::max (1, get ("edge.rel")), 0.02f, 1.0f)); }
        core.set (0.5f, static_cast<float> (get ("amb.pre")), 5, 1, 1.0f, static_cast<float> (get ("amb.pre")), pct (get ("amb.er")));
        mix = pct (get ("amb.mix"));
        direct = pct (get ("direct")); total = pct (get ("total"));
    }
    void render (float* l, float* r, int n, const PlayContext&) override
    {
        for (int s = 0; s < n; ++s)
        {
            float x[2] = { eq.process (0, l[s]), eq.process (1, r[s]) };
            float edge[2] = {};
            if (edgeOn)
                for (int c = 0; c < 2; ++c)
                {
                    // Attack = fast envelope rising above the slow one.
                    const float f = fastEnv[c].process (x[c]), sl = slowEnv[c].process (x[c]);
                    const float g = clampf ((f - sl) * (2.0f + 30.0f * edgeSens) / (f + 1e-4f), 0.0f, 1.0f);
                    edge[c] = x[c] * g * edgeMix;
                }
            float tl, tr, el, er;
            core.process (x[0], x[1], tl, tr, el, er);
            // Edge expander output goes hard left / hard right.
            l[s] = (direct * l[s] + mix * (el + 0.4f * tl) + edge[0] + 0.3f * edge[1]) * total;
            r[s] = (direct * r[s] + mix * (er + 0.4f * tr) + edge[1] + 0.3f * edge[0]) * total;
        }
    }
private:
    Eq3 eq; ReverbCore core; EnvFollower fastEnv[2], slowEnv[2];
    bool edgeOn = true; float edgeSens = 0.5f, edgeMix = 0.4f, mix = 0.6f, direct = 1, total = 1;
};

// ---------------------------------------------------------------------------
// 171: Modulation Reverb.
class ModReverb : public Algorithm
{
public:
    ModReverb() : Algorithm (171, "Modulation Reverb", "Reverb + Modulation + Equalizer")
    {
        addReverbCore ("rev", "Reverb", 140, false, false, true);
        addPct ("rev.mix", "Mix Level", "Reverb", 60);
        addPct ("rev.xmix", "Cross Mix", "Reverb", 30);
        addSwitch ("mod.on", "Modulation", "Modulation", 1);
        addChoice ("mod.wave", "LFO Waveform", "Modulation", { "Tri", "Sin" });
        addPct ("mod.rate", "Rate", "Modulation", 20, 1, 100);
        addPct ("mod.depth", "Depth", "Modulation", 40);
        addEq();
        addLevels();
        core.setType (ReverbType::Generic);
        xhp[0].highPass (300.0f); xhp[1].highPass (300.0f);
    }
    void reset() override { core.reset(); eq.reset(); }
protected:
    void update() override
    {
        core.set (tables::reverbTimeS (get ("rev.time")), static_cast<float> (get ("rev.pre")), get ("rev.hff"), get ("rev.hfl"), 1.0f, 0, 0,
                  tables::lpfHz (get ("rev.lpf")), tables::hpfHz (get ("rev.hpf")));
        const bool on = get ("mod.on") != 0;
        core.setModulation (rateToHz (get ("mod.rate"), 0.05f, 6.0f), on ? 4.0f * pct (get ("mod.depth")) : 0.0f, get ("mod.wave") == 1);
        mix = pct (get ("rev.mix")); xmix = pct (get ("rev.xmix"));
        applyEq (eq);
        direct = pct (get ("direct")); total = pct (get ("total"));
    }
    void render (float* l, float* r, int n, const PlayContext&) override
    {
        for (int s = 0; s < n; ++s)
        {
            float tl, tr, el, er;
            core.process (l[s], r[s], tl, tr, el, er);
            const float cl = xhp[0].process (tr) * xmix, cr = xhp[1].process (tl) * xmix;
            l[s] = (direct * l[s] + eq.process (0, mix * tl + cl)) * total;
            r[s] = (direct * r[s] + eq.process (1, mix * tr + cr)) * total;
        }
    }
private:
    ReverbCore core; Eq3 eq; Biquad xhp[2]; float mix = 0.6f, xmix = 0.3f, direct = 1, total = 1;
};

std::unique_ptr<Algorithm> makeReverbAlgorithm (int n)
{
    switch (n)
    {
        case 161: return std::make_unique<HallRoomPlate> (161, "Hall 1", ReverbType::Hall1, true, true);
        case 162: return std::make_unique<HallRoomPlate> (162, "Hall 2", ReverbType::Hall2, false, false);
        case 163: return std::make_unique<HallRoomPlate> (163, "Hall 3", ReverbType::Hall3, true, false);
        case 164: return std::make_unique<HallRoomPlate> (164, "Room 1", ReverbType::Room1, true, true);
        case 165: return std::make_unique<HallRoomPlate> (165, "Room 2", ReverbType::Room2, false, false);
        case 166: return std::make_unique<HallRoomPlate> (166, "Plate 1", ReverbType::Plate1, false, true);
        case 167: return std::make_unique<HallRoomPlate> (167, "Plate 2", ReverbType::Plate2, false, false);
        case 168: return std::make_unique<GateReverb> (false);
        case 169: return std::make_unique<GateReverb> (true);
        case 170: return std::make_unique<Ambience>();
        case 171: return std::make_unique<ModReverb>();
        default: return nullptr;
    }
}

} // namespace rsp
