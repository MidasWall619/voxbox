#!/bin/bash
# Builds RSP-550-<version>-Mac.pkg: VST3 and AU into /Library/Audio/Plug-Ins, the app into /Applications.
# usage: build-pkg.sh <artefacts Release dir> <version> <out.pkg>
set -euo pipefail
R="$1"; VER="$2"; OUT="$3"
W=$(mktemp -d)
mkdir -p "$W/vst3" "$W/au" "$W/app" "$W/pkgs"
ditto "$R/VST3/RSP-550.vst3" "$W/vst3/RSP-550.vst3"
ditto "$R/AU/RSP-550.component" "$W/au/RSP-550.component"
ditto "$R/Standalone/RSP-550.app" "$W/app/RSP-550.app"
for b in "$W/vst3/RSP-550.vst3" "$W/au/RSP-550.component" "$W/app/RSP-550.app"; do codesign --force --deep -s - "$b"; done

component() { # name root install-location
  local bundle; bundle=$(basename "$2"/*)
  # Our own component list: install exactly where we say, even if a copy exists elsewhere on the disk.
  cat > "$W/$1.plist" <<PL
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><array><dict>
  <key>BundleHasStrictIdentifier</key><false/>
  <key>BundleIsRelocatable</key><false/>
  <key>BundleIsVersionChecked</key><false/>
  <key>BundleOverwriteAction</key><string>upgrade</string>
  <key>RootRelativeBundlePath</key><string>$bundle</string>
</dict></array></plist>
PL
  pkgbuild --root "$2" --component-plist "$W/$1.plist" --identifier "com.rsp550project.rsp550.$1" --version "$VER" \
           --install-location "$3" "$W/pkgs/$1.pkg"
}
component vst3 "$W/vst3" "/Library/Audio/Plug-Ins/VST3"
component au "$W/au" "/Library/Audio/Plug-Ins/Components"
component app "$W/app" "/Applications"

cat > "$W/distribution.xml" <<XML
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
  <title>RSP-550 $VER</title>
  <welcome mime-type="text/plain"><![CDATA[This installs the RSP-550 effect:

  - VST3 plug-in   /Library/Audio/Plug-Ins/VST3
  - Audio Unit     /Library/Audio/Plug-Ins/Components
  - Standalone app /Applications

Restart your DAW (or rescan plug-ins) after installing.]]></welcome>
  <options customize="allow" require-scripts="false" hostArchitectures="arm64,x86_64"/>
  <choices-outline>
    <line choice="vst3"/><line choice="au"/><line choice="app"/>
  </choices-outline>
  <choice id="vst3" title="VST3 plug-in"><pkg-ref id="com.rsp550project.rsp550.vst3"/></choice>
  <choice id="au" title="Audio Unit plug-in"><pkg-ref id="com.rsp550project.rsp550.au"/></choice>
  <choice id="app" title="Standalone app"><pkg-ref id="com.rsp550project.rsp550.app"/></choice>
  <pkg-ref id="com.rsp550project.rsp550.vst3" version="$VER">vst3.pkg</pkg-ref>
  <pkg-ref id="com.rsp550project.rsp550.au" version="$VER">au.pkg</pkg-ref>
  <pkg-ref id="com.rsp550project.rsp550.app" version="$VER">app.pkg</pkg-ref>
</installer-gui-script>
XML
productbuild --distribution "$W/distribution.xml" --package-path "$W/pkgs" "$OUT"
pkgutil --payload-files "$OUT" | grep -E "RSP-550\.(vst3|component|app)$"
rm -rf "$W"
