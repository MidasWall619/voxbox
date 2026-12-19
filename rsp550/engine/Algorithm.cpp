#include "Algorithm.h"
#include <cstdio>

namespace rsp {

namespace fmt {
static std::string printf1 (const char* f, double v) { char b[32]; std::snprintf (b, sizeof b, f, v); return b; }
std::string pct (int v) { return std::to_string (v) + "%"; }
std::string ms (int v) { return std::to_string (v) + "ms"; }
std::string plain (int v) { return std::to_string (v); }
std::string signedPct (int v) { return (v > 0 ? "+" : "") + std::to_string (v) + "%"; }
std::string eqDb (int v) { const double db = (v - 24) * 0.5; return printf1 (db > 0 ? "+%.1fdB" : "%.1fdB", db); }
std::string eqMid (int v) { const float f = tables::eqMidHz (v); return f >= 1000 ? printf1 ("%.2gkHz", f / 1000.0) : printf1 ("%.0fHz", f); }
std::string hfFreq (int v) { return printf1 ("%.1fkHz", tables::hfDampHz (v) / 1000.0); }
std::string hfLevel (int v) { const float d = tables::hfDampDb (v); return d >= 0 ? "Thru" : printf1 ("%.0fdB", d); }
std::string revTime (int v) { return printf1 ("%.1fs", tables::reverbTimeS (v)); }
std::string lpf (int v) { const float f = tables::lpfHz (v); return f <= 0 ? "Thru" : printf1 ("%.2fkHz", f / 1000.0); }
std::string hpf (int v) { const float f = tables::hpfHz (v); return f <= 0 ? "Thru" : printf1 ("%.0fHz", f); }
std::string fbHpf (int v) { const float f = tables::fbHpfHz (v); return f <= 0 ? "Thru" : printf1 ("%.0fHz", f); }
std::string xover (int v) { const float f = tables::crossoverHz (v); return f >= 1000 ? printf1 ("%.2gkHz", f / 1000.0) : printf1 ("%.0fHz", f); }
std::string onOff (int v) { return v ? "On" : "Off"; }
} // namespace fmt

std::vector<std::string> Algorithm::groups() const
{
    std::vector<std::string> g;
    for (auto& d : defs_)
        if (std::find (g.begin(), g.end(), d.group) == g.end()) g.push_back (d.group);
    return g;
}

int Algorithm::indexOf (const std::string& id) const
{
    auto it = index_.find (id);
    return it == index_.end() ? -1 : it->second;
}

int Algorithm::get (const std::string& id) const
{
    const int i = indexOf (id);
    return i < 0 ? 0 : values_[static_cast<size_t> (i)];
}

void Algorithm::setValue (int index, int v)
{
    if (index < 0 || index >= static_cast<int> (defs_.size())) return;
    const auto& d = defs_[static_cast<size_t> (index)];
    v = std::clamp (v, d.min, d.max);
    if (values_[static_cast<size_t> (index)] != v) { values_[static_cast<size_t> (index)] = v; dirty_ = true; }
}

void Algorithm::loadDefaults()
{
    for (size_t i = 0; i < defs_.size(); ++i) values_[i] = defs_[i].def;
    dirty_ = true;
}

ParamDef& Algorithm::add (ParamDef d)
{
    if (! d.fmt) d.fmt = fmt::plain;
    index_[d.id] = static_cast<int> (defs_.size());
    values_.push_back (d.def);
    defs_.push_back (std::move (d));
    return defs_.back();
}

void Algorithm::addPct (const std::string& id, const std::string& label, const std::string& group, int def, int min, int max)
{
    add ({ id, label, group, min, max, def, fmt::pct });
}

void Algorithm::addMs (const std::string& id, const std::string& label, const std::string& group, int min, int max, int def)
{
    add ({ id, label, group, min, max, def, fmt::ms });
}

void Algorithm::addSwitch (const std::string& id, const std::string& label, const std::string& group, int def)
{
    ParamDef d { id, label, group, 0, 1, def, fmt::onOff };
    d.isSwitch = true;
    add (std::move (d));
}

void Algorithm::addChoice (const std::string& id, const std::string& label, const std::string& group, std::vector<std::string> choices, int def)
{
    ParamDef d { id, label, group, 0, static_cast<int> (choices.size()) - 1, def, nullptr };
    auto copy = choices;
    d.fmt = [copy] (int v) { return copy[static_cast<size_t> (std::clamp (v, 0, static_cast<int> (copy.size()) - 1))]; };
    d.choices = std::move (choices);
    add (std::move (d));
}

void Algorithm::addEq (const std::string& p, const std::string& g, bool withSwitch)
{
    if (withSwitch) addSwitch (p + ".on", "Equalizer", g, 1);
    add ({ p + ".high", "High Level", g, 0, 48, 24, fmt::eqDb });
    add ({ p + ".midf", "Middle Freq", g, 0, 14, 6, fmt::eqMid });
    add ({ p + ".mid", "Middle Level", g, 0, 48, 24, fmt::eqDb });
    add ({ p + ".low", "Low Level", g, 0, 48, 24, fmt::eqDb });
    add ({ p + ".total", "EQ Total Level", g, 0, 48, 24, fmt::eqDb });
}

void Algorithm::addHfDamp (const std::string& p, const std::string& g, int freqDef, int levelDef)
{
    add ({ p + ".hff", "HF Damp Freq", g, 0, 7, freqDef, fmt::hfFreq });
    add ({ p + ".hfl", "HF Damp Level", g, 0, 4, levelDef, fmt::hfLevel });
}

void Algorithm::addReverbCore (const std::string& p, const std::string& g, int preMax, bool withEr, bool withDiffusion, bool withFilters)
{
    add ({ p + ".time", "Reverb Time", g, 1, 247, 25, fmt::revTime });
    addMs (p + ".pre", "Pre Delay", g, 0, preMax, 20);
    if (withFilters)
    {
        add ({ p + ".lpf", "Filter LPF", g, 0, 14, 14, fmt::lpf });
        add ({ p + ".hpf", "Filter HPF", g, 0, 15, 0, fmt::hpf });
    }
    addHfDamp (p, g);
    if (withDiffusion)
        add ({ p + ".diff", "Diffusion", g, 1, 12, 10, [] (int v) { return std::to_string (v * 10) + "%"; } });
    if (withEr)
    {
        addMs (p + ".erpre", "ER Pre Delay", g, 0, 450, 10);
        addPct (p + ".erlvl", "ER Level", g, 60);
    }
}

void Algorithm::addLevels (bool direct, int directDef, int totalDef)
{
    if (direct) addPct ("direct", "Direct Level", "Master", directDef);
    addPct ("total", "Total Level", "Master", totalDef);
}

void Algorithm::applyEq (Eq3& eq, const std::string& p) const
{
    eq.on = indexOf (p + ".on") < 0 || get (p + ".on") != 0;
    eq.set (get (p + ".high"), get (p + ".midf"), get (p + ".mid"), get (p + ".low"), get (p + ".total"));
}

} // namespace rsp
