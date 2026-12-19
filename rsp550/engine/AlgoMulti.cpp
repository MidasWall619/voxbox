// Multi-effect algorithms 193-199.
#include "Algorithms.h"
#include "Blocks.h"
#include "Reverb.h"

namespace rsp {

namespace {
inline float sat (float x) { return clampf (x, -1.0f, 1.0f); }
std::string semis (int v) { return (v > 0 ? "+" : "") + std::to_string (v) + "st"; }
std::string fineFmt (int v) { return (v > 0 ? "+" : "") + std::to_string (v); }
} // namespace

// Stages used in series. Each returns direct*in + mix*effect, like the blocks
// in the Algorithm Guide's diagrams.
class MultiBase : public Algorithm
{
public:
    using Algorithm::Algorithm;
protected:
    // ---- Delay stage ----
    struct DelayStage
    {
        bool on = true; DelayLine d[2]; HfDamp damp[2];
        float samples = 1, fb = 0, mix = 0, direct = 1;
        DelayStage() { for (auto& x : d) x.init (1610.0f); }
        void reset() { for (int c = 0; c < 2; ++c) { d[c].clear(); damp[c].reset(); } }
        void process (float& l, float& r)
        {
            if (! on) return;
            float* io[2] = { &l, &r };
            for (int c = 0; c < 2; ++c)
            {
                const float y = d[c].read (samples);
                d[c].push (sat (*io[c] + fb * damp[c].process (y)));
                *io[c] = direct * *io[c] + mix * y;
            }
        }
    };
    void addDelayStage (const std::string& p, int maxMs, bool withDirect = true)
    {
        addSwitch (p + ".on", "Delay", "Delay", 1);
        addMs (p + ".time", "Delay Time", "Delay", 1, maxMs, std::min (maxMs, 320));
        addPct (p + ".fb", "Feedback", "Delay", 30, 0, 120);
        addHfDamp (p, "Delay");
        addPct (p + ".mix", "Mix Level", "Delay", 40);
        if (withDirect) addPct (p + ".direct", "Direct Level", "Delay", 100);
    }
    void applyDelayStage (DelayStage& st, const std::string& p)
    {
        st.on = get (p + ".on") != 0;
        st.samples = msToSamples (static_cast<float> (get (p + ".time")));
        st.fb = pct (get (p + ".fb"));
        for (auto& d : st.damp) d.set (get (p + ".hff"), get (p + ".hfl"));
        st.mix = pct (get (p + ".mix"));
        st.direct = indexOf (p + ".direct") >= 0 ? pct (get (p + ".direct")) : 0.0f;
    }

    // ---- Reverb stage ----
    struct ReverbStage
    {
        bool on = true; ReverbCore core; float mix = 0, direct = 1;
        void process (float& l, float& r)
        {
            if (! on) return;
            float tl, tr, el, er;
            core.process (l, r, tl, tr, el, er);
            l = direct * l + mix * (tl + 0.5f * el);
            r = direct * r + mix * (tr + 0.5f * er);
        }
    };
    void addReverbStage (const std::string& p, const std::string& g = "Reverb", bool withDirect = true)
    {
        addSwitch (p + ".on", "Reverb", g, 1);
        addReverbCore (p, g, 140, false, false, true);
        addPct (p + ".mix", "Mix Level", g, 40);
        if (withDirect) addPct (p + ".direct", "Direct Level", g, 100);
    }
    void applyReverbStage (ReverbStage& st, const std::string& p)
    {
        st.on = get (p + ".on") != 0;
        st.core.set (tables::reverbTimeS (get (p + ".time")), static_cast<float> (get (p + ".pre")), get (p + ".hff"), get (p + ".hfl"),
                     1.0f, 10.0f, 0.3f, tables::lpfHz (get (p + ".lpf")), tables::hpfHz (get (p + ".hpf")));
        st.mix = pct (get (p + ".mix"));
        st.direct = indexOf (p + ".direct") >= 0 ? pct (get (p + ".direct")) : 0.0f;
    }

    // ---- Chorus stage (stereo, with cross mix) ----
    struct ChorusStage
    {
        bool on = true; DelayLine d[2]; Lfo lfo; Biquad xhp[2];
        float pre = 0, depth = 0, mix = 0, xmix = 0, direct = 1;
        ChorusStage() { for (auto& x : d) x.init (145.0f); for (auto& h : xhp) h.highPass (300.0f); }
        void process (float& l, float& r)
        {
            if (! on) return;
            const float m = lfo.next();
            d[0].push (l); d[1].push (r);
            const float c = pre + msToSamples (ChorusVoice::kCenterMs);
            const float yl = d[0].read (c + depth * (0.5f + 0.5f * m)), yr = d[1].read (c + depth * (0.5f - 0.5f * m));
            const float nl = direct * l + mix * yl + xmix * xhp[0].process (yr);
            const float nr = direct * r + mix * yr + xmix * xhp[1].process (yl);
            l = nl; r = nr;
        }
    };
    void addChorusStage (const std::string& p, bool withWave, bool withCross, bool withDirect)
    {
        addSwitch (p + ".on", "Chorus", "Chorus", 1);
        if (withWave) addChoice (p + ".wave", "LFO Waveform", "Chorus", { "Tri", "Sin" });
        addMs (p + ".pre", "Pre Delay", "Chorus", 0, 125, 4);
        addPct (p + ".rate", "Rate", "Chorus", 25, 1, 100);
        addPct (p + ".depth", "Depth", "Chorus", 50);
        addPct (p + ".mix", "Mix Level", "Chorus", 60);
        if (withCross) addPct (p + ".xmix", "Cross Mix", "Chorus", 20);
        if (withDirect) addPct (p + ".direct", "Direct Level", "Chorus", 100);
    }
    void applyChorusStage (ChorusStage& st, const std::string& p)
    {
        st.on = get (p + ".on") != 0;
        st.lfo.sine = indexOf (p + ".wave") >= 0 && get (p + ".wave") == 1;
        st.lfo.setHz (rateToHz (get (p + ".rate"), 0.05f, 8.0f));
        st.pre = msToSamples (static_cast<float> (get (p + ".pre")));
        st.depth = msToSamples (ChorusVoice::kMaxDepthMs) * pct (get (p + ".depth"));
        st.mix = pct (get (p + ".mix"));
        st.xmix = indexOf (p + ".xmix") >= 0 ? pct (get (p + ".xmix")) : 0.0f;
        st.direct = indexOf (p + ".direct") >= 0 ? pct (get (p + ".direct")) : 1.0f;
    }
};

// 193: Multi 1, EQ > Chorus > Delay > Reverb.
class Multi1 : public MultiBase
{
public:
    Multi1() : MultiBase (193, "Multi 1", "Equalizer + Chorus + Delay + Reverb")
    {
        addEq(); addChorusStage ("cho", true, true, true); addDelayStage ("dly", 1600); addReverbStage ("rev");
        addLevels (false);
    }
    void reset() override { eq.reset(); dly.reset(); rev.core.reset(); }
protected:
    void update() override { applyEq (eq); applyChorusStage (cho, "cho"); applyDelayStage (dly, "dly"); applyReverbStage (rev, "rev"); total = pct (get ("total")); }
    void render (float* l, float* r, int n, const PlayContext&) override
    {
        for (int s = 0; s < n; ++s)
        {
            float a = eq.process (0, l[s]), b = eq.process (1, r[s]);
            cho.process (a, b); dly.process (a, b); rev.process (a, b);
            l[s] = a * total; r[s] = b * total;
        }
    }
private:
    Eq3 eq; ChorusStage cho; DelayStage dly; ReverbStage rev; float total = 1;
};

// 194: Multi 2, EQ > Pitch Shifter (2 voices) > Delay > Reverb.
class Multi2 : public MultiBase
{
public:
    Multi2() : MultiBase (194, "Multi 2", "Equalizer + Pitch Shifter + Delay + Reverb")
    {
        addEq();
        const std::string g = "Pitch Shifter";
        addSwitch ("ps.on", "Pitch Shifter", g, 1);
        for (int i = 1; i <= 2; ++i)
        {
            const std::string p = "ps" + std::to_string (i), n = std::to_string (i);
            addChoice (p + ".mode", "Shift Mode " + n, g, { "High Quality", "High Speed" });
            add ({ p + ".chrom", "Chromatic " + n, g, -24, 24, i == 1 ? 12 : -12, semis });
            add ({ p + ".fine", "Fine " + n, g, -50, 50, i == 1 ? 6 : -6, fineFmt });
            addPct (p + ".mix", "Mix Level " + n, g, 60);
            addPct (p + ".pan", "Pan " + n, g, i == 1 ? 20 : 80);
        }
        addPct ("ps.direct", "Direct Level", g, 100);
        addDelayStage ("dly", 1600); addReverbStage ("rev");
        addLevels (false);
    }
    void reset() override { eq.reset(); dly.reset(); rev.core.reset(); for (auto& p : ps) p.reset(); }
protected:
    void update() override
    {
        applyEq (eq);
        psOn = get ("ps.on") != 0;
        for (int i = 0; i < 2; ++i)
        {
            const std::string p = "ps" + std::to_string (i + 1);
            ps[i].set (get (p + ".chrom"), get (p + ".fine"), get (p + ".mode") == 0);
            mix[i] = pct (get (p + ".mix")); panGains (get (p + ".pan"), gl[i], gr[i]);
        }
        psDirect = pct (get ("ps.direct"));
        applyDelayStage (dly, "dly"); applyReverbStage (rev, "rev"); total = pct (get ("total"));
    }
    void render (float* l, float* r, int n, const PlayContext&) override
    {
        for (int s = 0; s < n; ++s)
        {
            float a = eq.process (0, l[s]), b = eq.process (1, r[s]);
            if (psOn)
            {
                const float mono = 0.5f * (a + b);
                float ol = psDirect * a, orr = psDirect * b;
                for (int i = 0; i < 2; ++i) { const float y = ps[i].process (mono, 0.0f) * mix[i]; ol += y * gl[i]; orr += y * gr[i]; }
                a = ol; b = orr;
            }
            dly.process (a, b); rev.process (a, b);
            l[s] = a * total; r[s] = b * total;
        }
    }
private:
    Eq3 eq; PitchShifterCore ps[2]; DelayStage dly; ReverbStage rev;
    bool psOn = true; float mix[2] = {}, gl[2] = {}, gr[2] = {}, psDirect = 1, total = 1;
};

// 195: Multi 3, EQ > Flanger > Delay > Reverb.
class Multi3 : public MultiBase
{
public:
    Multi3() : MultiBase (195, "Multi 3", "Equalizer + Flanger + Delay + Reverb")
    {
        addEq();
        const std::string g = "Flanger";
        addSwitch ("fl.on", "Flanger", g, 1);
        addPct ("fl.rate", "Rate", g, 15, 1, 100);
        addPct ("fl.depth", "Depth", g, 60);
        addPct ("fl.manual", "Manual", g, 40);
        addChoice ("fl.resmode", "Resonance Mode", g, { "Mixed", "Unmixed" });
        add ({ "fl.res", "Resonance", g, -100, 100, 40, fmt::signedPct });
        add ({ "fl.phase", "Modulation Phase", g, -180, 180, 90, [] (int v) { return std::to_string (v) + "deg"; } });
        addPct ("fl.mix", "Mix Level", g, 70);
        addDelayStage ("dly", 1600); addReverbStage ("rev");
        addLevels (false);
    }
    void reset() override { eq.reset(); dly.reset(); rev.core.reset(); for (auto& f : fl) f.reset(); }
protected:
    void update() override
    {
        applyEq (eq);
        flOn = get ("fl.on") != 0;
        lfo.setHz (rateToHz (get ("fl.rate"), 0.03f, 8.0f));
        depth = pct (get ("fl.depth"));
        manualMs = 0.25f * std::pow (2.0f, pct (get ("fl.manual")) * 5.0f);
        unmixed = get ("fl.resmode") == 1;
        res = static_cast<float> (get ("fl.res")) * 0.009f;
        phaseOff = static_cast<float> (get ("fl.phase")) / 360.0f;
        mix = pct (get ("fl.mix"));
        applyDelayStage (dly, "dly"); applyReverbStage (rev, "rev"); total = pct (get ("total"));
    }
    void render (float* l, float* r, int n, const PlayContext&) override
    {
        for (int s = 0; s < n; ++s)
        {
            float a = eq.process (0, l[s]), b = eq.process (1, r[s]);
            lfo.next();
            if (flOn)
            {
                float* io[2] = { &a, &b };
                for (int c = 0; c < 2; ++c)
                {
                    const float m = lfo.valueAtOffset (c == 0 ? 0.0f : phaseOff);
                    const float d = msToSamples (manualMs * std::pow (2.0f, -depth * 2.0f * (0.5f + 0.5f * m)));
                    *io[c] = *io[c] + mix * fl[c].process (*io[c], d, res, unmixed);
                }
            }
            dly.process (a, b); rev.process (a, b);
            l[s] = a * total; r[s] = b * total;
        }
    }
private:
    Eq3 eq; FlangerCore fl[2]; Lfo lfo; DelayStage dly; ReverbStage rev;
    bool flOn = true, unmixed = false; float depth = 0, manualMs = 2, res = 0, phaseOff = 0.25f, mix = 0.7f, total = 1;
};

// 196: Multi 4, Phaser > Delay > Chorus > Panning > Reverb.
class Multi4 : public MultiBase
{
public:
    Multi4() : MultiBase (196, "Multi 4", "Phaser + Delay + Chorus + Panning + Reverb")
    {
        const std::string g = "Phaser";
        addSwitch ("ph.on", "Phaser", g, 1);
        addPct ("ph.rate", "Rate", g, 20, 1, 100);
        addPct ("ph.depth", "Depth", g, 60);
        addPct ("ph.manual", "Manual", g, 40);
        addPct ("ph.res", "Resonance", g, 30);
        addPct ("ph.mix", "Mix Level", g, 100);
        addPct ("ph.direct", "Direct Level", g, 100);
        addDelayStage ("dly", 1600);
        addChorusStage ("cho", false, false, false);
        addSwitch ("pan.on", "Panning", "Panning", 1);
        addPct ("pan.rate", "Rate", "Panning", 30, 1, 100);
        addPct ("pan.depth", "Depth", "Panning", 60);
        addReverbStage ("rev");
        addLevels (false);
    }
    void reset() override { dly.reset(); rev.core.reset(); for (auto& p : ph) p.reset(); }
protected:
    void update() override
    {
        phOn = get ("ph.on") != 0;
        phLfo.setHz (rateToHz (get ("ph.rate"), 0.03f, 8.0f));
        phDepth = pct (get ("ph.depth")) * 5.0f;
        phManual = 60.0f * std::pow (2.0f, pct (get ("ph.manual")) * 6.0f);
        phRes = pct (get ("ph.res")) * 0.85f;
        phMix = pct (get ("ph.mix")); phDirect = pct (get ("ph.direct"));
        for (auto& p : ph) p.stages = 8;
        applyDelayStage (dly, "dly"); applyChorusStage (cho, "cho");
        panOn = get ("pan.on") != 0; panLfo.setHz (rateToHz (get ("pan.rate"), 0.05f, 8.0f)); panDepth = pct (get ("pan.depth"));
        applyReverbStage (rev, "rev"); total = pct (get ("total"));
    }
    void render (float* l, float* r, int n, const PlayContext&) override
    {
        for (int s = 0; s < n; ++s)
        {
            float a = l[s], b = r[s];
            if (phOn)
            {
                const float m = phLfo.next();
                const float hz = clampf (phManual * std::pow (2.0f, phDepth * 0.5f * (m + 1.0f)), 20.0f, 18000.0f);
                a = phDirect * a + phMix * ph[0].process (a, hz, phRes);
                b = phDirect * b + phMix * ph[1].process (b, hz, phRes);
            }
            dly.process (a, b); cho.process (a, b);
            if (panOn)
            {
                const float p = 0.5f + 0.5f * panLfo.next() * panDepth;
                const float mono = 0.5f * (a + b);
                a = mono * std::cos (p * 0.5f * kPi) * 1.4142f; b = mono * std::sin (p * 0.5f * kPi) * 1.4142f;
            }
            rev.process (a, b);
            l[s] = a * total; r[s] = b * total;
        }
    }
private:
    PhaserCore ph[2]; Lfo phLfo, panLfo; DelayStage dly; ChorusStage cho; ReverbStage rev;
    bool phOn = true, panOn = true;
    float phDepth = 0, phManual = 400, phRes = 0, phMix = 1, phDirect = 1, panDepth = 0, total = 1;
};

// 197: Multi 5, Vibrato (+ Tremolo or Panning) > Delay > Reverb.
class Multi5 : public MultiBase
{
public:
    Multi5() : MultiBase (197, "Multi 5", "Vibrato + Delay + Reverb")
    {
        const std::string g = "Vibrato";
        addSwitch ("vib.on", "Vibrato", g, 1);
        addPct ("vib.rate", "Rate", g, 45, 1, 100);
        addPct ("vib.depth", "Depth", g, 40);
        addPct ("vib.rise", "Rise Time", g, 30, 1, 100);
        addPct ("vib.fall", "Fall Time", g, 30, 1, 100);
        addChoice ("vib.pmode", "Panning Mode", g, { "Tremolo", "Panning" }, 1);
        addChoice ("vib.pwave", "Panning LFO Waveform", g, { "Tri", "Sin" });
        addPct ("vib.pdepth", "Panning Depth", g, 30);
        addDelayStage ("dly", 1600); addReverbStage ("rev");
        addLevels (false);
        for (auto& d : vd) d.init (30.0f);
    }
    void reset() override { dly.reset(); rev.core.reset(); for (auto& d : vd) d.clear(); }
protected:
    void update() override
    {
        vibOn = get ("vib.on") != 0;
        lfo.setHz (rateToHz (get ("vib.rate"), 0.5f, 12.0f)); lfo.sine = true;
        depth = msToSamples (3.0f) * pct (get ("vib.depth"));
        rise = onePoleCoef (pctToSeconds (get ("vib.rise"), 0.02f, 4.0f));
        fall = onePoleCoef (pctToSeconds (get ("vib.fall"), 0.02f, 4.0f));
        panMode = get ("vib.pmode"); panLfo.sine = get ("vib.pwave") == 1; panDepth = pct (get ("vib.pdepth"));
        applyDelayStage (dly, "dly"); applyReverbStage (rev, "rev"); total = pct (get ("total"));
    }
    void render (float* l, float* r, int n, const PlayContext& ctx) override
    {
        // Vibrato swells in and out with Rise/Fall Time when switched (CONTROL toggles it).
        const bool active = vibOn != ctx.controlSwitch;
        panLfo.inc = lfo.inc; // tremolo/panning shares the vibrato rate
        for (int s = 0; s < n; ++s)
        {
            const float t = active ? 1.0f : 0.0f;
            amount = t + (active ? rise : fall) * (amount - t);
            const float m = lfo.next(), pm = panLfo.next();
            float a = l[s], b = r[s];
            vd[0].push (a); vd[1].push (b);
            a = vd[0].read (msToSamples (4.0f) + amount * depth * (1.0f + m));
            b = vd[1].read (msToSamples (4.0f) + amount * depth * (1.0f + m));
            if (panMode == 0) { const float g = 1.0f - amount * panDepth * 0.5f * (1.0f - pm); a *= g; b *= g; }
            else { const float p = 0.5f + 0.5f * amount * panDepth * pm; const float mono = 0.5f * (a + b); a = mono * std::cos (p * 0.5f * kPi) * 1.4142f; b = mono * std::sin (p * 0.5f * kPi) * 1.4142f; }
            dly.process (a, b); rev.process (a, b);
            l[s] = a * total; r[s] = b * total;
        }
    }
private:
    DelayLine vd[2]; Lfo lfo, panLfo; DelayStage dly; ReverbStage rev;
    bool vibOn = true; int panMode = 1;
    float depth = 0, rise = 0, fall = 0, amount = 0, panDepth = 0, total = 1;
};

// ---------------------------------------------------------------------------
// 198 / 199: parallel effects with an input selector each (L, R or L+R).
namespace {
inline float selectInput (int sel, float l, float r) { return sel == 0 ? l : sel == 1 ? r : 0.5f * (l + r); }
const std::vector<std::string> kInputs = { "Lch", "Rch", "L+R" };
} // namespace

class ModDelayReverb : public MultiBase
{
public:
    ModDelayReverb() : MultiBase (198, "Modulation Delay/Reverb", "Modulation Delay / Reverb")
    {
        addSwitch ("dly.on", "Delay", "Delay", 1);
        addChoice ("dly.in", "Input Select", "Delay", kInputs, 0);
        addMs ("dly.time", "Delay Time", "Delay", 1, 1600, 350);
        addPct ("dly.fb", "Feedback", "Delay", 30, 0, 120);
        addHfDamp ("dly", "Delay");
        addPct ("dly.mix", "Mix Level", "Delay", 60);
        addPct ("dly.xmix", "Cross Mix", "Delay", 20);
        addSwitch ("mod.on", "Modulation", "Modulation", 1);
        addChoice ("mod.wave", "LFO Waveform", "Modulation", { "Tri", "Sin" });
        addPct ("mod.rate", "Rate", "Modulation", 20, 1, 100);
        addPct ("mod.depth", "Depth", "Modulation", 30);
        addEq ("eqd", "Delay EQ");
        addSwitch ("rev.on", "Reverb", "Reverb", 1);
        addChoice ("rev.in", "Input Select", "Reverb", kInputs, 1);
        addReverbCore ("rev", "Reverb", 140, false, false, true);
        addPct ("rev.mix", "Mix Level", "Reverb", 60);
        addEq ("eqr", "Reverb EQ");
        addLevels();
        for (auto& d : dl) d.init (1620.0f);
        xhp[0].highPass (300.0f); xhp[1].highPass (300.0f);
    }
    void reset() override { for (auto& d : dl) d.clear(); core.reset(); eqd.reset(); eqr.reset(); }
protected:
    void update() override
    {
        dOn = get ("dly.on") != 0; dIn = get ("dly.in");
        samples = msToSamples (static_cast<float> (get ("dly.time")));
        fb = pct (get ("dly.fb")); for (auto& d : damp) d.set (get ("dly.hff"), get ("dly.hfl"));
        dMix = pct (get ("dly.mix")); xmix = pct (get ("dly.xmix"));
        modOn = get ("mod.on") != 0; lfo.sine = get ("mod.wave") == 1; lfo.setHz (rateToHz (get ("mod.rate"), 0.05f, 8.0f));
        modDepth = msToSamples (5.0f) * pct (get ("mod.depth"));
        applyEq (eqd, "eqd"); applyEq (eqr, "eqr");
        // Turning the delay off also turns off its modulation and EQ; same for the reverb's EQ.
        rOn = get ("rev.on") != 0; rIn = get ("rev.in");
        core.set (tables::reverbTimeS (get ("rev.time")), static_cast<float> (get ("rev.pre")), get ("rev.hff"), get ("rev.hfl"), 1.0f, 10.0f, 0.3f,
                  tables::lpfHz (get ("rev.lpf")), tables::hpfHz (get ("rev.hpf")));
        rMix = pct (get ("rev.mix"));
        direct = pct (get ("direct")); total = pct (get ("total"));
    }
    void render (float* l, float* r, int n, const PlayContext&) override
    {
        for (int s = 0; s < n; ++s)
        {
            float ol = direct * l[s], orr = direct * r[s];
            if (dOn)
            {
                const float x = selectInput (dIn, l[s], r[s]);
                const float m = modOn ? lfo.next() * modDepth : 0.0f;
                const float yl = dl[0].read (samples + modDepth + m), yr = dl[1].read (samples + modDepth - m);
                dl[0].push (sat (x + fb * damp[0].process (yl)));
                dl[1].push (sat (x + fb * damp[1].process (yr)));
                ol += eqd.process (0, dMix * yl + xmix * xhp[0].process (yr));
                orr += eqd.process (1, dMix * yr + xmix * xhp[1].process (yl));
            }
            if (rOn)
            {
                const float x = selectInput (rIn, l[s], r[s]);
                float tl, tr, el, er; core.process (x, x, tl, tr, el, er);
                ol += eqr.process (0, rMix * tl); orr += eqr.process (1, rMix * tr);
            }
            l[s] = ol * total; r[s] = orr * total;
        }
    }
private:
    DelayLine dl[2]; HfDamp damp[2]; Biquad xhp[2]; Lfo lfo; Eq3 eqd, eqr; ReverbCore core;
    bool dOn = true, rOn = true, modOn = true; int dIn = 0, rIn = 1;
    float samples = 1, fb = 0, dMix = 0, xmix = 0, modDepth = 0, rMix = 0, direct = 1, total = 1;
};

class ReverbReverbDelay : public MultiBase
{
public:
    ReverbReverbDelay() : MultiBase (199, "Reverb/Reverb/Delay", "Reverb / Reverb / Delay")
    {
        for (int i = 1; i <= 2; ++i)
        {
            const std::string p = "rv" + std::to_string (i), g = "Reverb " + std::to_string (i);
            addSwitch (p + ".on", "Reverb", g, 1);
            addChoice (p + ".in", "Input Select", g, kInputs, i == 1 ? 0 : 1);
            addReverbCore (p, g, 140, false, false, true);
            addPct (p + ".mix", "Mix Level", g, 60);
        }
        addSwitch ("dly.on", "Delay", "Delay", 1);
        addChoice ("dly.in", "Input Select", "Delay", kInputs, 2);
        addMs ("dly.time", "Delay Time", "Delay", 1, 620, 250);
        addPct ("dly.fb", "Feedback", "Delay", 25, 0, 120);
        addHfDamp ("dly", "Delay");
        addPct ("dly.mix", "Mix Level", "Delay", 40);
        addLevels();
        rv[0].setType (ReverbType::Hall1); rv[1].setType (ReverbType::Room1);
        dl.init (630.0f);
    }
    void reset() override { for (auto& c : rv) c.reset(); dl.clear(); damp.reset(); }
protected:
    void update() override
    {
        for (int i = 0; i < 2; ++i)
        {
            const std::string p = "rv" + std::to_string (i + 1);
            on[i] = get (p + ".on") != 0; in[i] = get (p + ".in"); mix[i] = pct (get (p + ".mix"));
            rv[i].set (tables::reverbTimeS (get (p + ".time")), static_cast<float> (get (p + ".pre")), get (p + ".hff"), get (p + ".hfl"), 1.0f, 10.0f, 0.3f,
                       tables::lpfHz (get (p + ".lpf")), tables::hpfHz (get (p + ".hpf")));
        }
        dOn = get ("dly.on") != 0; dIn = get ("dly.in");
        samples = msToSamples (static_cast<float> (get ("dly.time")));
        fb = pct (get ("dly.fb")); damp.set (get ("dly.hff"), get ("dly.hfl")); dMix = pct (get ("dly.mix"));
        direct = pct (get ("direct")); total = pct (get ("total"));
    }
    void render (float* l, float* r, int n, const PlayContext&) override
    {
        for (int s = 0; s < n; ++s)
        {
            float ol = direct * l[s], orr = direct * r[s];
            for (int i = 0; i < 2; ++i)
            {
                if (! on[i]) continue;
                const float x = selectInput (in[i], l[s], r[s]);
                float tl, tr, el, er; rv[i].process (x, x, tl, tr, el, er);
                ol += mix[i] * tl; orr += mix[i] * tr;
            }
            if (dOn)
            {
                const float y = dl.read (samples);
                dl.push (sat (selectInput (dIn, l[s], r[s]) + fb * damp.process (y)));
                ol += dMix * y; orr += dMix * y;
            }
            l[s] = ol * total; r[s] = orr * total;
        }
    }
private:
    ReverbCore rv[2]; DelayLine dl; HfDamp damp;
    bool on[2] = { true, true }, dOn = true; int in[2] = { 0, 1 }, dIn = 2;
    float mix[2] = {}, samples = 1, fb = 0, dMix = 0, direct = 1, total = 1;
};

std::unique_ptr<Algorithm> makeMultiAlgorithm (int n)
{
    switch (n)
    {
        case 193: return std::make_unique<Multi1>();
        case 194: return std::make_unique<Multi2>();
        case 195: return std::make_unique<Multi3>();
        case 196: return std::make_unique<Multi4>();
        case 197: return std::make_unique<Multi5>();
        case 198: return std::make_unique<ModDelayReverb>();
        case 199: return std::make_unique<ReverbReverbDelay>();
        default: return nullptr;
    }
}

std::unique_ptr<Algorithm> createAlgorithm (int n)
{
    std::unique_ptr<Algorithm> a;
    if (n >= 161 && n <= 171) a = makeReverbAlgorithm (n);
    else if (n >= 172 && n <= 176) a = makeDelayAlgorithm (n);
    else if (n >= 183 && n <= 185) a = makePitchAlgorithm (n);
    else if (n == 192) a = makeVocoderAlgorithm (n);
    else if (n >= 193 && n <= 199) a = makeMultiAlgorithm (n);
    else a = makeModAlgorithm (n);
    if (a) { a->loadDefaults(); a->commit(); }
    return a;
}

} // namespace rsp
