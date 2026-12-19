#include "Engine.h"
#include "Presets.h"

namespace rsp {

Engine::Engine()
{
    memory.resize (kPrograms);
    // 161..199: ROM presets, one per algorithm at its defaults.
    for (int n = 161; n <= 199; ++n)
    {
        auto a = createAlgorithm (n);
        Program& p = memory[static_cast<size_t> (n - 1)];
        p.name = presets::romName (n);
        p.algorithm = n;
        for (size_t i = 0; i < a->params().size(); ++i) p.values.push_back (a->value (static_cast<int> (i)));
    }
    // 1..160: factory names and algorithms from the Algorithm Guide. Their
    // parameter values are not printed anywhere; until a SysEx dump of the
    // unit is loaded they start from the algorithm's defaults.
    for (int n = 1; n <= 160; ++n)
    {
        Program& p = memory[static_cast<size_t> (n - 1)];
        const auto f = presets::factory (n);
        p = memory[static_cast<size_t> (f.algorithm - 1)];
        p.name = f.name;
        if (f.effectOnly)
        {
            auto a = createAlgorithm (p.algorithm);
            const int d = a->indexOf ("direct");
            if (d >= 0) p.values[static_cast<size_t> (d)] = 0;
        }
    }
    for (int c = 0; c < 2; ++c)
    {
        // Anti-alias and reconstruction filters: 4th-order low-pass near 21 kHz
        // (published response 15 Hz - 21 kHz, +1/-3 dB). Shapes to be measured.
        aaf[c][0].lowPass (21000.0f, 0.54f); aaf[c][1].lowPass (21000.0f, 1.31f);
        recon[c][0].lowPass (21500.0f, 0.54f); recon[c][1].lowPass (21500.0f, 1.31f);
        dcIn[c].setLowPass (10.0f);
    }
    selectProgram (1);
}

void Engine::loadProgramIntoAlgorithm (const Program& p)
{
    if (! algo || algo->number() != p.algorithm) algo = createAlgorithm (p.algorithm);
    for (size_t i = 0; i < p.values.size() && i < algo->params().size(); ++i) algo->setValue (static_cast<int> (i), p.values[i]);
    algo->commit();
}

void Engine::selectProgram (int number)
{
    current = std::clamp (number, 1, kPrograms);
    edit = memory[static_cast<size_t> (current - 1)];
    toggles = {};
    loadProgramIntoAlgorithm (edit); // controller changes are temporary: a program change reverts them
}

void Engine::storeCurrent (int number)
{
    if (number < 1 || number > 160) return; // 161..199 are ROM
    memory[static_cast<size_t> (number - 1)] = edit;
    current = number;
}

void Engine::setAlgorithm (int number)
{
    if (number < 161 || number > 199) return;
    edit = memory[static_cast<size_t> (number - 1)];
    edit.name = memory[static_cast<size_t> (current - 1)].name;
    loadProgramIntoAlgorithm (edit);
}

void Engine::setParam (int index, int value)
{
    if (index < 0 || index >= static_cast<int> (edit.values.size())) return;
    algo->setValue (index, value);
    edit.values[static_cast<size_t> (index)] = algo->value (index);
}

void Engine::applyControl (int slot, float v, int note)
{
    const auto& ca = edit.controls[static_cast<size_t> (slot)];
    if (ca.target == ControlAssign::kTargetBypass)
    {
        bool on = v > 0.5f;
        if (ca.mode == SwitchMode::OnOff) on = ! on;
        if (ca.mode == SwitchMode::Toggle)
        {
            if (v > 0.5f) toggles[static_cast<size_t> (slot)] = ! toggles[static_cast<size_t> (slot)];
            on = toggles[static_cast<size_t> (slot)];
        }
        bypass = on;
        return;
    }
    if (ca.target < 0 || ca.target >= static_cast<int> (algo->params().size())) return;
    const auto& def = algo->params()[static_cast<size_t> (ca.target)];
    int value;
    if (def.isSwitch)
    {
        bool on = v > 0.5f;
        if (ca.mode == SwitchMode::OnOff) on = ! on;
        if (ca.mode == SwitchMode::Toggle)
        {
            if (v > 0.5f) toggles[static_cast<size_t> (slot)] = ! toggles[static_cast<size_t> (slot)];
            on = toggles[static_cast<size_t> (slot)];
        }
        value = on ? ca.max : ca.min;
    }
    else if (ca.source == CtlSource::NoteNumber && def.id.size() > 6 && def.id.compare (def.id.size() - 6, 6, ".chrom") == 0)
        value = std::clamp (note - 60, ca.min < ca.max ? ca.min : ca.max, ca.min < ca.max ? ca.max : ca.min); // shift follows the key from middle C
    else
        value = static_cast<int> (std::lround (static_cast<float> (ca.min) + (static_cast<float> (ca.max - ca.min)) * v)); // min > max reverses
    algo->setValue (ca.target, value); // temporary: edit buffer keeps the stored value
}

void Engine::controlEvent (CtlSource src, int ccNumber, float value01, int noteNumber)
{
    for (int s = 0; s < 4; ++s)
    {
        const auto& ca = edit.controls[static_cast<size_t> (s)];
        if (ca.source != src) continue;
        if (src == CtlSource::CC && ca.cc != ccNumber) continue;
        applyControl (s, clampf (value01, 0.0f, 1.0f), noteNumber);
    }
}

void Engine::controlSwitch (bool pressed)
{
    ctx.controlSwitch = pressed;
    controlEvent (CtlSource::ControlSW, 0, pressed ? 1.0f : 0.0f);
}

void Engine::reset()
{
    algo->reset();
    for (int c = 0; c < 2; ++c) { aaf[c][0].reset(); aaf[c][1].reset(); recon[c][0].reset(); recon[c][1].reset(); dcIn[c].reset(); }
}

void Engine::process (float* l, float* r, int n)
{
    const float inGain = dbToGain (clampf (inputGainDb, -60.0f, 6.0f));
    if (bypass && bypassMode == BypassMode::CircuitBypass)
    {
        meterL = meterR = 0; // knobs and meters are out of circuit
        return;
    }
    // Input stage and A/D.
    float pkL = 0, pkR = 0;
    for (int s = 0; s < n; ++s)
    {
        float a = l[s] * inGain, b = r[s] * inGain;
        if (modelConverters)
        {
            a = quantize16 (aaf[0][1].process (aaf[0][0].process (a - dcIn[0].lp (a))));
            b = quantize16 (aaf[1][1].process (aaf[1][0].process (b - dcIn[1].lp (b))));
        }
        l[s] = a; r[s] = b;
        pkL = std::max (pkL, std::abs (a)); pkR = std::max (pkR, std::abs (b));
    }
    if (bypass && bypassMode == BypassMode::OutputMute)
    {
        std::fill (l, l + n, 0.0f); std::fill (r, r + n, 0.0f);
        meterL = pkL; meterR = pkR;
        return;
    }
    if (! bypass) algo->process (l, r, n, ctx);
    // D/A and output stage.
    float poL = 0, poR = 0;
    for (int s = 0; s < n; ++s)
    {
        float a = l[s], b = r[s];
        if (modelConverters)
        {
            a = recon[0][1].process (recon[0][0].process (quantize16 (a)));
            b = recon[1][1].process (recon[1][0].process (quantize16 (b)));
        }
        else { a = clampf (a, -1.0f, 1.0f); b = clampf (b, -1.0f, 1.0f); }
        l[s] = a; r[s] = b;
        poL = std::max (poL, std::abs (a)); poR = std::max (poR, std::abs (b));
    }
    meterL = meterShowsOutput ? poL : pkL; meterR = meterShowsOutput ? poR : pkR;
}

} // namespace rsp
