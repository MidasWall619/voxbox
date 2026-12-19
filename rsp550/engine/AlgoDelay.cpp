// Delay algorithms 172-176.
#include "Algorithms.h"

namespace rsp {

namespace {
// Fixed-point DSPs saturate rather than overflow; feedback above 100% runs
// away into this ceiling instead of to infinity.
inline float sat (float x) { return clampf (x, -1.0f, 1.0f); }
inline float fbGain (int v) { return pct (v); } // 0..120%
} // namespace

// ---------------------------------------------------------------------------
// 172: 8 Tap Delay. One delay memory fed from L+R; each tap has its own time,
// feedback (back into the shared input), pan and mix level.
class EightTapDelay : public Algorithm
{
public:
    EightTapDelay() : Algorithm (172, "8 Tap Delay", "Delay x 8 + Equalizer")
    {
        static const int times[8] = { 125, 250, 375, 500, 625, 750, 875, 1000 };
        static const int pans[8] = { 0, 100, 25, 75, 10, 90, 40, 60 };
        for (int i = 0; i < 8; ++i)
        {
            const std::string p = "tap" + std::to_string (i + 1), g = "Tap " + std::to_string (i + 1);
            addSwitch (p + ".on", "Delay", g, i < 4 ? 1 : 0);
            addMs (p + ".time", "Delay Time", g, 1, 2700, times[i]);
            addPct (p + ".fb", "Feedback", g, i == 0 ? 20 : 0, 0, 120);
            addPct (p + ".pan", "Pan", g, pans[i]);
            addPct (p + ".mix", "Mix Level", g, 70);
        }
        addEq();
        addLevels();
        line.init (2710.0f);
    }
    void reset() override { line.clear(); eq.reset(); }

protected:
    void update() override
    {
        for (int i = 0; i < 8; ++i)
        {
            const std::string p = "tap" + std::to_string (i + 1);
            auto& t = taps[i];
            t.on = get (p + ".on") != 0;
            t.samples = msToSamples (static_cast<float> (get (p + ".time")));
            t.fb = fbGain (get (p + ".fb"));
            panGains (get (p + ".pan"), t.gl, t.gr);
            const float m = pct (get (p + ".mix")); t.gl *= m; t.gr *= m;
        }
        applyEq (eq);
        direct = pct (get ("direct")); total = pct (get ("total"));
    }
    void render (float* l, float* r, int n, const PlayContext&) override
    {
        for (int s = 0; s < n; ++s)
        {
            float in = 0.5f * (l[s] + r[s]), ol = 0, orr = 0;
            for (auto& t : taps)
            {
                if (! t.on) continue;
                const float y = line.read (t.samples);
                in += t.fb * y; ol += t.gl * y; orr += t.gr * y;
            }
            line.push (sat (in));
            l[s] = (direct * l[s] + eq.process (0, ol)) * total;
            r[s] = (direct * r[s] + eq.process (1, orr)) * total;
        }
    }
private:
    struct Tap { bool on = false; float samples = 1, fb = 0, gl = 0, gr = 0; } taps[8];
    DelayLine line; Eq3 eq; float direct = 1, total = 1;
};

// ---------------------------------------------------------------------------
// 173: 4 Tap Delay. Taps 1-2 are auto-panned by an LFO, taps 3-4 have fixed
// pans. Feedback comes from its own tap position, through HF damp and an HPF.
class FourTapDelay : public Algorithm
{
public:
    FourTapDelay() : Algorithm (173, "4 Tap Delay", "Delay x 4 + Feedback + Equalizer")
    {
        static const int times[4] = { 150, 300, 450, 600 };
        for (int i = 0; i < 4; ++i)
        {
            const std::string p = "tap" + std::to_string (i + 1), g = "Tap " + std::to_string (i + 1);
            addSwitch (p + ".on", "Delay", g, 1);
            addMs (p + ".time", "Delay Time", g, 1, 2700, times[i]);
            if (i >= 2) addPct (p + ".pan", "Pan", g, i == 2 ? 20 : 80);
            addPct (p + ".mix", "Mix Level", g, 70);
            if (i < 2)
            {
                addChoice (p + ".wave", "LFO Waveform", g, { "Tri", "Sin" });
                addPct (p + ".prate", "Pan Rate", g, i == 0 ? 30 : 45, 1, 100);
                addPct (p + ".pdepth", "Pan Depth", g, 80);
            }
        }
        addSwitch ("fb.on", "Feedback", "Feedback", 1);
        addMs ("fb.pos", "Position", "Feedback", 1, 2700, 600);
        addPct ("fb.level", "Level", "Feedback", 30, 0, 120);
        addHfDamp ("fb", "Feedback");
        add ({ "fb.hpf", "Feedback HPF", "Feedback", 0, 12, 0, fmt::fbHpf });
        addEq();
        addLevels();
        line.init (2710.0f);
    }
    void reset() override { line.clear(); eq.reset(); damp.reset(); hpf.reset(); }

protected:
    void update() override
    {
        for (int i = 0; i < 4; ++i)
        {
            const std::string p = "tap" + std::to_string (i + 1);
            taps[i].on = get (p + ".on") != 0;
            taps[i].samples = msToSamples (static_cast<float> (get (p + ".time")));
            taps[i].mix = pct (get (p + ".mix"));
            if (i >= 2) panGains (get (p + ".pan"), taps[i].gl, taps[i].gr);
        }
        for (int i = 0; i < 2; ++i)
        {
            const std::string p = "tap" + std::to_string (i + 1);
            lfo[i].sine = get (p + ".wave") == 1; lfo[i].setHz (rateToHz (get (p + ".prate"), 0.05f, 8.0f));
            panDepth[i] = pct (get (p + ".pdepth"));
        }
        fbOn = get ("fb.on") != 0;
        fbSamples = msToSamples (static_cast<float> (get ("fb.pos")));
        fbLevel = fbGain (get ("fb.level"));
        damp.set (get ("fb.hff"), get ("fb.hfl"));
        const float hz = tables::fbHpfHz (get ("fb.hpf"));
        hpfOn = hz > 0; if (hpfOn) hpf.highPass (hz);
        applyEq (eq);
        direct = pct (get ("direct")); total = pct (get ("total"));
    }
    void render (float* l, float* r, int n, const PlayContext&) override
    {
        for (int s = 0; s < n; ++s)
        {
            const float m0 = lfo[0].next() * panDepth[0], m1 = lfo[1].next() * panDepth[1]; // -1..1
            float fb = 0;
            if (fbOn)
            {
                fb = damp.process (line.read (fbSamples));
                if (hpfOn) fb = hpf.process (fb);
            }
            line.push (sat (0.5f * (l[s] + r[s]) + fbLevel * fb));
            float ol = 0, orr = 0;
            for (int i = 0; i < 4; ++i)
            {
                if (! taps[i].on) continue;
                const float y = line.read (taps[i].samples) * taps[i].mix;
                if (i < 2)
                {
                    const float pos = clampf (0.5f + 0.5f * (i == 0 ? m0 : -m1), 0.0f, 1.0f) * 0.5f * kPi;
                    ol += y * std::cos (pos); orr += y * std::sin (pos);
                }
                else { ol += y * taps[i].gl; orr += y * taps[i].gr; }
            }
            l[s] = (direct * l[s] + eq.process (0, ol)) * total;
            r[s] = (direct * r[s] + eq.process (1, orr)) * total;
        }
    }
private:
    struct Tap { bool on = true; float samples = 1, mix = 0, gl = 0.7f, gr = 0.7f; } taps[4];
    DelayLine line; Lfo lfo[2]; HfDamp damp; Biquad hpf; Eq3 eq;
    bool fbOn = true, hpfOn = false; float fbSamples = 1, fbLevel = 0, panDepth[2] {}, direct = 1, total = 1;
};

// ---------------------------------------------------------------------------
// 174: Stereo Delay with feedback, cross feedback and modulation.
class StereoDelay : public Algorithm
{
public:
    StereoDelay() : Algorithm (174, "Stereo Delay", "Delay + Modulation + Equalizer")
    {
        addMs ("dly.time", "Delay Time", "Delay", 1, 1300, 380);
        addPct ("dly.fb", "Feedback", "Delay", 30, 0, 120);
        addPct ("dly.xfb", "Cross Feedback", "Delay", 0, 0, 120);
        addHfDamp ("dly", "Delay");
        add ({ "dly.hpf", "Feedback HPF", "Delay", 0, 12, 0, fmt::fbHpf });
        addPct ("dly.mix", "Mix Level", "Delay", 60);
        addSwitch ("mod.on", "Modulation", "Modulation", 0);
        addChoice ("mod.wave", "LFO Waveform", "Modulation", { "Tri", "Sin" });
        addPct ("mod.rate", "Rate", "Modulation", 20, 1, 100);
        addPct ("mod.depth", "Depth", "Modulation", 20);
        addChoice ("mod.pol", "LR Polarity", "Modulation", { "Invert", "Synchro" });
        addEq();
        addLevels();
        for (auto& d : line) d.init (1320.0f);
    }
    void reset() override { for (int c = 0; c < 2; ++c) { line[c].clear(); damp[c].reset(); hpf[c].reset(); } eq.reset(); }

protected:
    void update() override
    {
        samples = msToSamples (static_cast<float> (get ("dly.time")));
        fb = fbGain (get ("dly.fb")); xfb = fbGain (get ("dly.xfb"));
        for (int c = 0; c < 2; ++c) damp[c].set (get ("dly.hff"), get ("dly.hfl"));
        const float hz = tables::fbHpfHz (get ("dly.hpf")); hpfOn = hz > 0;
        if (hpfOn) for (auto& h : hpf) h.highPass (hz);
        mix = pct (get ("dly.mix"));
        modOn = get ("mod.on") != 0;
        lfo.sine = get ("mod.wave") == 1; lfo.setHz (rateToHz (get ("mod.rate"), 0.05f, 10.0f));
        modDepth = msToSamples (5.0f) * pct (get ("mod.depth")); // up to +-5 ms (assumed)
        invert = get ("mod.pol") == 0;
        applyEq (eq);
        direct = pct (get ("direct")); total = pct (get ("total"));
    }
    void render (float* l, float* r, int n, const PlayContext&) override
    {
        for (int s = 0; s < n; ++s)
        {
            const float m = modOn ? lfo.next() * modDepth : 0.0f;
            float y[2];
            y[0] = line[0].read (samples + modDepth + m);
            y[1] = line[1].read (samples + modDepth + (invert ? -m : m));
            float f[2];
            for (int c = 0; c < 2; ++c) { f[c] = damp[c].process (y[c]); if (hpfOn) f[c] = hpf[c].process (f[c]); }
            line[0].push (sat (l[s] + fb * f[0] + xfb * f[1]));
            line[1].push (sat (r[s] + fb * f[1] + xfb * f[0]));
            l[s] = (direct * l[s] + eq.process (0, mix * y[0])) * total;
            r[s] = (direct * r[s] + eq.process (1, mix * y[1])) * total;
        }
    }
private:
    DelayLine line[2]; HfDamp damp[2]; Biquad hpf[2]; Eq3 eq; Lfo lfo;
    float samples = 1, fb = 0, xfb = 0, mix = 0, modDepth = 0, direct = 1, total = 1;
    bool hpfOn = false, modOn = false, invert = true;
};

// ---------------------------------------------------------------------------
// 175: Tempo Delay. Delay time = note interval at the tempo. The tempo comes
// from the Tempo parameter, from taps on CONTROL, or from MIDI clock / host.
class TempoDelay : public Algorithm
{
public:
    TempoDelay() : Algorithm (175, "Tempo Delay", "Tempo Delay + Modulation + Equalizer")
    {
        add ({ "tmp.tempo", "Tempo", "Tempo Delay", 46, 280, 120, [] (int v) { return std::to_string (v) + " BPM"; } });
        addChoice ("tmp.interval", "Interval", "Tempo Delay", { "16th", "Tri 8th", "8th", "Dot 8th", "Tri Quarter", "Quarter" }, 3);
        addChoice ("tmp.source", "Tempo Control", "Tempo Delay", { "No Control", "Control SW", "MIDI Clock" }, 0);
        addPct ("tmp.fb", "Feedback", "Tempo Delay", 35, 0, 120);
        addHfDamp ("tmp", "Tempo Delay");
        add ({ "tmp.hpf", "Feedback HPF", "Tempo Delay", 0, 12, 0, fmt::fbHpf });
        add ({ "tmp.sep", "Separation", "Tempo Delay", 0, 100, 75, [] (int v) { return std::to_string (v * 2 - 100) + "%"; } });
        addPct ("tmp.mix", "Mix Level", "Tempo Delay", 60);
        addSwitch ("mod.on", "Modulation", "Modulation", 0);
        addChoice ("mod.wave", "LFO Waveform", "Modulation", { "Tri", "Sin" });
        addPct ("mod.rate", "Rate", "Modulation", 20, 1, 100);
        addPct ("mod.depth", "Depth", "Modulation", 20);
        addEq();
        addLevels();
        lineA.init (1340.0f); lineB.init (1340.0f); // quarter note at 46 BPM = 1304 ms
    }
    void reset() override { lineA.clear(); lineB.clear(); damp.reset(); dampB.reset(); hpf.reset(); hpfB.reset(); eq.reset(); }

    // Tap tempo from the CONTROL switch: called with the time between presses.
    void tap (double secondsSinceLast) { if (secondsSinceLast > 0.2 && secondsSinceLast < 1.31) tappedBpm = 60.0 / secondsSinceLast; }

protected:
    void update() override
    {
        static const float beats[6] = { 0.25f, 1.0f / 3.0f, 0.5f, 0.75f, 2.0f / 3.0f, 1.0f };
        beatsPerRepeat = beats[std::clamp (get ("tmp.interval"), 0, 5)];
        source = get ("tmp.source");
        fb = fbGain (get ("tmp.fb"));
        damp.set (get ("tmp.hff"), get ("tmp.hfl")); dampB.set (get ("tmp.hff"), get ("tmp.hfl"));
        const float hz = tables::fbHpfHz (get ("tmp.hpf")); hpfOn = hz > 0; if (hpfOn) { hpf.highPass (hz); hpfB.highPass (hz); }
        sep = static_cast<float> (get ("tmp.sep") * 2 - 100) * 0.01f;
        mix = pct (get ("tmp.mix"));
        modOn = get ("mod.on") != 0; lfo.sine = get ("mod.wave") == 1;
        lfo.setHz (rateToHz (get ("mod.rate"), 0.05f, 10.0f));
        modDepth = msToSamples (5.0f) * pct (get ("mod.depth"));
        applyEq (eq);
        direct = pct (get ("direct")); total = pct (get ("total"));
    }
    void render (float* l, float* r, int n, const PlayContext& ctx) override
    {
        double bpm = get ("tmp.tempo");
        if (source == 1 && tappedBpm > 0) bpm = tappedBpm;
        if (source == 2 && ctx.hostBpm > 0) bpm = ctx.hostBpm;
        bpm = std::clamp (bpm, 46.0, 280.0);
        const float target = static_cast<float> (60.0 / bpm) * beatsPerRepeat * kFs;
        if (! timeInit) { timeSm.reset (target); timeInit = true; }
        else if (target != timeSm.target) timeSm.set (target, 2400);
        // Separation: blend from mono repeats (0) to full ping-pong (+-100%);
        // the sign picks which side the first repeat lands on.
        const float a = std::abs (sep);
        for (int s = 0; s < n; ++s)
        {
            const float t = timeSm.next();
            const float m = modOn ? lfo.next() * modDepth : 0.0f;
            const float ya = lineA.read (t + modDepth + m), yb = lineB.read (t + modDepth + m);
            float fa = damp.process (ya), fbk = dampB.process (yb);
            if (hpfOn) { fa = hpf.process (fa); fbk = hpfB.process (fbk); }
            lineA.push (sat (0.5f * (l[s] + r[s]) + fb * fbk));
            lineB.push (sat (fb * fa));
            const float mono = (ya + yb) * 0.7071f;
            const float pl = sep >= 0 ? ya : yb, pr = sep >= 0 ? yb : ya;
            const float ol = mix * ((1.0f - a) * mono + a * pl);
            const float orr = mix * ((1.0f - a) * mono + a * pr);
            l[s] = (direct * l[s] + eq.process (0, ol)) * total;
            r[s] = (direct * r[s] + eq.process (1, orr)) * total;
        }
    }
private:
    DelayLine lineA, lineB; HfDamp damp, dampB; Biquad hpf, hpfB; Eq3 eq; Lfo lfo; Smoothed timeSm;
    float beatsPerRepeat = 0.75f, fb = 0, sep = 0, mix = 0, modDepth = 0, direct = 1, total = 1;
    int source = 0; bool hpfOn = false, modOn = false, timeInit = false; double tappedBpm = 0;
};

// ---------------------------------------------------------------------------
// 176: Simple Delay, up to 2600 ms, independent L and R.
class SimpleDelay : public Algorithm
{
public:
    SimpleDelay() : Algorithm (176, "Simple Delay", "Delay")
    {
        addMs ("dly.time", "Delay Time", "Delay", 0, 2600, 300);
        addPct ("dly.fb", "Feedback", "Delay", 30, 0, 120);
        addPct ("dly.mix", "Mix Level", "Delay", 60);
        addLevels();
        for (auto& d : line) d.init (2610.0f);
    }
    void reset() override { for (auto& d : line) d.clear(); }
protected:
    void update() override
    {
        samples = msToSamples (static_cast<float> (get ("dly.time")));
        fb = fbGain (get ("dly.fb")); mix = pct (get ("dly.mix"));
        direct = pct (get ("direct")); total = pct (get ("total"));
    }
    void render (float* l, float* r, int n, const PlayContext&) override
    {
        for (int s = 0; s < n; ++s)
        {
            const float yl = line[0].read (samples), yr = line[1].read (samples);
            line[0].push (sat (l[s] + fb * yl)); line[1].push (sat (r[s] + fb * yr));
            l[s] = (direct * l[s] + mix * yl) * total;
            r[s] = (direct * r[s] + mix * yr) * total;
        }
    }
private:
    DelayLine line[2]; float samples = 1, fb = 0, mix = 0, direct = 1, total = 1;
};

std::unique_ptr<Algorithm> makeDelayAlgorithm (int n)
{
    switch (n)
    {
        case 172: return std::make_unique<EightTapDelay>();
        case 173: return std::make_unique<FourTapDelay>();
        case 174: return std::make_unique<StereoDelay>();
        case 175: return std::make_unique<TempoDelay>();
        case 176: return std::make_unique<SimpleDelay>();
        default: return nullptr;
    }
}

} // namespace rsp
