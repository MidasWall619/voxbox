#include "Sysex.h"
#include "Algorithm.h"
#include <algorithm>
#include <map>
#include <memory>

namespace rsp::sysex {

namespace {

// Parameter definitions per algorithm, built once.
const Algorithm& proto (int number)
{
    static std::map<int, std::unique_ptr<Algorithm>> cache;
    auto& a = cache[number];
    if (! a) a = createAlgorithm (number);
    return *a;
}

constexpr int kParBase = 0x13;      // Par n lives at 13H + n
constexpr int kExtOnOff = 0x46, kExtBase = 0x47;

// Table 40: Control Assign source codes.
int sourceToCode (const ControlAssign& c)
{
    switch (c.source)
    {
        case CtlSource::ControlSW: return 0;
        case CtlSource::PitchBend: return 1;
        case CtlSource::Aftertouch: return 2;
        case CtlSource::NoteNumber: return 3;
        case CtlSource::Velocity: return 4;
        case CtlSource::CC: return c.cc <= 31 ? 5 + std::clamp (c.cc, 0, 31) : 37 + std::clamp (c.cc, 64, 120) - 64;
        case CtlSource::Off: break;
    }
    return 0;
}

void codeToSource (int code, ControlAssign& c)
{
    if (code <= 4) { static const CtlSource s[5] = { CtlSource::ControlSW, CtlSource::PitchBend, CtlSource::Aftertouch, CtlSource::NoteNumber, CtlSource::Velocity }; c.source = s[std::max (0, code)]; return; }
    c.source = CtlSource::CC;
    c.cc = code <= 36 ? code - 5 : std::min (120, code - 37 + 64);
}

void put14 (Block& b, int at, int v) { v = std::clamp (v, 0, 16383); b[static_cast<size_t> (at)] = static_cast<uint8_t> ((v >> 7) & 0x7F); b[static_cast<size_t> (at + 1)] = static_cast<uint8_t> (v & 0x7F); }
int get14 (const Block& b, int at) { return (b[static_cast<size_t> (at)] & 0x7F) << 7 | (b[static_cast<size_t> (at + 1)] & 0x7F); }

} // namespace

const AlgoMap* mapForNumber (int number)
{
    for (const auto& m : algoMaps()) if (m.number == number) return &m;
    return nullptr;
}

const AlgoMap* mapForCode (int code)
{
    for (const auto& m : algoMaps()) if (m.code == code) return &m;
    return nullptr;
}

Block encodeProgram (const Program& p)
{
    Block b {};
    for (int i = 0; i < 16; ++i)
    {
        const char c = i < static_cast<int> (p.name.size()) ? p.name[static_cast<size_t> (i)] : ' ';
        b[static_cast<size_t> (i)] = static_cast<uint8_t> (static_cast<unsigned char> (c) >= 32 && static_cast<unsigned char> (c) < 127 ? c : ' ');
    }
    const AlgoMap* m = mapForNumber (p.algorithm);
    if (! m) return b;
    const Algorithm& a = proto (p.algorithm);
    auto val = [&] (const char* id) { const int i = a.indexOf (id); return i >= 0 && i < static_cast<int> (p.values.size()) ? p.values[static_cast<size_t> (i)] : 0; };

    b[0x11] = static_cast<uint8_t> (m->code);
    for (const auto& s : m->bits)
        if (val (s.id) != 0) b[static_cast<size_t> (s.byte)] |= static_cast<uint8_t> (1 << s.bit);
    for (const auto& s : m->params)
    {
        const int v = val (s.id) + s.offset, at = kParBase + s.par;
        if (s.pair) { b[static_cast<size_t> (at)] = static_cast<uint8_t> (v & 0x7F); b[static_cast<size_t> (at + 1)] = static_cast<uint8_t> ((v >> 7) & 0x7F); }
        else b[static_cast<size_t> (at)] = static_cast<uint8_t> (std::clamp (v, 0, 127));
    }

    if (p.algorithm == 175) // Tempo Delay: 46H holds the tempo source instead of Control Assign
    {
        b[kExtOnOff] = static_cast<uint8_t> (std::clamp (val ("tmp.source"), 0, 2));
        return b;
    }
    for (int slot = 0; slot < 4; ++slot)
    {
        const auto& c = p.controls[static_cast<size_t> (slot)];
        if (c.source == CtlSource::Off) continue;
        int target = -1, mn = c.min, mx = c.max;
        for (size_t t = 0; t < m->ext.size(); ++t)
        {
            const std::string e = m->ext[t];
            if (e == "@bypass" ? c.target == ControlAssign::kTargetBypass
                               : a.indexOf (e.rfind ("@pitch:", 0) == 0 ? e.substr (7) : e) == c.target && c.target >= 0)
            {
                target = static_cast<int> (t);
                if (e.rfind ("@pitch:", 0) == 0) { mn = (c.min + 24) * 100 + 50; mx = (c.max + 24) * 100 + 50; }
                else if (c.target >= 0)
                {
                    for (const auto& s : m->params) if (a.indexOf (s.id) == c.target) { mn += s.offset; mx += s.offset; }
                    if (a.params()[static_cast<size_t> (c.target)].isSwitch) { mn = c.mode == SwitchMode::OnOff ? 1 : 0; mx = c.mode == SwitchMode::Toggle ? 2 : 1 - mn; }
                }
                else { mn = c.mode == SwitchMode::OnOff ? 1 : 0; mx = c.mode == SwitchMode::Toggle ? 2 : 1 - mn; }
                break;
            }
        }
        if (target < 0) continue; // the unit cannot address this target
        b[kExtOnOff] |= static_cast<uint8_t> (1 << slot);
        const int at = kExtBase + slot * 6;
        b[static_cast<size_t> (at)] = static_cast<uint8_t> (sourceToCode (c));
        b[static_cast<size_t> (at + 1)] = static_cast<uint8_t> (target);
        put14 (b, at + 2, mn);
        put14 (b, at + 4, mx);
    }
    return b;
}

bool decodeProgram (const Block& b, Program& p, std::string* error)
{
    const AlgoMap* m = mapForCode (b[0x11] & 0x7F);
    if (! m) { if (error) *error = "unknown algorithm code " + std::to_string (b[0x11]); return false; }
    const Algorithm& a = proto (m->number);
    Program out;
    out.algorithm = m->number;
    for (int i = 0; i < 16; ++i) out.name.push_back (static_cast<char> (std::clamp<int> (b[static_cast<size_t> (i)] & 0x7F, 32, 126)));
    while (! out.name.empty() && out.name.back() == ' ') out.name.pop_back();
    for (const auto& d : a.params()) out.values.push_back (d.def);
    auto set = [&] (const char* id, int v)
    {
        const int i = a.indexOf (id);
        if (i < 0) return;
        const auto& d = a.params()[static_cast<size_t> (i)];
        out.values[static_cast<size_t> (i)] = std::clamp (v, d.min, d.max);
    };
    for (const auto& s : m->bits) set (s.id, (b[static_cast<size_t> (s.byte)] >> s.bit) & 1);
    for (const auto& s : m->params)
    {
        const int at = kParBase + s.par;
        const int raw = s.pair ? (b[static_cast<size_t> (at)] & 0x7F) | (b[static_cast<size_t> (at + 1)] & 0x7F) << 7 : b[static_cast<size_t> (at)] & 0x7F;
        set (s.id, raw - s.offset);
    }
    if (m->number == 175) set ("tmp.source", b[kExtOnOff]);
    else
        for (int slot = 0; slot < 4; ++slot)
        {
            auto& c = out.controls[static_cast<size_t> (slot)];
            if (! ((b[kExtOnOff] >> slot) & 1)) continue;
            const int at = kExtBase + slot * 6;
            const int t = b[static_cast<size_t> (at + 1)];
            if (t >= static_cast<int> (m->ext.size())) continue;
            codeToSource (b[static_cast<size_t> (at)], c);
            int mn = get14 (b, at + 2), mx = get14 (b, at + 4);
            const std::string e = m->ext[static_cast<size_t> (t)];
            if (e == "@bypass") { c.target = ControlAssign::kTargetBypass; c.mode = mx == 2 ? SwitchMode::Toggle : (mn > mx ? SwitchMode::OnOff : SwitchMode::OffOn); c.min = 0; c.max = 1; continue; }
            const bool pitch = e.rfind ("@pitch:", 0) == 0;
            c.target = a.indexOf (pitch ? e.substr (7) : e);
            if (c.target < 0) { c.source = CtlSource::Off; continue; }
            const auto& d = a.params()[static_cast<size_t> (c.target)];
            if (pitch) { mn = mn / 100 - 24; mx = mx / 100 - 24; }
            else if (d.isSwitch) { c.mode = mx == 2 ? SwitchMode::Toggle : (mn > mx ? SwitchMode::OnOff : SwitchMode::OffOn); mn = d.min; mx = d.max; }
            else for (const auto& s : m->params) if (a.indexOf (s.id) == c.target) { mn -= s.offset; mx -= s.offset; }
            c.min = std::clamp (mn, d.min, d.max);
            c.max = std::clamp (mx, d.min, d.max);
        }
    p = std::move (out);
    return true;
}

uint8_t checksum (const uint8_t* data, size_t n)
{
    int sum = 0;
    for (size_t i = 0; i < n; ++i) sum += data[i];
    return static_cast<uint8_t> ((128 - (sum & 0x7F)) & 0x7F);
}

Bytes makeDT1 (int deviceId, uint32_t address, const uint8_t* data, size_t n)
{
    Bytes m { 0xF0, kRoland, static_cast<uint8_t> (deviceId & 0x1F), kModel, kDT1,
              static_cast<uint8_t> ((address >> 16) & 0x7F), static_cast<uint8_t> ((address >> 8) & 0x7F), static_cast<uint8_t> (address & 0x7F) };
    m.insert (m.end(), data, data + n);
    m.push_back (checksum (m.data() + 5, m.size() - 5));
    m.push_back (0xF7);
    return m;
}

Bytes makeRQ1 (int deviceId, uint32_t address, uint32_t size)
{
    Bytes m { 0xF0, kRoland, static_cast<uint8_t> (deviceId & 0x1F), kModel, kRQ1,
              static_cast<uint8_t> ((address >> 16) & 0x7F), static_cast<uint8_t> ((address >> 8) & 0x7F), static_cast<uint8_t> (address & 0x7F),
              static_cast<uint8_t> ((size >> 16) & 0x7F), static_cast<uint8_t> ((size >> 8) & 0x7F), static_cast<uint8_t> (size & 0x7F) };
    m.push_back (checksum (m.data() + 5, m.size() - 5));
    m.push_back (0xF7);
    return m;
}

uint32_t programAddress (int number)
{
    if (number <= 0) return 0x020000;
    if (number <= 128) return 0x030000u | static_cast<uint32_t> (number - 1) << 8;
    return 0x040000u | static_cast<uint32_t> (number - 129) << 8;
}

Bytes programMessage (int deviceId, int number, const Program& p)
{
    const Block b = encodeProgram (p);
    return makeDT1 (deviceId, programAddress (number), b.data(), b.size());
}

Bytes exportBank (const Engine& e, int deviceId, const Program* editBuffer)
{
    Bytes out;
    for (int n = 1; n <= 160; ++n)
    {
        const Bytes m = programMessage (deviceId, n, e.program (n));
        out.insert (out.end(), m.begin(), m.end());
    }
    if (editBuffer)
    {
        const Bytes m = programMessage (deviceId, 0, *editBuffer);
        out.insert (out.end(), m.begin(), m.end());
    }
    return out;
}

std::vector<Bytes> requestAll (int deviceId)
{
    std::vector<Bytes> r;
    for (int n = 1; n <= 160; ++n) r.push_back (makeRQ1 (deviceId, programAddress (n), kBlockSize));
    return r;
}

std::vector<Receiver::Result> Receiver::feed (const uint8_t* msg, size_t n)
{
    std::vector<Result> done;
    if (n < 11 || msg[0] != 0xF0 || msg[n - 1] != 0xF7 || msg[1] != kRoland || msg[3] != kModel || msg[4] != kDT1) { ++ignored; return done; }
    const uint8_t* body = msg + 5;
    const size_t bodyLen = n - 7; // address + data
    if (checksum (body, bodyLen) != msg[n - 2]) { ++badChecksums; return done; }
    const uint32_t addr = static_cast<uint32_t> (body[0]) << 16 | static_cast<uint32_t> (body[1]) << 8 | body[2];
    std::vector<int> touched;
    for (size_t i = 3; i < bodyLen; ++i)
    {
        // Walk the 7-bit address space (LSB wraps into the middle byte).
        const uint32_t lin = (addr >> 16) * 16384u + ((addr >> 8) & 0x7F) * 128u + (addr & 0x7F) + static_cast<uint32_t> (i - 3);
        const uint32_t hi = lin / 16384u, mid = (lin / 128u) % 128u, lo = lin % 128u;
        int slot = -1;
        if (hi == 2 && mid == 0) slot = 0;
        else if (hi == 3) slot = static_cast<int> (mid) + 1;
        else if (hi == 4 && mid < 32) slot = static_cast<int> (mid) + 129;
        if (slot < 0 || lo >= kBlockSize) continue;
        auto& pb = blocks[static_cast<size_t> (slot)];
        pb.data[lo] = body[i] & 0x7F;
        pb.have[lo] = true;
        if (std::find (touched.begin(), touched.end(), slot) == touched.end()) touched.push_back (slot);
    }
    for (int slot : touched)
    {
        auto& pb = blocks[static_cast<size_t> (slot)];
        if (! std::all_of (pb.have.begin(), pb.have.begin() + 0x60, [] (bool h) { return h; })) continue;
        Result r { slot, {} };
        std::string err;
        if (decodeProgram (pb.data, r.program, &err)) done.push_back (std::move (r));
        else errors.push_back ("program " + std::to_string (slot) + ": " + err);
        pb.have.fill (false);
    }
    return done;
}

std::vector<Receiver::Result> Receiver::feedStream (const uint8_t* data, size_t n)
{
    std::vector<Result> all;
    size_t start = n;
    for (size_t i = 0; i < n; ++i)
    {
        if (data[i] == 0xF0) start = i;
        else if (data[i] == 0xF7 && start < i)
        {
            auto r = feed (data + start, i - start + 1);
            for (auto& x : r) all.push_back (std::move (x));
            start = n;
        }
    }
    return all;
}

} // namespace rsp::sysex
