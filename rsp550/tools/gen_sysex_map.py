#!/usr/bin/env python3
"""Generate engine/SysexMap.cpp from docs/sysex-address-map.txt.

The text file is a transcription of the RSP-550 Owner's Manual address tables
(Tables 1-39 and 1A-39A). This script expands its shorthands, matches every
SysEx parameter to an engine parameter id, checks that the integer ranges agree,
and writes the C++ table.

usage: gen_sysex_map.py <address-map.txt> <engine-param-dump.txt> <out.cpp>
The dump is produced by tests/ParamDump.cpp (one "ALG n name" line, then
"  idx id label min..max defN [SW]" lines).
"""
import re
import sys

# ---------------------------------------------------------------- parsing
def parse_map(path):
    algs, cur = {}, None
    for raw in open(path):
        line = raw.rstrip("\n")
        if not line.strip() or line.startswith("#"):
            continue
        if line.startswith("ALG "):
            head, *rest = [x.strip() for x in line.split("|")]
            n = int(head.split()[1])
            cur = algs[n] = {"name": " ".join(head.split()[2:]), "params": [], "ext": None, "bits": {}, "same": None, "code": None, "notes": []}
            for r in rest:
                if r.startswith("code"):
                    cur["code"] = int(r.split()[1])
                elif r.startswith("bits"):
                    word = r.split()[0]
                    for m in re.finditer(r"([a-r])=([^=]+?)(?=\s+[a-r]=|$)", r[len(word):].strip()):
                        cur["bits"][m.group(1)] = m.group(2).strip()
                elif r.startswith("same-as"):
                    cur["same"] = int(r.split()[1])
                elif r.startswith("note"):
                    cur["notes"].append(r)
            continue
        tok = line.split()
        if tok[0] in ("P", "PAIR"):
            mn, mx = int(tok[-2]), int(tok[-1])
            cur["params"].append({"par": int(tok[1]), "pair": tok[0] == "PAIR", "name": " ".join(tok[2:-2]), "min": mn, "max": mx})
        elif tok[0] == "EXT":
            body = line[3:].strip()
            cur["ext"] = [x.strip() for x in body.split("|")] if body else []
        elif tok[0].startswith("="):
            cur["params"].extend(MACROS[tok[0][1:]]())
        elif tok[0] == "TAPS":
            cur["params"].extend(taps8())
        elif tok[0] == "BANDS":
            cur["params"].extend(bands4())
        elif tok[0] == "VOICES":
            cur["params"].extend(voices4())
        elif tok[0] == "NOTE":
            cur["notes"].append(line)
    for n, a in algs.items():
        if a["same"]:
            src = algs[a["same"]]
            override = {p["par"]: p for p in a["params"]}
            a["params"] = [dict(override.get(p["par"], p)) for p in src["params"]]
            a["ext"] = list(src["ext"])
    return algs

def P(par, name, mn, mx, pair=False):
    return {"par": par, "pair": pair, "name": name, "min": mn, "max": mx}

MACROS = {
    "EQ": lambda: [P(4, "EQ:High Level", 0, 48), P(5, "EQ:Mid Frequency", 0, 14), P(6, "EQ:Mid Level", 0, 48), P(7, "EQ:Low Level", 0, 48), P(8, "EQ:Total Level", 0, 48)],
    "GATE": lambda: [P(9, "Gate:Threshold Level", 1, 100), P(10, "Gate:Hold Time", 0, 127), P(11, "Gate:Attack Time", 1, 78), P(12, "Gate:Release Time", 1, 121), P(13, "Gate:Leftover", 0, 100)],
    "MULTI_DR": lambda: [P(29, "Dly:Delay Time", 1, 1600, True), P(31, "Dly:Feedback", 0, 120), P(32, "Dly:HF Damp Frequency", 0, 7), P(33, "Dly:HF Damp Level", 0, 4),
                         P(34, "Dly:Mix Level", 0, 100), P(35, "Dly:Direct Level", 0, 100), P(36, "Rev:Reverb Time", 1, 247, True), P(38, "Rev:Pre Delay", 0, 140, True),
                         P(40, "Rev:Filter LPF", 0, 14), P(41, "Rev:Filter HPF", 0, 15), P(42, "Rev:HF Damp Frequency", 0, 7), P(43, "Rev:HF Damp Level", 0, 4),
                         P(45, "Rev:Reverb Level", 0, 100), P(46, "Rev:Direct Level", 0, 100)],
}

def taps8():
    out = []
    for k in range(1, 9):
        b = 5 * k - 4
        out += [P(b, f"Tap{k}:Delay Time", 1, 2700, True), P(b + 2, f"Tap{k}:Feedback", 0, 120), P(b + 3, f"Tap{k}:Pan", 0, 100), P(b + 4, f"Tap{k}:Mix Level", 0, 100)]
    return out

def bands4():
    out = []
    for k, n in enumerate(["Low", "L-Mid", "H-Mid", "High"]):
        b = 5 + 6 * k
        out += [P(b, f"{n}:LFO Waveform", 0, 1), P(b + 1, f"{n}:Pre Delay", 0, 125), P(b + 2, f"{n}:Rate", 1, 100), P(b + 3, f"{n}:Depth", 0, 100),
                P(b + 4, f"{n}:Pan", 0, 100), P(b + 5, f"{n}:Mix Level", 0, 100)]
    return out

def voices4():
    out = []
    for k, n in enumerate(["Lo1", "Lo2", "Hi1", "Hi2"]):
        b = 5 + 6 * k
        out += [P(b, f"{n}:Chromatic", 0, 48), P(b + 1, f"{n}:Fine", 0, 100), P(b + 2, f"{n}:Pre Delay", 0, 600, True), P(b + 4, f"{n}:Mix Level", 0, 100), P(b + 5, f"{n}:Pan", 0, 100)]
    return out

def parse_dump(path):
    eng, cur = {}, None
    for line in open(path):
        if line.startswith("ALG "):
            cur = eng[int(line.split()[1])] = {}
            continue
        m = re.match(r"\s*(\d+)\s+(\S+)\s+.*?\s(-?\d+)\.\.(-?\d+) def(-?\d+)( SW)?", line)
        if m:
            cur[m.group(2)] = {"idx": int(m.group(1)), "min": int(m.group(3)), "max": int(m.group(4)), "sw": bool(m.group(6))}
    return eng

# ---------------------------------------------------------------- name matching
PREFIX = {
    "Rev": ["rev", "gr"], "EQ": ["eq"], "Gate": ["gate"], "Dly": ["dly", "tmp"], "Mod": ["mod"], "Cho": ["cho"], "FB": ["fb"], "Edge": ["edge"], "Amb": ["amb"],
    "PS": ["ps"], "FL": ["fl"], "Ph": ["ph"], "Pan": ["pan"], "Vib": ["vib"], "Rot": ["rot"], "O.D": ["od"], "Lch": ["enl"], "Rch": ["enr"],
    "Low": ["b1"], "L-Mid": ["b2"], "H-Mid": ["b3"], "High": ["b4"], "Lo1": ["lo1"], "Lo2": ["lo2"], "Hi1": ["hi1"], "Hi2": ["hi2"],
    "Rev1": ["rv1"], "Rev2": ["rv2"], "Dly:EQ": ["eqd"], "Rev:EQ": ["eqr"], "Dly:Mod": ["mod"], "Vib:Pan": ["vib"], "dEQ": ["eqd"], "rEQ": ["eqr"],
}
for k in range(1, 9):
    PREFIX[f"Tap{k}"] = [f"tap{k}"]
for k in range(1, 5):
    PREFIX[f"PS{k}"] = [f"ps{k}"]
PER_ALG_PREFIX = {181: {"High": ["b2"]}}

LABEL = {
    "High Level": ["high"], "Mid Frequency": ["midf"], "Mid Level": ["mid"], "Low Level": ["low"], "Total Level": ["total"],
    "Threshold Level": ["thr"], "Hold Time": ["hold"], "Attack Time": ["att"], "Release Time": ["rel"], "Leftover": ["left"],
    "Reverb Time": ["time"], "Pre Delay": ["pre"], "HF Damp Frequency": ["hff"], "HF Damp Level": ["hfl"], "Diffusion": ["diff"],
    "ER Pre Delay": ["erpre"], "ER Level": ["erlvl", "er"], "Reverb Level": ["level", "mix"], "Direct Level": ["direct"], "Mix Level": ["mix", "level"],
    "Gate Mode": ["mode"], "Gate Time": ["time"], "Density": ["density"], "Thickness": ["thick"], "Accent Delay": ["accdly"], "Accent Level": ["acclvl"],
    "Sensitivity": ["sens"], "LFO Waveform": ["wave"], "Rate": ["rate"], "Depth": ["depth"], "Filter LPF": ["lpf"], "Filter HPF": ["hpf"], "Cross Mix": ["xmix"],
    "Delay Time": ["time"], "Feedback": ["fb", "level"], "Pan": ["pan"], "Pan Rate": ["prate"], "Pan Depth": ["pdepth", "depth"], "Position": ["pos"],
    "FB Filter": ["hpf"], "Cross Feedback": ["xfb"], "LR Polarity": ["pol"], "Tempo": ["tempo"], "Interval": ["interval"], "Separation": ["sep"],
    "Chorus Mode": ["mode"], "Chorus Rate": ["rate"], "Chorus Depth": ["depth"], "Chorus Tone": ["tone"], "Chorus Level": ["level"],
    "Space Mode": ["mode"], "Direct Mix": ["direct"], "Ensemble Mode": ["mode"], "Shift Mode": ["mode"], "Chromatic": ["chrom"], "Fine": ["fine"],
    "Crossover Frequency": ["xover"], "Crossover Freq": ["xover"], "Phasing Mode": ["mode"], "Phasing Rate": ["rate"], "Phasing Depth": ["depth"], "Manual": ["manual"],
    "Resonance": ["res"], "Step Rate": ["step"], "Modulation Phase": ["phase"], "Tremolo Depth": ["trem"], "LFO Rate MAX": ["ratemax"], "Control Range": ["range"],
    "Flange Mode": ["mode"], "Flange Rate": ["rate"], "Flange Depth": ["depth"], "Flange Manual": ["manual"], "Resonance Mode": ["resmode"],
    "Frequency": ["freq"], "Mix Balance": ["bal"], "Speed Select": ["speed"], "Horn Speed Fast": ["hornfast"], "Rotor Speed Fast": ["rotorfast"],
    "Horn Speed Slow": ["hornslow"], "Rotor Speed Slow": ["rotorslow"], "Rise Time Horn": ["risehorn"], "Rise Time Rotor": ["riserotor"],
    "Fall Time Horn": ["fallhorn"], "Fall Time Rotor": ["fallrotor"], "Gain": ["gain"], "Drive": ["drive"], "Level": ["level"],
    "Gate Threshold": ["gate"], "Mic Mix Level": ["mic"], "Hiss Mix Level": ["hiss"], "Rise Time": ["rise"], "Fall Time": ["fall"], "Mode": ["pmode"],
    "Waveform": ["pwave"], "Input Select": ["in"], "Horn Speed*": ["hornfast"], "Rotor Speed*": ["rotorfast"], "Character Hold(0-2)": ["hold"],
    "Fast/Slow": ["speed"],
}
VOC = ["200Hz", "320Hz", "500Hz", "800Hz", "1kHz", "1.8kHz", "2.7kHz", "4.4kHz"]
# Unprefixed names: which engine prefixes to try (in order) for each algorithm.
BARE = {174: ["dly"], 176: ["dly"], 177: ["cho"], 178: ["spc"], 182: ["ens"], 186: ["ph"], 187: ["ph"], 188: ["fl"], 192: ["voc"]}

def candidates(alg, name):
    if name in ("Total Level",):
        return ["total"]
    if name in ("Direct Level",):
        return ["direct"]
    if name.startswith("Voice Character "):
        return ["voc.b%d" % (VOC.index(name.split()[-1]) + 1)]
    if ":" in name:
        pre, label = name.rsplit(":", 1)
    else:
        pre, label = None, name
    if pre == "Vib:Pan":
        return ["vib.p" + {"Mode": "mode", "Waveform": "wave", "Depth": "depth"}[label]]
    pres = PER_ALG_PREFIX.get(alg, {}).get(pre) or PREFIX.get(pre) if pre else BARE.get(alg, [])
    if pre and pres is None:
        raise SystemExit(f"{alg}: unknown prefix {pre!r} in {name!r}")
    labels = LABEL.get(label)
    if labels is None:
        raise SystemExit(f"{alg}: unknown label {label!r} in {name!r}")
    out = [f"{p}.{l}" for p in (pres or []) for l in labels]
    if label in ("Direct Level", "Total Level"):
        out.append("direct" if label == "Direct Level" else "total")
    if not pre:
        out += labels
    return out

def match(alg, name, eng, used):
    for c in candidates(alg, name):
        if c in eng and c not in used:
            return c
    return None

# Block bit names to engine switch ids.
BITS = {"EQ": "eq.on", "Gate": "gate.on", "Feedback": "fb.on", "Modulation": "mod.on", "Edge": "edge.on", "Ambience": None,
        "Reverb": "rev.on", "Delay": "dly.on", "Chorus": "cho.on", "Pitch": "ps.on", "Flanger": "fl.on", "Pan": "pan.on", "Phaser": "ph.on",
        "Vibrato": "vib.on", "Over Drive": "od.on", "Rch": "enr.on", "Lch": "enl.on", "Reverb EQ": "eqr.on", "Delay EQ": "eqd.on",
        "Delay Modulation": "mod.on", "Reverb 1": "rv1.on", "Reverb 2": "rv2.on",
        "Low": "b1.on", "L-Mid": "b2.on", "H-Mid": "b3.on", "High": "b4.on", "Lo1": "lo1.on", "Lo2": "lo2.on", "Hi1": "hi1.on", "Hi2": "hi2.on"}
for k in range(1, 9):
    BITS[f"Tap{k}"] = f"tap{k}.on"
for k in range(1, 5):
    BITS[f"Shift{k}"] = f"ps{k}.on"
BIT_POS = {"e": (0x12, 6), "j": (0x12, 1), "k": (0x12, 0), "l": (0x13, 6), "m": (0x13, 5), "n": (0x13, 4), "o": (0x13, 3), "p": (0x13, 2), "q": (0x13, 1), "r": (0x13, 0)}
PER_ALG_BITS = {181: {"High": "b2.on"}, 185: {"Hi2": "hi2.on"}}

OFFSET = {"chrom": 24, "fine": 50}  # engine value + offset = SysEx value

def ext_target(alg, name, eng, bitmap):
    if name == "Bypass":
        return "@bypass"
    if name.endswith(":on/off"):
        pre = name[:-7]
        alias = {"Mod": "mod.on", "Cho": "cho.on", "Dly": "dly.on", "Rev": "rev.on", "FB": "fb.on", "EQ": "eq.on", "Gate": "gate.on", "PS": "ps.on",
                 "FL": "fl.on", "Ph": "ph.on", "Pan": "pan.on", "Vib": "vib.on", "dEQ": "eqd.on", "rEQ": "eqr.on", "Rev1": "rv1.on", "Rev2": "rv2.on",
                 "Lch": "enl.on", "Rch": "enr.on"}
        sid = alias.get(pre) or (PREFIX.get(pre, [None])[0] + ".on" if pre in PREFIX else None)
        if pre in PER_ALG_PREFIX.get(alg, {}):
            sid = PER_ALG_PREFIX[alg][pre][0] + ".on"
        if alg == 198 and pre == "Mod":
            sid = "mod.on"
        if sid not in eng:
            raise SystemExit(f"{alg}: ext switch {name} -> {sid} not in engine")
        return sid
    if name.endswith("Fine*"):
        sid = PREFIX[name.split(":")[0]][0] + ".chrom"
        return "@pitch:" + sid
    if name == "FB:Level":
        return "fb.level"
    if name == "Rot:Fast/Slow":
        return "rot.speed"
    if alg == 198 and name.startswith("Mod:"):
        name = "Dly:Mod:" + name[4:]
    c = match(alg, name, eng, set())
    if c is None:
        raise SystemExit(f"{alg}: ext target {name!r} has no engine param ({candidates(alg, name)})")
    return c

# ---------------------------------------------------------------- main
def main():
    algs = parse_map(sys.argv[1])
    eng = parse_dump(sys.argv[2])
    out = ["// Generated by tools/gen_sysex_map.py from docs/sysex-address-map.txt. Do not edit.",
           "#include \"Sysex.h\"", "", "namespace rsp::sysex {", "", "const std::vector<AlgoMap>& algoMaps()", "{",
           "    static const std::vector<AlgoMap> maps = {"]
    problems = []
    for n in range(161, 200):
        a, e = algs[n], eng[n]
        used, rows = set(), []
        for p in a["params"]:
            eid = match(n, p["name"], e, used)
            if eid is None:
                problems.append(f"{n}: no engine param for SysEx Par {p['par']} {p['name']} (tried {candidates(n, p['name'])})")
                continue
            used.add(eid)
            suffix = eid.split(".")[-1]
            off = OFFSET.get(suffix, 0)
            if (e[eid]["min"] + off, e[eid]["max"] + off) != (p["min"], p["max"]):
                problems.append(f"{n}: range mismatch {eid} engine {e[eid]['min']}..{e[eid]['max']} (+{off}) vs SysEx {p['min']}..{p['max']} ({p['name']})")
            rows.append((p["par"], eid, p["pair"], off))
        bits = []
        for letter, bname in a["bits"].items():
            sid = PER_ALG_BITS.get(n, {}).get(bname, BITS.get(bname, "?"))
            if sid is None:
                continue
            if sid not in e:
                problems.append(f"{n}: block bit {letter}={bname} -> {sid} not in engine")
                continue
            used.add(sid)
            byte, bit = BIT_POS[letter]
            bits.append((byte, bit, sid))
        ext = [ext_target(n, x, e, bits) for x in (a["ext"] or [])]
        unmapped = [k for k in e if k not in used]
        out.append(f"        {{ {n}, {a['code']}, {{")
        out += [f"            {{ {par}, \"{eid}\", {'true' if pair else 'false'}, {off} }}," for par, eid, pair, off in rows]
        out.append("          }, {")
        out += [f"            {{ 0x{byte:02X}, {bit}, \"{sid}\" }}," for byte, bit, sid in bits]
        out.append("          }, {")
        out += [f"            \"{t}\"," for t in ext]
        out.append("          }, {")
        out += [f"            \"{u}\"," for u in unmapped]
        out.append("          } },")
    out += ["    };", "    return maps;", "}", "", "} // namespace rsp::sysex", ""]
    if problems:
        print("\n".join(problems))
        sys.exit(1)
    open(sys.argv[3], "w").write("\n".join(out))
    print("wrote", sys.argv[3])

if __name__ == "__main__":
    main()
