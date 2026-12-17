#!/bin/bash
# Double-click to build VoxBox and install the plug-ins and the app for this user.
set -e
cd "$(dirname "$0")"
if ! xcode-select -p >/dev/null 2>&1; then echo "Installing Apple's command line tools. Run this again when that finishes."; xcode-select --install; exit 1; fi
if ! command -v cmake >/dev/null; then echo "CMake is missing. Install it with: brew install cmake   (or from cmake.org)"; exit 1; fi
cmake -B build -DCMAKE_BUILD_TYPE=Release -DVOXBOX_INSTALL=ON
cmake --build build --config Release --target VoxBox_VST3 VoxBox_AU VoxBox_Standalone -j "$(sysctl -n hw.ncpu)"
mkdir -p "$HOME/Applications"
ditto build/VoxBox_artefacts/Release/Standalone/VoxBox.app "$HOME/Applications/VoxBox.app"
echo; echo "Done. VoxBox.app is in the Applications folder inside your home folder."
echo "In Ableton Live: Settings > Plug-Ins, turn on VST3 and Audio Units, then Rescan."
