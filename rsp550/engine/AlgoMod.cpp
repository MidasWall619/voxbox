// Chorus, ensemble, phaser, flanger, enhancer and rotary algorithms
// (177-182, 186-191).
#include "Algorithms.h"
#include "Blocks.h"

namespace rsp {

// ---------------------------------------------------------------------------
// 177: Penta Chorus. One to five modulated voices from the mono sum, spread
// across the stereo field by Separation.
class PentaChorus : public Algorithm
{
public:
    PentaChorus() : Algorithm (177, "Penta Chorus", "Chorus")
    {
        addChoice ("cho.mode", "Chorus Mode", "Chorus", { "Single", "Dual", "3 Phase", "4 Phase", "5 Phase" }, 4);
        addChoice ("cho.wave", "LFO Waveform", "Chorus", { "Tri", "Sin" });
        addMs ("cho.pre", "Pre Delay", "Chorus", 0, 125, 4);
        addPct ("cho.rate", "Chorus Rate", "Chorus", 25, 1, 100);
        addPct ("cho.depth", "Chorus Depth", "Chorus", 50);
        addPct ("cho.sep", "Separation", "Chorus", 80);
        add ({ "cho.tone", "Chorus Tone", "Chorus", 0, 48, 24, fmt::eqDb });
        addPct ("cho.level", "Chorus Level", "Chorus", 70);
        addLevels();
        line.init (145.0f);
    }
    void reset() override { line.clear(); tone[0].reset(); tone[1].reset(); }
protected:
    void update() override
    {
        voices = get ("cho.mode") + 1;
        lfo.sine = get ("cho.wave") == 1;
        lfo.setHz (rateToHz (get ("cho.rate"), 0.05f, 8.0f));
        pre = msToSamples (static_cast<float> (get ("cho.pre")));
        depth = msToSamples (ChorusVoice::kMaxDepthMs) * pct (get ("cho.depth"));
        sep = pct (get ("cho.sep"));
        const float db = (static_cast<float> (get ("cho.tone")) - 24.0f) * 0.5f;
        for (auto& t : tone) t.highShelf (2500.0f, db);
        level = pct (get ("cho.level"));
        direct = pct (get ("direct")); total = pct (get ("total"));
    }
    void render (float* l, float* r, int n, const PlayContext&) override
    {
        const float norm = 1.0f / std::sqrt (static_cast<float> (voices));
        for (int s = 0; s < n; ++s)
        {
            line.push (0.5f * (l[s] + r[s]));
            lfo.next();
            float ol = 0, orr = 0;
            for (int v = 0; v < voices; ++v)
            {
                const float m = lfo.valueAtOffset (static_cast<float> (v) / static_cast<float> (voices));
                const float y = line.read (pre + msToSamples (ChorusVoice::kCenterMs) + depth * (0.5f + 0.5f * m));
                // Spread voices evenly from left to right, scaled by Separation.
                const float pos = voices == 1 ? 0.5f : static_cast<float> (v) / static_cast<float> (voices - 1);
                const float p = (0.5f + (pos - 0.5f) * sep) * 0.5f * kPi;
                ol += y * std::cos (p); orr += y * std::sin (p);
            }
            l[s] = (direct * l[s] + level * norm * tone[0].process (ol)) * total;
            r[s] = (direct * r[s] + level * norm * tone[1].process (orr)) * total;
        }
    }
private:
    DelayLine line; Lfo lfo; Biquad tone[2];
    int voices = 5; float pre = 0, depth = 0, sep = 0, level = 0, direct = 1, total = 1;
};

// ---------------------------------------------------------------------------
// 178: Space Chorus, after the Roland SDD-320 Dimension D: two bucket-brigade
// style delays swept in anti-phase by one triangle LFO, matrixed into stereo.
// Rates and depths per mode are assumptions to be measured.
class SpaceChorus : public Algorithm
{
public:
    SpaceChorus() : Algorithm (178, "Space Chorus", "Space Chorus")
    {
        addChoice ("spc.mode", "Space Mode", "Space Chorus", { "Mode 1", "Mode 2", "Mode 3", "Mode 4" }, 2);
        addChoice ("spc.direct", "Direct Mix", "Space Chorus", { "Cut", "Mix" }, 1);
        addLevels (false);
        for (auto& d : line) d.init (30.0f);
    }
    void reset() override { for (auto& d : line) d.clear(); for (auto& b : bbd) b.reset(); }
protected:
    void update() override
    {
        static const float rate[4] = { 0.25f, 0.25f, 0.5f, 0.5f };
        static const float depthMs[4] = { 1.0f, 2.2f, 1.0f, 2.2f };
        const int m = get ("spc.mode");
        lfo.setHz (rate[m]); depth = msToSamples (depthMs[m]);
        mixDirect = get ("spc.direct") == 1;
        for (auto& b : bbd) b.lowPass (9000.0f, 0.6f); // BBD anti-alias / reconstruction roll-off
        total = pct (get ("total"));
    }
    void render (float* l, float* r, int n, const PlayContext&) override
    {
        for (int s = 0; s < n; ++s)
        {
            const float m = lfo.next();
            const float mono = 0.5f * (l[s] + r[s]);
            line[0].push (mono); line[1].push (mono);
            const float a = bbd[0].process (line[0].read (msToSamples (6.0f) + depth * (0.5f + 0.5f * m)));
            const float b = bbd[1].process (line[1].read (msToSamples (6.0f) + depth * (0.5f - 0.5f * m)));
            const float dl = mixDirect ? l[s] : 0.0f, dr = mixDirect ? r[s] : 0.0f;
            l[s] = (dl + 0.7f * a - 0.3f * b) * total;
            r[s] = (dr + 0.7f * b - 0.3f * a) * total;
        }
    }
private:
    DelayLine line[2]; Biquad bbd[2]; Lfo lfo; float depth = 0, total = 1; bool mixDirect = true;
};

// ---------------------------------------------------------------------------
// 179: Stereo Chorus. Each channel is chorused on its own so the image stays put.
class StereoChorus : public Algorithm
{
public:
    StereoChorus() : Algorithm (179, "Stereo Chorus", "Chorus + Equalizer")
    {
        addChoice ("cho.mode", "Mode", "Chorus", { "Single", "Dual" }, 1);
        addChoice ("cho.wave", "LFO Waveform", "Chorus", { "Tri", "Sin" });
        addMs ("cho.pre", "Pre Delay", "Chorus", 0, 125, 4);
        addPct ("cho.rate", "Rate", "Chorus", 25, 1, 100);
        addPct ("cho.depth", "Depth", "Chorus", 50);
        addPct ("cho.mix", "Mix Level", "Chorus", 70);
        addEq();
        addLevels();
        for (auto& d : line) d.init (145.0f);
    }
    void reset() override { for (auto& d : line) d.clear(); eq.reset(); }
protected:
    void update() override
    {
        dual = get ("cho.mode") == 1;
        lfo.sine = get ("cho.wave") == 1; lfo.setHz (rateToHz (get ("cho.rate"), 0.05f, 8.0f));
        pre = msToSamples (static_cast<float> (get ("cho.pre")));
        depth = msToSamples (ChorusVoice::kMaxDepthMs) * pct (get ("cho.depth"));
        mix = pct (get ("cho.mix"));
        applyEq (eq); direct = pct (get ("direct")); total = pct (get ("total"));
    }
    void render (float* l, float* r, int n, const PlayContext&) override
    {
        const float c = pre + msToSamples (ChorusVoice::kCenterMs);
        for (int s = 0; s < n; ++s)
        {
            const float m = lfo.next(), m2 = lfo.valueAtOffset (0.5f);
            float* io[2] = { &l[s], &r[s] };
            for (int ch = 0; ch < 2; ++ch)
            {
                line[ch].push (*io[ch]);
                const float a = ch == 0 ? m : m2; // channels in quadrature-opposed phase
                float y = line[ch].read (c + depth * (0.5f + 0.5f * a));
                if (dual) y = 0.7071f * (y + line[ch].read (c + depth * (0.5f - 0.5f * a)));
                *io[ch] = (direct * *io[ch] + eq.process (ch, mix * y)) * total;
            }
        }
    }
private:
    DelayLine line[2]; Lfo lfo; Eq3 eq; bool dual = true;
    float pre = 0, depth = 0, mix = 0, direct = 1, total = 1;
};

// ---------------------------------------------------------------------------
// 180 / 181: Band-split choruses.
class BandChorus : public Algorithm
{
public:
    explicit BandChorus (int bands)
        : Algorithm (bands == 4 ? 180 : 181, bands == 4 ? "4 Band Chorus" : "2 Band Chorus", bands == 4 ? "Chorus x 4" : "Chorus x 2"),
          nb (bands)
    {
        static const char* names4[4] = { "Low", "Low-Mid", "High-Mid", "High" };
        static const char* names2[2] = { "Low", "High" };
        for (int b = 0; b < nb; ++b)
        {
            const std::string p = "b" + std::to_string (b + 1), g = std::string (nb == 4 ? names4[b] : names2[b]) + " Band";
            addSwitch (p + ".on", "Chorus", g, 1);
            addChoice (p + ".wave", "LFO Waveform", g, { "Tri", "Sin" });
            addMs (p + ".pre", "Pre Delay", g, 0, 125, 2 + 3 * b);
            addPct (p + ".rate", "Rate", g, 15 + 10 * b, 1, 100);
            addPct (p + ".depth", "Depth", g, 40);
            if (nb == 4) addPct (p + ".pan", "Pan", g, b % 2 == 0 ? 20 : 80);
            addPct (p + ".mix", "Mix Level", g, 70);
        }
        if (nb == 2) add ({ "xover", "Crossover Freq", "Crossover", 0, 8, 4, fmt::xover });
        addLevels();
        for (auto& d : line) d.init (145.0f);
    }
    void reset() override { for (auto& d : line) d.clear(); }
protected:
    void update() override
    {
        if (nb == 4) { x[0].set (250.0f); x[1].set (1000.0f); x[2].set (4000.0f); } // split points assumed
        else x[0].set (tables::crossoverHz (get ("xover")));
        for (int b = 0; b < nb; ++b)
        {
            const std::string p = "b" + std::to_string (b + 1);
            auto& v = band[b];
            v.on = get (p + ".on") != 0;
            v.lfo.sine = get (p + ".wave") == 1; v.lfo.setHz (rateToHz (get (p + ".rate"), 0.05f, 8.0f));
            v.pre = msToSamples (static_cast<float> (get (p + ".pre")));
            v.depth = msToSamples (ChorusVoice::kMaxDepthMs) * pct (get (p + ".depth"));
            v.mix = pct (get (p + ".mix"));
            if (nb == 4) panGains (get (p + ".pan"), v.gl, v.gr); else { v.gl = v.gr = 0.7071f; }
        }
        direct = pct (get ("direct")); total = pct (get ("total"));
    }
    void render (float* l, float* r, int n, const PlayContext&) override
    {
        for (int s = 0; s < n; ++s)
        {
            const float mono = 0.5f * (l[s] + r[s]);
            float bands[4] = {};
            if (nb == 4)
            {
                float lo, hi, lo2, hi2;
                x[1].process (mono, lo, hi);
                x[0].process (lo, bands[0], bands[1]);
                x[2].process (hi, lo2, hi2);
                bands[2] = lo2; bands[3] = hi2;
            }
            else x[0].process (mono, bands[0], bands[1]);
            float ol = 0, orr = 0;
            for (int b = 0; b < nb; ++b)
            {
                auto& v = band[b];
                line[b].push (bands[b]);
                const float m = v.lfo.next();
                if (! v.on) continue;
                const float c = v.pre + msToSamples (ChorusVoice::kCenterMs);
                const float ya = line[b].read (c + v.depth * (0.5f + 0.5f * m));
                if (nb == 4) { ol += v.mix * ya * v.gl; orr += v.mix * ya * v.gr; }
                else
                {
                    const float yb = line[b].read (c + v.depth * (0.5f - 0.5f * m));
                    ol += v.mix * ya; orr += v.mix * yb;
                }
            }
            l[s] = (direct * l[s] + ol) * total;
            r[s] = (direct * r[s] + orr) * total;
        }
    }
private:
    struct Band { bool on = true; Lfo lfo; float pre = 0, depth = 0, mix = 0, gl = 0.7f, gr = 0.7f; } band[4];
    int nb; Crossover x[3]; DelayLine line[4]; float direct = 1, total = 1;
};

// ---------------------------------------------------------------------------
// 182: Ensemble. Three voices, each swept by a slow and a fast LFO at different
// rates. The six modes' settings are assumptions until measured.
class Ensemble : public Algorithm
{
public:
    Ensemble() : Algorithm (182, "Ensemble", "Ensemble")
    {
        addChoice ("ens.mode", "Ensemble Mode", "Ensemble", { "Mode 1", "Mode 2", "Mode 3", "Mode 4", "Mode 5", "Mode 6" }, 2);
        addLevels (false);
        line.init (40.0f);
    }
    void reset() override { line.clear(); }
protected:
    void update() override
    {
        struct M { float slowHz, slowMs, fastHz, fastMs; };
        static const M modes[6] = { { 0.5f, 1.2f, 5.5f, 0.15f }, { 0.6f, 1.8f, 6.0f, 0.2f }, { 0.7f, 2.4f, 6.5f, 0.25f },
                                    { 0.4f, 3.0f, 5.0f, 0.3f }, { 0.9f, 2.0f, 7.5f, 0.35f }, { 1.1f, 3.2f, 8.0f, 0.4f } };
        const M& m = modes[get ("ens.mode")];
        slow.setHz (m.slowHz); fast.setHz (m.fastHz);
        slow.sine = fast.sine = true;
        slowD = msToSamples (m.slowMs); fastD = msToSamples (m.fastMs);
        total = pct (get ("total"));
    }
    void render (float* l, float* r, int n, const PlayContext&) override
    {
        for (int s = 0; s < n; ++s)
        {
            line.push (0.5f * (l[s] + r[s]));
            slow.next(); fast.next();
            float y[3];
            for (int v = 0; v < 3; ++v)
            {
                const float off = static_cast<float> (v) / 3.0f;
                y[v] = line.read (msToSamples (8.0f) + slowD * slow.valueAtOffset (off) + fastD * fast.valueAtOffset (off));
            }
            l[s] = (0.6f * l[s] + 0.5f * (y[0] + 0.5f * y[1])) * total;
            r[s] = (0.6f * r[s] + 0.5f * (y[2] + 0.5f * y[1])) * total;
        }
    }
private:
    DelayLine line; Lfo slow, fast; float slowD = 0, fastD = 0, total = 1;
};

// ---------------------------------------------------------------------------
// 186 / 187: Multi Phaser and Dynamic Phaser.
class Phaser : public Algorithm
{
public:
    explicit Phaser (bool dynamic)
        : Algorithm (dynamic ? 187 : 186, dynamic ? "Dynamic Phaser" : "Multi Phaser", "Phaser"), dyn (dynamic)
    {
        const std::string g = "Phaser";
        addChoice ("ph.mode", "Phasing Mode", g, { "Mode 1", "Mode 2", "Mode 3", "Mode 4", "Mode 5", "Mode 6" }, 1);
        if (dyn)
        {
            addPct ("ph.sens", "Sensitivity", g, 60);
            addPct ("ph.ratemax", "LFO Rate MAX", g, 70, 1, 100);
            addPct ("ph.range", "Control Range", g, 80);
        }
        else addPct ("ph.rate", "Phasing Rate", g, 20, 1, 100);
        addPct ("ph.depth", "Phasing Depth", g, 70);
        addPct ("ph.manual", "Manual", g, 40);
        add ({ "ph.res", "Resonance", g, 0, 100, 70, [] (int v) { return std::to_string (v * 2 - 100) + "%"; } });
        add ({ "ph.step", "Step Rate", g, 0, 100, 100, fmt::plain });
        add ({ "ph.phase", "Modulation Phase", g, 0, 36, 27, [] (int v) { return std::to_string (v * 10 - 180) + "deg"; } });
        addPct ("ph.trem", "Tremolo Depth", g, 0);
        addLevels (false);
    }
    void reset() override { for (auto& p : ph) p.reset(); }
protected:
    void update() override
    {
        static const int stages[6] = { 4, 8, 10, 8, 12, 12 };
        const int m = get ("ph.mode");
        for (int c = 0; c < 2; ++c)
        {
            ph[c].stages = stages[m];
            ph[c].spread = m == 3;   // "each stage a different character"
            ph[c].split = m == 4;    // two 6-stage chains in series
        }
        if (! dyn) baseRate = rateToHz (get ("ph.rate"), 0.03f, 8.0f);
        else
        {
            rateMax = rateToHz (get ("ph.ratemax"), 0.03f, 10.0f);
            sens = pct (get ("ph.sens")); range = pct (get ("ph.range"));
            env.set (0.005f, 0.25f);
        }
        depth = pct (get ("ph.depth")) * 5.0f; // sweep range in octaves (assumed)
        manualHz = 60.0f * std::pow (2.0f, pct (get ("ph.manual")) * 6.0f);
        res = static_cast<float> (get ("ph.res") * 2 - 100) * 0.0085f;
        const int st = get ("ph.step");
        steps = st >= 100 ? 0 : 2 + st;
        phaseOff = static_cast<float> (get ("ph.phase") * 10 - 180) / 360.0f;
        trem = pct (get ("ph.trem"));
        total = pct (get ("total"));
    }
    void render (float* l, float* r, int n, const PlayContext&) override
    {
        for (int s = 0; s < n; ++s)
        {
            float rate = baseRate;
            if (dyn)
            {
                const float e = clampf (env.process (0.5f * (l[s] + r[s])) * (0.5f + 8.0f * sens), 0.0f, 1.0f);
                rate = rateMax * (1.0f - range + range * e);
            }
            lfo.setHz (rate);
            lfo.next();
            float* io[2] = { &l[s], &r[s] };
            for (int c = 0; c < 2; ++c)
            {
                float m = lfo.valueAtOffset (c == 0 ? 0.0f : phaseOff);
                if (steps > 0) m = std::round (m * static_cast<float> (steps) * 0.5f) / (static_cast<float> (steps) * 0.5f);
                const float hz = clampf (manualHz * std::pow (2.0f, depth * 0.5f * (m + 1.0f)), 20.0f, 18000.0f);
                const float wet = ph[c].process (*io[c], hz, res);
                const float tremG = 1.0f - trem * 0.5f * (1.0f - m);
                *io[c] = 0.5f * (*io[c] + wet) * tremG * total;
            }
        }
    }
private:
    bool dyn; PhaserCore ph[2]; Lfo lfo; EnvFollower env;
    float baseRate = 0.5f, rateMax = 2.0f, sens = 0.5f, range = 0.5f, depth = 0, manualHz = 400, res = 0, phaseOff = 0.25f, trem = 0, total = 1;
    int steps = 0;
};

// ---------------------------------------------------------------------------
// 188: Stereo Flanger (Normal or Bi-Flanger: two flangers in series per side).
class StereoFlanger : public Algorithm
{
public:
    StereoFlanger() : Algorithm (188, "Stereo Flanger", "Flanger")
    {
        const std::string g = "Flanger";
        addChoice ("fl.mode", "Mode", g, { "Normal", "Bi-Flanger" });
        addPct ("fl.rate", "Flanging Rate", g, 15, 1, 100);
        addPct ("fl.depth", "Flanging Depth", g, 70);
        addPct ("fl.manual", "Manual", g, 40);
        addChoice ("fl.resmode", "Resonance Mode", g, { "Mixed", "Unmixed" });
        add ({ "fl.res", "Resonance", g, 0, 100, 75, [] (int v) { return std::to_string (v * 2 - 100) + "%"; } });
        add ({ "fl.phase", "Modulation Phase", g, 0, 36, 27, [] (int v) { return std::to_string (v * 10 - 180) + "deg"; } });
        addPct ("fl.mix", "Mix Level", g, 100);
        addPct ("fl.trem", "Tremolo Depth", g, 0);
        addChoice ("fl.direct", "Direct Mix", g, { "Cut", "Mix" }, 1);
        addLevels (false);
    }
    void reset() override { for (auto& f : fl) f.reset(); }
protected:
    void update() override
    {
        bi = get ("fl.mode") == 1;
        lfo.setHz (rateToHz (get ("fl.rate"), 0.03f, 8.0f));
        depth = pct (get ("fl.depth"));
        manualMs = 0.25f * std::pow (2.0f, pct (get ("fl.manual")) * 5.0f); // 0.25 .. 8 ms (assumed)
        unmixed = get ("fl.resmode") == 1;
        res = static_cast<float> (get ("fl.res") * 2 - 100) * 0.009f;
        phaseOff = static_cast<float> (get ("fl.phase") * 10 - 180) / 360.0f;
        mix = pct (get ("fl.mix")); trem = pct (get ("fl.trem"));
        mixDirect = get ("fl.direct") == 1;
        total = pct (get ("total"));
    }
    void render (float* l, float* r, int n, const PlayContext&) override
    {
        for (int s = 0; s < n; ++s)
        {
            lfo.next();
            float* io[2] = { &l[s], &r[s] };
            for (int c = 0; c < 2; ++c)
            {
                const float m = lfo.valueAtOffset (c == 0 ? 0.0f : phaseOff);
                const float d = msToSamples (manualMs * std::pow (2.0f, -depth * 2.0f * (0.5f + 0.5f * m)));
                const float dry = *io[c];
                float wet = fl[c * 2].process (dry, d, res, unmixed);
                if (bi) wet = fl[c * 2 + 1].process (wet, d * 0.5f, res, unmixed);
                const float tremG = 1.0f - trem * 0.5f * (1.0f - m);
                *io[c] = ((mixDirect ? dry : 0.0f) + mix * wet) * tremG * total * (mixDirect ? 0.6f : 1.0f);
            }
        }
    }
private:
    FlangerCore fl[4]; Lfo lfo;
    bool bi = false, unmixed = false, mixDirect = true;
    float depth = 0, manualMs = 2, res = 0, phaseOff = 0.25f, mix = 1, trem = 0, total = 1;
};

// ---------------------------------------------------------------------------
// 189: Enhancer, two independent channels.
class Enhancer : public Algorithm
{
public:
    Enhancer() : Algorithm (189, "Enhancer", "Enhancer x 2")
    {
        for (int c = 0; c < 2; ++c)
        {
            const std::string p = c == 0 ? "enl" : "enr", g = c == 0 ? "Lch Enhancer" : "Rch Enhancer";
            addSwitch (p + ".on", "Enhancer", g, 1);
            addPct (p + ".freq", "Frequency", g, 50);
            addPct (p + ".bal", "Mix Balance", g, 50);
        }
        addLevels (false);
    }
    void reset() override { for (auto& e : en) e.reset(); }
protected:
    void update() override
    {
        for (int c = 0; c < 2; ++c)
        {
            const std::string p = c == 0 ? "enl" : "enr";
            en[c].on = get (p + ".on") != 0;
            en[c].set (1000.0f * std::pow (10.0f, pct (get (p + ".freq"))), pct (get (p + ".bal")));
        }
        total = pct (get ("total"));
    }
    void render (float* l, float* r, int n, const PlayContext&) override
    {
        for (int s = 0; s < n; ++s) { l[s] = en[0].process (l[s]) * total; r[s] = en[1].process (r[s]) * total; }
    }
private:
    EnhancerCore en[2]; float total = 1;
};

// ---------------------------------------------------------------------------
// 190 / 191: Rotary 1 (off-mic) and Rotary 2 (on-mic).
class Rotary : public Algorithm
{
public:
    explicit Rotary (bool onMic) : Algorithm (onMic ? 191 : 190, onMic ? "Rotary 2" : "Rotary 1", "Rotary + Overdrive"), on (onMic)
    {
        const std::string g = "Rotary";
        addChoice ("rot.speed", "Speed Select", g, { "Slow", "Fast" });
        auto fast = [] (int v) { char b[16]; std::snprintf (b, sizeof b, "%.2fHz", 5.0 + 0.05 * (v - 1)); return std::string (b); };
        auto slow = [] (int v) { char b[16]; std::snprintf (b, sizeof b, "%.2fHz", 0.05 * v); return std::string (b); };
        add ({ "rot.hornfast", "Horn Speed Fast", g, 1, 100, 35, fast });
        add ({ "rot.rotorfast", "Rotor Speed Fast", g, 1, 100, 21, fast });
        add ({ "rot.hornslow", "Horn Speed Slow", g, 1, 100, 16, slow });
        add ({ "rot.rotorslow", "Rotor Speed Slow", g, 1, 100, 12, slow });
        addPct ("rot.risehorn", "Rise Time Horn", g, 30, 1, 100);
        addPct ("rot.riserotor", "Rise Time Rotor", g, 60, 1, 100);
        addPct ("rot.fallhorn", "Fall Time Horn", g, 35, 1, 100);
        addPct ("rot.fallrotor", "Fall Time Rotor", g, 70, 1, 100);
        add ({ "rot.bal", "Mix Balance", g, 10, 90, 50, fmt::plain });
        addSwitch ("od.on", "OverDrive", "OverDrive", onMic ? 1 : 0);
        addPct ("od.gain", "Gain", "OverDrive", 50);
        addPct ("od.drive", "Drive", "OverDrive", 30, 0, 100);
        addPct ("od.level", "Level", "OverDrive", 60);
        addLevels (false);
        for (auto& d : dl) d.init (20.0f);
    }
    void reset() override { for (auto& d : dl) d.clear(); }
protected:
    void update() override
    {
        fastSel = get ("rot.speed") == 1;
        hornFast = 5.0f + 0.05f * static_cast<float> (get ("rot.hornfast") - 1);
        rotorFast = 5.0f + 0.05f * static_cast<float> (get ("rot.rotorfast") - 1);
        hornSlow = 0.05f * static_cast<float> (get ("rot.hornslow"));
        rotorSlow = 0.05f * static_cast<float> (get ("rot.rotorslow"));
        riseH = onePoleCoef (pctToSeconds (get ("rot.risehorn"), 0.1f, 8.0f));
        riseR = onePoleCoef (pctToSeconds (get ("rot.riserotor"), 0.2f, 12.0f));
        fallH = onePoleCoef (pctToSeconds (get ("rot.fallhorn"), 0.1f, 8.0f));
        fallR = onePoleCoef (pctToSeconds (get ("rot.fallrotor"), 0.2f, 12.0f));
        bal = static_cast<float> (get ("rot.bal")) * 0.01f;
        odOn = get ("od.on") != 0;
        odGain = pct (get ("od.gain")) * 2.0f; odDrive = 1.0f + pct (get ("od.drive")) * 20.0f; odLevel = pct (get ("od.level"));
        x.set (800.0f);
        total = pct (get ("total"));
    }
    void render (float* l, float* r, int n, const PlayContext& ctx) override
    {
        const bool fastNow = fastSel != ctx.controlSwitch; // CONTROL toggles slow/fast
        const float amDepth = on ? 0.45f : 0.2f, doppler = msToSamples (on ? 0.6f : 0.35f);
        for (int s = 0; s < n; ++s)
        {
            float x0 = 0.5f * (l[s] + r[s]);
            if (odOn) x0 = std::tanh (x0 * odGain * odDrive) / std::tanh (odDrive) * odLevel;
            const float th = fastNow ? hornFast : hornSlow, tr = fastNow ? rotorFast : rotorSlow;
            hornHz = th + (th > hornHz ? riseH : fallH) * (hornHz - th);
            rotorHz = tr + (tr > rotorHz ? riseR : fallR) * (rotorHz - tr);
            hornPh += hornHz / kFs; hornPh -= std::floor (hornPh);
            rotorPh += rotorHz / kFs; rotorPh -= std::floor (rotorPh);
            float lo, hi; x.process (x0, lo, hi);
            dl[0].push (hi); dl[1].push (lo);
            float out[2] = {};
            for (int c = 0; c < 2; ++c)
            {
                // Two microphones 90 degrees apart (assumed), left and right.
                const float off = c == 0 ? 0.0f : 0.25f;
                const float sh = std::sin (kTwoPi * (hornPh + off)), sr = std::sin (kTwoPi * (rotorPh + off));
                const float h = dl[0].read (doppler * (1.2f + sh)) * (1.0f - amDepth * (0.5f - 0.5f * sh));
                const float ro = dl[1].read (doppler * 1.5f * (1.2f + sr)) * (1.0f - amDepth * 0.7f * (0.5f - 0.5f * sr));
                out[c] = bal * h + (1.0f - bal) * ro;
            }
            l[s] = out[0] * 1.4f * total; r[s] = out[1] * 1.4f * total;
        }
    }
private:
    bool on; DelayLine dl[2]; Crossover x;
    bool fastSel = false, odOn = false;
    float hornFast = 6.7f, rotorFast = 6.0f, hornSlow = 0.8f, rotorSlow = 0.6f;
    float riseH = 0, riseR = 0, fallH = 0, fallR = 0, bal = 0.5f, odGain = 1, odDrive = 1, odLevel = 1, total = 1;
    float hornHz = 0.8f, rotorHz = 0.6f, hornPh = 0, rotorPh = 0;
};

std::unique_ptr<Algorithm> makeModAlgorithm (int n)
{
    switch (n)
    {
        case 177: return std::make_unique<PentaChorus>();
        case 178: return std::make_unique<SpaceChorus>();
        case 179: return std::make_unique<StereoChorus>();
        case 180: return std::make_unique<BandChorus> (4);
        case 181: return std::make_unique<BandChorus> (2);
        case 182: return std::make_unique<Ensemble>();
        case 186: return std::make_unique<Phaser> (false);
        case 187: return std::make_unique<Phaser> (true);
        case 188: return std::make_unique<StereoFlanger>();
        case 189: return std::make_unique<Enhancer>();
        case 190: return std::make_unique<Rotary> (false);
        case 191: return std::make_unique<Rotary> (true);
        default: return nullptr;
    }
}

} // namespace rsp
