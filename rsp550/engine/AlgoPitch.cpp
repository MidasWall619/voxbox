// Pitch shifter algorithms 183-185.
#include "Algorithms.h"
#include "Blocks.h"

namespace rsp {

namespace {
std::string semis (int v) { return (v > 0 ? "+" : "") + std::to_string (v) + "st"; }
std::string fine (int v) { return (v > 0 ? "+" : "") + std::to_string (v); }
} // namespace

class PitchBase : public Algorithm
{
public:
    using Algorithm::Algorithm;
protected:
    void addShifter (const std::string& p, const std::string& g, int chromDef, bool mode, bool feedback, bool pan, int panDef, bool withSwitch = true)
    {
        if (withSwitch) addSwitch (p + ".on", "Pitch Shifter", g, 1);
        if (mode) addChoice (p + ".mode", "Shift Mode", g, { "High Quality", "High Speed" });
        add ({ p + ".chrom", "Chromatic", g, -24, 24, chromDef, semis });
        add ({ p + ".fine", "Fine", g, -50, 50, 0, fine });
        addMs (p + ".pre", "Pre Delay", g, 0, 600, 0);
        if (feedback) addPct (p + ".fb", "Feedback", g, 0, 0, 120);
        addPct (p + ".mix", "Mix Level", g, 80);
        if (pan) addPct (p + ".pan", "Pan", g, panDef);
    }
    struct Voice
    {
        PitchShifterCore core[2]; bool on = true; float pre = 0, fb = 0, mix = 1, gl = 0.7f, gr = 0.7f, last[2] = {};
    };
    void applyShifter (Voice& v, const std::string& p)
    {
        v.on = indexOf (p + ".on") < 0 || get (p + ".on") != 0;
        const bool hq = indexOf (p + ".mode") < 0 || get (p + ".mode") == 0;
        for (auto& c : v.core) c.set (get (p + ".chrom"), get (p + ".fine"), hq);
        v.pre = msToSamples (static_cast<float> (get (p + ".pre")));
        v.fb = indexOf (p + ".fb") < 0 ? 0.0f : pct (get (p + ".fb"));
        v.mix = pct (get (p + ".mix"));
        if (indexOf (p + ".pan") >= 0) panGains (get (p + ".pan"), v.gl, v.gr);
    }
};

// 183: Stereo Pitch Shifter. Each input channel runs through both shifters.
class StereoPitch : public PitchBase
{
public:
    StereoPitch() : PitchBase (183, "Stereo Pitch Shifter", "Pitch Shifter x 2")
    {
        addShifter ("ps1", "Pitch Shifter 1", 7, true, true, false, 50);
        addShifter ("ps2", "Pitch Shifter 2", -5, true, true, false, 50);
        addLevels();
    }
    void reset() override { for (auto& v : vo) for (auto& c : v.core) c.reset(); }
protected:
    void update() override
    {
        applyShifter (vo[0], "ps1"); applyShifter (vo[1], "ps2");
        direct = pct (get ("direct")); total = pct (get ("total"));
    }
    void render (float* l, float* r, int n, const PlayContext&) override
    {
        for (int s = 0; s < n; ++s)
        {
            float* io[2] = { &l[s], &r[s] };
            for (int ch = 0; ch < 2; ++ch)
            {
                float wet = 0;
                for (auto& v : vo)
                {
                    const float y = v.core[ch].process (clampf (*io[ch] + v.fb * v.last[ch], -1.0f, 1.0f), v.pre);
                    v.last[ch] = y;
                    if (v.on) wet += v.mix * y;
                }
                *io[ch] = (direct * *io[ch] + wet) * total;
            }
        }
    }
private:
    Voice vo[2]; float direct = 1, total = 1;
};

// 184: Quad Pitch Shifter. Four voices from the mono sum, each panned.
class QuadPitch : public PitchBase
{
public:
    QuadPitch() : PitchBase (184, "Quad Pitch Shifter", "Pitch Shifter x 4")
    {
        static const int chrom[4] = { 4, 7, 12, -12 };
        static const int pan[4] = { 15, 85, 35, 65 };
        for (int i = 0; i < 4; ++i)
            addShifter ("ps" + std::to_string (i + 1), "Pitch Shifter " + std::to_string (i + 1), chrom[i], true, i == 3, true, pan[i]); // only PS4 has Feedback
        addLevels();
    }
    void reset() override { for (auto& v : vo) for (auto& c : v.core) c.reset(); }
protected:
    void update() override
    {
        for (int i = 0; i < 4; ++i) applyShifter (vo[i], "ps" + std::to_string (i + 1));
        direct = pct (get ("direct")); total = pct (get ("total"));
    }
    void render (float* l, float* r, int n, const PlayContext&) override
    {
        for (int s = 0; s < n; ++s)
        {
            const float mono = 0.5f * (l[s] + r[s]);
            float ol = 0, orr = 0;
            for (auto& v : vo)
            {
                const float y = v.core[0].process (mono + v.fb * v.last[0], v.pre);
                v.last[0] = y;
                if (! v.on) continue;
                ol += v.mix * v.gl * y; orr += v.mix * v.gr * y;
            }
            l[s] = (direct * l[s] + ol) * total;
            r[s] = (direct * r[s] + orr) * total;
        }
    }
private:
    Voice vo[4]; float direct = 1, total = 1;
};

// 185: 2 Band Pitch Shifter. Low and high bands shifted and panned separately.
class BandPitch : public PitchBase
{
public:
    // Two shifters per band (Lo1, Lo2 on the low band; Hi1, Hi2 on the high band),
    // as in the Owner's Manual address table 25.
    BandPitch() : PitchBase (185, "2 Band Pitch Shifter", "Pitch Shifter x 4")
    {
        addShifter ("lo1", "Low 1", -12, false, false, true, 20);
        addShifter ("lo2", "Low 2", -24, false, false, true, 40);
        addShifter ("hi1", "High 1", 12, false, false, true, 60);
        addShifter ("hi2", "High 2", 7, false, false, true, 80);
        add ({ "xover", "Crossover Freq", "Crossover", 0, 8, 4, fmt::xover });
        addLevels();
    }
    void reset() override { for (auto& v : vo) for (auto& c : v.core) c.reset(); }
protected:
    void update() override
    {
        applyShifter (vo[0], "lo1"); applyShifter (vo[1], "lo2"); applyShifter (vo[2], "hi1"); applyShifter (vo[3], "hi2");
        x.set (tables::crossoverHz (get ("xover")));
        direct = pct (get ("direct")); total = pct (get ("total"));
    }
    void render (float* l, float* r, int n, const PlayContext&) override
    {
        for (int s = 0; s < n; ++s)
        {
            float lo, hi; x.process (0.5f * (l[s] + r[s]), lo, hi);
            float ol = 0, orr = 0;
            for (int i = 0; i < 4; ++i)
            {
                const float y = vo[i].core[0].process (i < 2 ? lo : hi, vo[i].pre);
                if (vo[i].on) { ol += vo[i].mix * vo[i].gl * y; orr += vo[i].mix * vo[i].gr * y; }
            }
            l[s] = (direct * l[s] + ol) * total;
            r[s] = (direct * r[s] + orr) * total;
        }
    }
private:
    Voice vo[4]; Crossover x; float direct = 1, total = 1;
};

std::unique_ptr<Algorithm> makePitchAlgorithm (int n)
{
    switch (n)
    {
        case 183: return std::make_unique<StereoPitch>();
        case 184: return std::make_unique<QuadPitch>();
        case 185: return std::make_unique<BandPitch>();
        default: return nullptr;
    }
}

} // namespace rsp
