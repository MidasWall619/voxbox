#!/bin/sh
# Debian/Ubuntu packages: build-essential cmake ninja-build git libwebkit2gtk-4.1-dev libgtk-3-dev libasound2-dev
#   libjack-jackd2-dev libx11-dev libxcomposite-dev libxcursor-dev libxext-dev libxinerama-dev libxrandr-dev libxrender-dev libfreetype-dev libfontconfig1-dev
set -e; cd "$(dirname "$0")"
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target VoxBox_VST3 VoxBox_Standalone
mkdir -p ~/.vst3 && cp -r build/VoxBox_artefacts/Release/VST3/VoxBox.vst3 ~/.vst3/
echo "App: build/VoxBox_artefacts/Release/Standalone/VoxBox   Plug-in: ~/.vst3/VoxBox.vst3"
