// 192: Vocoder. Instrument (carrier) on INPUT L, microphone (modulator) on
// INPUT R, eight band-pass filters at the Voice Character frequencies.
#include "Algorithms.h"

namespace rsp {

class Vocoder : public Algorithm
{
public:
    static constexpr int kBands = 8;
    Vocoder() : Algorithm (192, "Vocoder", "Vocoder")
    {
        const std::string g = "Vocoder";
        addPct ("voc.gate", "Gate Threshold", g, 10);
        addPct ("voc.mic", "Mic Mix Level", g, 0);
        addPct ("voc.hiss", "Hiss Mix Level", g, 20);
        static const char* names[kBands] = { "200Hz", "320Hz", "600Hz", "800Hz", "1.2kHz", "1.8kHz", "2.7kHz", "4.4kHz" };
        for (int b = 0; b < kBands; ++b) addPct ("voc.b" + std::to_string (b + 1), std::string ("Character ") + names[b], "Voice Character", 80);
        addSwitch ("voc.hold", "Character Hold", g, 0);
        addLevels (false);
    }
    void reset() override { for (int b = 0; b < kBands; ++b) { ana[b].reset(); syn[b].reset(); } }
protected:
    void update() override
    {
        static const float hz[kBands] = { 200, 320, 600, 800, 1200, 1800, 2700, 4400 };
        for (int b = 0; b < kBands; ++b)
        {
            ana[b].bandPass (hz[b], 5.0f); syn[b].bandPass (hz[b], 5.0f);
            env[b].set (0.004f, 0.04f);
            bandLvl[b] = pct (get ("voc.b" + std::to_string (b + 1)));
        }
        gateThr = dbToGain (-70.0f + 0.6f * static_cast<float> (get ("voc.gate")));
        micMix = pct (get ("voc.mic")); hissMix = pct (get ("voc.hiss"));
        hiss.highPass (5000.0f);
        gateEnv.set (0.002f, 0.08f);
        hold = get ("voc.hold") != 0;
        total = pct (get ("total"));
    }
    void render (float* l, float* r, int n, const PlayContext& ctx) override
    {
        const bool frozen = hold != ctx.controlSwitch;
        for (int s = 0; s < n; ++s)
        {
            const float carrier = l[s], mic = r[s];
            const float gate = gateEnv.process (mic) >= gateThr ? 1.0f : 0.0f;
            gateSm = gate + 0.999f * (gateSm - gate);
            const float m = mic * gateSm;
            float out = 0;
            for (int b = 0; b < kBands; ++b)
            {
                const float a = ana[b].process (m);
                const float e = frozen ? held[b] : env[b].process (a);
                if (! frozen) held[b] = e;
                out += syn[b].process (carrier) * e * bandLvl[b] * 6.0f;
            }
            out += hiss.process (m) * hissMix + m * micMix;
            l[s] = r[s] = out * total;
        }
    }
private:
    Biquad ana[kBands], syn[kBands], hiss; EnvFollower env[kBands], gateEnv;
    float bandLvl[kBands] = {}, held[kBands] = {}, gateThr = 0.001f, gateSm = 0, micMix = 0, hissMix = 0, total = 1;
    bool hold = false;
};

std::unique_ptr<Algorithm> makeVocoderAlgorithm (int n) { return n == 192 ? std::make_unique<Vocoder>() : nullptr; }

} // namespace rsp
