// Engine self-test: every algorithm and every program must run, stay finite
// and bounded, make sound, and survive random parameter settings.
#include "../engine/Engine.h"
#include <cstdio>
#include <random>

using namespace rsp;

static int failures = 0;
static void fail (const std::string& what) { std::printf ("FAIL %s\n", what.c_str()); ++failures; }

static void runSignal (Algorithm& a, std::mt19937& rng, float& peak, float& energy, bool& finite, int seconds = 3)
{
    std::uniform_real_distribution<float> u (-0.5f, 0.5f);
    const int block = 256;
    std::vector<float> l (block), r (block);
    PlayContext ctx;
    for (int b = 0; b < seconds * 48000 / block; ++b)
    {
        for (int i = 0; i < block; ++i)
        {
            const bool on = b * block + i < 24000; // half a second of noise then silence
            const float t = static_cast<float> (b * block + i) / 48000.0f;
            l[static_cast<size_t> (i)] = on ? u (rng) : 0.0f;
            r[static_cast<size_t> (i)] = on ? 0.3f * std::sin (6.2831853f * 220.0f * t) : 0.0f;
        }
        a.process (l.data(), r.data(), block, ctx);
        for (int i = 0; i < block; ++i)
        {
            const float x = l[static_cast<size_t> (i)], y = r[static_cast<size_t> (i)];
            if (! std::isfinite (x) || ! std::isfinite (y)) finite = false;
            peak = std::max (peak, std::max (std::abs (x), std::abs (y)));
            energy += x * x + y * y;
        }
    }
}

int main()
{
    std::mt19937 rng (550);
    for (int n = 161; n <= 199; ++n)
    {
        auto a = createAlgorithm (n);
        if (! a) { fail ("no algorithm " + std::to_string (n)); continue; }
        const std::string tag = std::to_string (n) + " " + a->name();
        if (a->params().size() > 64) fail (tag + ": more than 64 parameters");
        float peak = 0, energy = 0; bool finite = true;
        runSignal (*a, rng, peak, energy, finite);
        if (! finite) fail (tag + ": non-finite output at defaults");
        if (peak > 8.0f) fail (tag + ": peak " + std::to_string (peak) + " at defaults");
        if (energy < 1.0f) fail (tag + ": silent at defaults");
        // Random settings, including extremes such as 120% feedback and 480 s reverb.
        for (int trial = 0; trial < 6; ++trial)
        {
            for (size_t i = 0; i < a->params().size(); ++i)
            {
                const auto& d = a->params()[i];
                std::uniform_int_distribution<int> pick (d.min, d.max);
                a->setValue (static_cast<int> (i), trial == 0 ? d.max : trial == 1 ? d.min : pick (rng));
            }
            float pk = 0, en = 0; bool fin = true;
            runSignal (*a, rng, pk, en, fin, 2);
            if (! fin) fail (tag + ": non-finite output on trial " + std::to_string (trial));
            if (pk > 64.0f) fail (tag + ": runaway peak " + std::to_string (pk) + " on trial " + std::to_string (trial));
        }
        std::printf ("ok  %s  (%zu params, groups:", tag.c_str(), a->params().size());
        for (auto& g : a->groups()) std::printf (" [%s]", g.c_str());
        std::printf (")\n");
    }

    // Whole unit: every program loads and plays through the converters.
    Engine e;
    std::vector<float> l (512), r (512);
    for (int p = 1; p <= Engine::kPrograms; ++p)
    {
        e.selectProgram (p);
        for (int b = 0; b < 20; ++b)
        {
            for (size_t i = 0; i < l.size(); ++i) { l[i] = b < 5 ? 0.25f * std::sin (0.05f * static_cast<float> (i)) : 0.0f; r[i] = l[i]; }
            e.process (l.data(), r.data(), static_cast<int> (l.size()));
            for (size_t i = 0; i < l.size(); ++i)
                if (! std::isfinite (l[i]) || std::abs (l[i]) > 1.0f) { fail ("program " + std::to_string (p) + " out of range"); b = 99; break; }
        }
    }
    // Bypass functions.
    e.selectProgram (161);
    e.setBypass (true);
    e.bypassMode = BypassMode::OutputMute;
    std::fill (l.begin(), l.end(), 0.5f); std::fill (r.begin(), r.end(), 0.5f);
    e.process (l.data(), r.data(), 512);
    if (l[100] != 0.0f) fail ("Output Mute does not mute");
    e.bypassMode = BypassMode::CircuitBypass;
    std::fill (l.begin(), l.end(), 0.5f);
    e.process (l.data(), r.data(), 512);
    if (l[100] != 0.5f) fail ("Circuit Bypass changes the signal");

    std::printf (failures ? "\n%d FAILURES\n" : "\nAll engine tests passed.\n", failures);
    return failures ? 1 : 0;
}
