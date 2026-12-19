// RSP-550 emulation engine: parameter definitions and the algorithm interface.
//
// Every parameter is stored as the integer the hardware stores (see the
// Owner's Manual SysEx address map), so faders move in the unit's own steps.
#pragma once

#include "Dsp.h"
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace rsp {

using Formatter = std::function<std::string (int)>;

struct ParamDef
{
    std::string id;     // stable key, e.g. "rev.time"
    std::string label;  // name as on the unit's LCD
    std::string group;  // effect block, e.g. "Reverb" (one fader section per group)
    int min = 0, max = 100, def = 0;
    Formatter fmt;
    bool isSwitch = false;               // block On/Off or binary choice
    std::vector<std::string> choices;    // for mode selectors
    bool isChoice() const { return ! choices.empty(); }
};

// Context shared with algorithms that react to tempo or the CONTROL switch.
struct PlayContext
{
    double hostBpm = 0.0;     // > 0 when the host or MIDI clock provides a tempo
    bool controlSwitch = false;
};

class Algorithm
{
public:
    Algorithm (int number, std::string name, std::string blocks)
        : number_ (number), name_ (std::move (name)), blocks_ (std::move (blocks)) {}
    virtual ~Algorithm() = default;

    int number() const { return number_; }
    const std::string& name() const { return name_; }
    const std::string& blocks() const { return blocks_; }
    const std::vector<ParamDef>& params() const { return defs_; }
    std::vector<std::string> groups() const;

    int indexOf (const std::string& id) const;
    int value (int index) const { return values_[static_cast<size_t> (index)]; }
    int get (const std::string& id) const;
    void setValue (int index, int v);
    void setValue (const std::string& id, int v) { const int i = indexOf (id); if (i >= 0) setValue (i, v); }
    void loadDefaults();

    // Apply all stored values to the DSP. Called after any value changes.
    void commit() { dirty_ = false; update(); }

    void process (float* l, float* r, int n, const PlayContext& ctx)
    {
        if (dirty_) commit();
        render (l, r, n, ctx);
    }
    virtual void reset() = 0;

protected:
    virtual void update() = 0;
    virtual void render (float* l, float* r, int n, const PlayContext& ctx) = 0;

    // Builders used by the parameter tables.
    ParamDef& add (ParamDef d);
    void addPct (const std::string& id, const std::string& label, const std::string& group, int def, int min = 0, int max = 100);
    void addMs (const std::string& id, const std::string& label, const std::string& group, int min, int max, int def);
    void addSwitch (const std::string& id, const std::string& label, const std::string& group, int def = 1);
    void addChoice (const std::string& id, const std::string& label, const std::string& group, std::vector<std::string> choices, int def = 0);
    void addEq (const std::string& prefix = "eq", const std::string& group = "Equalizer", bool withSwitch = true);
    void addHfDamp (const std::string& prefix, const std::string& group, int freqDef = 4, int levelDef = 2);
    void addReverbCore (const std::string& prefix, const std::string& group, int preMax, bool withEr, bool withDiffusion, bool withFilters);
    void addLevels (bool direct = true, int directDef = 100, int totalDef = 100);

    void applyEq (Eq3& eq, const std::string& prefix = "eq") const;

    int number_;
    std::string name_, blocks_;
    std::vector<ParamDef> defs_;
    std::vector<int> values_;
    std::map<std::string, int> index_;
    bool dirty_ = true;
};

// Factory: number 161..199. Returns nullptr for other numbers.
std::unique_ptr<Algorithm> createAlgorithm (int number);

// Shared display formatters.
namespace fmt {
std::string pct (int v);
std::string ms (int v);
std::string plain (int v);
std::string signedPct (int v);
std::string eqDb (int v);
std::string eqMid (int v);
std::string hfFreq (int v);
std::string hfLevel (int v);
std::string revTime (int v);
std::string lpf (int v);
std::string hpf (int v);
std::string fbHpf (int v);
std::string xover (int v);
std::string onOff (int v);
} // namespace fmt

} // namespace rsp
