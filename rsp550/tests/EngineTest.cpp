// Engine self-test: every algorithm and every program must run, stay finite
// and bounded, make sound, and survive random parameter settings.
#include "../engine/Engine.h"
#include "../engine/Sysex.h"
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


    // ---- SysEx: every algorithm's program block survives encode -> DT1 -> receive -> decode.
    {
        std::uniform_int_distribution<int> any (0, 1 << 20);
        for (int n = 161; n <= 199; ++n)
        {
            const auto* m = sysex::mapForNumber (n);
            if (! m) { fail ("no SysEx map for " + std::to_string (n)); continue; }
            auto a = createAlgorithm (n);
            for (int trial = 0; trial < 20; ++trial)
            {
                Program p; p.algorithm = n; p.name = "Test " + std::to_string (n);
                for (const auto& d : a->params()) p.values.push_back (d.min + any (rng) % (d.max - d.min + 1));
                for (const char* u : m->unmapped) { const int i = a->indexOf (u); if (n != 175) p.values[static_cast<size_t> (i)] = a->params()[static_cast<size_t> (i)].def; }
                // One Control Assign on a mapped, non-switch target.
                if (n != 175 && ! m->ext.empty())
                    for (const char* t : m->ext)
                    {
                        const std::string e = t;
                        if (e[0] == '@') continue;
                        const int ti = a->indexOf (e);
                        const auto& d = a->params()[static_cast<size_t> (ti)];
                        if (d.isSwitch) continue;
                        auto& c = p.controls[0];
                        c.source = CtlSource::CC; c.cc = 74; c.target = ti; c.min = d.max; c.max = d.min; // reversed range
                        break;
                    }
                const auto msg = sysex::programMessage (0x10, 1 + trial, p);
                sysex::Receiver rx;
                // Deliver it split in two packets to exercise reassembly.
                const auto blk = sysex::encodeProgram (p);
                const auto m1 = sysex::makeDT1 (0x10, sysex::programAddress (1 + trial), blk.data(), 40);
                const auto m2 = sysex::makeDT1 (0x10, sysex::programAddress (1 + trial) + 40, blk.data() + 40, blk.size() - 40);
                auto r1 = rx.feed (m1.data(), m1.size());
                auto r2 = rx.feed (m2.data(), m2.size());
                if (! r1.empty() || r2.size() != 1) { fail ("SysEx reassembly " + std::to_string (n)); break; }
                const Program& q = r2[0].program;
                if (q.algorithm != n || q.name != p.name) { fail ("SysEx header " + std::to_string (n)); break; }
                bool same = q.values == p.values;
                const auto& c0 = p.controls[0]; const auto& d0 = q.controls[0];
                if (c0.source != CtlSource::Off && (d0.source != c0.source || d0.cc != c0.cc || d0.target != c0.target || d0.min != c0.min || d0.max != c0.max)) same = false;
                if (! same) { fail ("SysEx round trip " + std::to_string (n)); break; }
                if (msg.size() != 8 + sysex::kBlockSize + 2) { fail ("DT1 size"); break; }
            }
        }
        // Whole bank through a .syx stream.
        Engine e;
        const auto bank = sysex::exportBank (e, 0, &e.editBuffer());
        sysex::Receiver rx;
        const auto got = rx.feedStream (bank.data(), bank.size());
        if (got.size() != 161 || rx.badChecksums) fail ("bank export/import: " + std::to_string (got.size()) + " programs");
        else
            for (const auto& g : got)
                if (g.number >= 1 && e.program (g.number).values != g.program.values) { fail ("bank program " + std::to_string (g.number)); break; }
        std::printf ("SysEx: 39 algorithm maps round-trip, bank of %zu messages OK\n", got.size());
    }

    std::printf (failures ? "\n%d FAILURES\n" : "\nAll engine tests passed.\n", failures);
    return failures ? 1 : 0;
}
