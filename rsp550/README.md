# RSP-550

A plug-in emulation of the Roland RSP-550 digital effects processor (1991): all 39 algorithms,
199 program memories, Control Assign, the three bypass modes and the unit's 16-bit, 48 kHz converters.
Instead of the unit's menu pages, every parameter of the current algorithm is a fader on one panel.

This folder is self-contained. VoxBox (the rest of this repository) is not touched.

## Using it

- Top bar: program memory (1-160 user, 161-199 ROM), program name, algorithm, STORE (to 1-160),
  BYPASS and its mode, INPUT level and the L/R meters.
- Middle: one colour-coded section per effect block, in signal order. Faders move in the unit's own
  steps; double-click a fader to return it to its default.
- Bottom: four performance faders, one per Control Assign slot. Pick the MIDI source, the target
  parameter and the range (bottom value above top value reverses it). They are also host-automatable.
- Host automation: "Slot 01-64" follow the current algorithm's parameters in panel order.
- The engine always runs at 48 kHz like the unit; other host rates are resampled around it.

## Building

    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release --target RSP550_VST3 RSP550_Standalone

JUCE 8 is downloaded automatically (or pass -DJUCE_PATH=...). Linux needs the packages listed in
`.github/workflows/rsp550.yml`. `-DRSP_ENGINE_ONLY=ON` builds only the engine, `enginetest` and
`rsprender` (renders a program to a WAV file: `rsprender 1 impulse out.wav 4`).

## Layout

- `engine/`  plain C++20 DSP, no JUCE: algorithms, parameter tables, presets, program memory
- `plugin/`  JUCE processor, fader-panel editor, 48 kHz rate adapter
- `tests/`   engine test (every algorithm and program)
- `tools/`   offline renderer

## Known gaps

- Factory program parameter values are not in the manuals; programs start from algorithm defaults
  until a SysEx dump from a real unit is imported.
- Some curves (LFO rate laws, reverb time scale, HF damping steps) are estimates to be measured
  against the hardware.
- SysEx import/export and an original-style front panel view are not built yet.
