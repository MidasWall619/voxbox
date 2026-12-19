#!/bin/bash
# Builds rsp550_<version>_amd64.deb: VST3 into /usr/lib/vst3, the app into /usr/bin with a menu entry.
# usage: build-deb.sh <artefacts Release dir> <version> <out.deb>
set -euo pipefail
R="$1"; VER="$2"; OUT="$3"
W=$(mktemp -d)
mkdir -p "$W/DEBIAN" "$W/usr/lib/vst3" "$W/usr/bin" "$W/usr/share/applications"
cp -R "$R/VST3/RSP-550.vst3" "$W/usr/lib/vst3/"
install -m 755 "$R/Standalone/RSP-550" "$W/usr/bin/rsp550"
cat > "$W/usr/share/applications/rsp550.desktop" <<D
[Desktop Entry]
Type=Application
Name=RSP-550
Comment=Digital effects processor emulation
Exec=rsp550
Categories=AudioVideo;Audio;
D
cat > "$W/DEBIAN/control" <<C
Package: rsp550
Version: $VER
Architecture: amd64
Maintainer: RSP550 Project <noreply@example.invalid>
Depends: libasound2t64 | libasound2, libfreetype6, libfontconfig1, libx11-6, libxext6, libxrandr2, libxinerama1, libxcursor1
Section: sound
Priority: optional
Description: RSP-550 digital effects processor emulation (VST3 + standalone)
 All 39 algorithms and 199 programs, with a fader panel and SysEx exchange.
C
chmod -R go-w "$W"
dpkg-deb --root-owner-group --build "$W" "$OUT"
dpkg-deb -c "$OUT" | grep -E "vst3/RSP-550.vst3/$|usr/bin/rsp550"
rm -rf "$W"
