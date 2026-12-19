# RSP-550

A plug-in emulation of the Roland RSP-550 digital effects processor (1991): all 39 algorithms,
199 program memories, Control Assign, the three bypass modes and the unit's 16-bit, 48 kHz converters.
Instead of the unit's menu pages, every parameter of the current algorithm is a fader on one panel.

This folder is self-contained. VoxBox (the rest of this repository) is not touched.

## Installing

Download the installer for your system from the
[RSP-550 latest build](https://github.com/MidasWall619/voxbox/releases/tag/rsp550-latest) page and open it.

- Mac: `RSP-550-…-Mac.pkg` puts the VST3 and AU in /Library/Audio/Plug-Ins and the app in /Applications.
  It is not notarized yet, so the first time right-click it and choose Open.
- Windows: `RSP-550-…-Windows-Setup.exe` puts the VST3 in Common Files\VST3 and adds the app to the Start menu.
- Linux: `sudo apt install ./rsp550_…_amd64.deb`.

## Using it

- Top bar: program memory (1-160 user, 161-199 ROM), program name, algorithm, STORE (to 1-160),
  BYPASS and its mode, INPUT level and the L/R meters.
- Middle: one colour-coded section per effect block, in signal order. Faders move in the unit's own
  steps; double-click a fader to return it to its default.
- Bottom: four performance faders, one per Control Assign slot. Pick the MIDI source, the target
  parameter and the range (bottom value above top value reverses it). They are also host-automatable.
- Host automation: "Slot 01-64" follow the current algorithm's parameters in panel order.
- SYSEX menu: load and save `.syx` files, request all 160 programs from a real unit over MIDI out,
  or send the current program to the unit. Dumps the unit sends on its own are picked up from MIDI in.
  Every fader stores the same integer the unit stores, so programs move between the two unchanged.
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
- `tools/`   offline renderer; `gen_sysex_map.py` builds `engine/SysexMap.cpp`
- `docs/sysex-address-map.txt`  the Owner's Manual address tables (pp. 50-66), transcribed

## Known gaps

- Factory program parameter values are not in the manuals; programs start from algorithm defaults
  until a SysEx dump from a real unit is imported (SYSEX > Request all programs, or load a .syx).
- Some curves (LFO rate laws, reverb time scale, HF damping steps) are estimates to be measured
  against the hardware.
- Step curves between documented end points (gate times, crossover steps) are estimates.
- An original-style front panel view is not built yet.
