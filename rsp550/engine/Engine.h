// RSP-550 emulation engine: the whole unit at 48 kHz.
//   input stage -> 16-bit A/D -> algorithm -> 16-bit D/A -> output stage,
// with the three bypass functions, the 199-program memory and Control Assign.
#pragma once

#include "Algorithm.h"
#include <array>

namespace rsp {

// Control Assign sources, as on the unit.
enum class CtlSource : int { Off = 0, ControlSW, PitchBend, Aftertouch, NoteNumber, Velocity, CC };
enum class SwitchMode : int { OffOn = 0, OnOff, Toggle }; // OFF<->ON, ON<->OFF, ON/OFF Toggle

struct ControlAssign
{
    CtlSource source = CtlSource::Off;
    int cc = 1;            // 0..31 or 64..120 when source == CC
    int target = -1;       // parameter index in the program's algorithm, or kTargetBypass
    static constexpr int kTargetBypass = -2;
    int min = 0, max = 0;
    SwitchMode mode = SwitchMode::OffOn;
};

struct Program
{
    std::string name;      // up to 16 characters
    int algorithm = 161;   // 161..199
    std::vector<int> values;
    std::array<ControlAssign, 4> controls {};
};

enum class BypassMode : int { CircuitBypass = 0, DspThrough, OutputMute };

class Engine
{
public:
    static constexpr int kPrograms = 199;
    Engine();

    // ---- Programs ----
    Program& program (int number) { return memory[static_cast<size_t> (std::clamp (number, 1, kPrograms) - 1)]; }
    const Program& program (int number) const { return memory[static_cast<size_t> (std::clamp (number, 1, kPrograms) - 1)]; }
    // Replace the edit buffer (e.g. a program received over SysEx) and hear it.
    void loadEditBuffer (const Program& p) { edit = p; toggles = {}; loadProgramIntoAlgorithm (edit); }
    int currentProgram() const { return current; }
    void selectProgram (int number);
    void storeCurrent (int number);                 // write the edit buffer to 1..160
    Algorithm& algorithm() { return *algo; }
    Program& editBuffer() { return edit; }
    void setAlgorithm (int number);                 // change the edit buffer's algorithm (defaults)
    void setParam (int index, int value);           // edit buffer
    bool memoryProtect = true;

    // ---- Performance ----
    void setBypass (bool on) { bypass = on; }
    bool bypassed() const { return bypass; }
    BypassMode bypassMode = BypassMode::CircuitBypass;
    void controlEvent (CtlSource src, int ccNumber, float value01, int noteNumber = 60);
    void controlSwitch (bool pressed);
    // A performance fader driving Control Assign slot 0..3 directly.
    void performControl (int slot, float value01) { if (slot >= 0 && slot < 4) applyControl (slot, clampf (value01, 0.0f, 1.0f), 60); }
    void setHostTempo (double bpm) { ctx.hostBpm = bpm; }

    // ---- Hardware character ----
    float inputGainDb = 0.0f;   // INPUT LEVEL knob, up to +6 dB
    bool modelConverters = true;

    // Process stereo audio at 48 kHz in place.
    void process (float* l, float* r, int n);
    void reset();

    // Meters (peak, linear), input or output per Meter Select.
    float meterL = 0, meterR = 0;
    bool meterShowsOutput = false;

private:
    void loadProgramIntoAlgorithm (const Program& p);
    void applyControl (int slot, float value01, int note);

    std::vector<Program> memory;
    Program edit;
    std::unique_ptr<Algorithm> algo;
    int current = 161;
    bool bypass = false;
    PlayContext ctx;
    bool controlLatched = false;
    std::array<bool, 4> toggles {};
    Biquad aaf[2][2], recon[2][2]; OnePole dcIn[2];
    std::vector<float> dryL, dryR;
};

// Quantize to 16 bits (no dither: the unit's dither, if any, is unknown).
inline float quantize16 (float x)
{
    x = clampf (x, -1.0f, 32767.0f / 32768.0f);
    return std::round (x * 32768.0f) / 32768.0f;
}

} // namespace rsp
