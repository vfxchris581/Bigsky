#!/bin/bash
# Builds an installer package and wraps it in a DMG. Usage: package.sh <artefact dir> <suffix>
# Set SIGN_APP ("Developer ID Application: ...") and SIGN_PKG ("Developer ID Installer: ...") to sign; otherwise the build is ad-hoc signed.
set -euo pipefail
A="$1"; ID="$2"; ROOT="$(cd "$(dirname "$0")/../.." && pwd)"; V=$(sed -nE 's/^project\(Gravewake VERSION ([0-9.]+).*/\1/p' "$ROOT/CMakeLists.txt"); W=$(mktemp -d); mkdir -p "$ROOT/out" "$W/dmg"
sign() { if [ -n "${SIGN_APP:-}" ]; then codesign --force --deep --options runtime --timestamp --entitlements "$ROOT/Installer/mac/entitlements.plist" -s "$SIGN_APP" "$1"; else codesign --force --deep -s - "$1"; fi; codesign --verify --deep --strict "$1"; }
mkdir -p "$W/vst3/Library/Audio/Plug-Ins/VST3" "$W/app/Applications"
ditto "$A/VST3/Gravewake.vst3" "$W/vst3/Library/Audio/Plug-Ins/VST3/Gravewake.vst3"; ditto "$A/Standalone/Gravewake.app" "$W/app/Applications/Gravewake.app"
sign "$W/vst3/Library/Audio/Plug-Ins/VST3/Gravewake.vst3"; sign "$W/app/Applications/Gravewake.app"
for k in vst3 app; do pkgbuild --analyze --root "$W/$k" "$W/$k.plist" >/dev/null; plutil -replace 0.BundleIsRelocatable -bool NO "$W/$k.plist"; pkgbuild --root "$W/$k" --component-plist "$W/$k.plist" --identifier "com.vfxaudio.gravewake.$k" --version "$V" --install-location / "$W/$k.pkg"; done
cat > "$W/dist.xml" <<X
<?xml version="1.0" encoding="utf-8"?><installer-gui-script minSpecVersion="2"><title>Gravewake $V</title><options customize="always" hostArchitectures="arm64,x86_64"/><os-version min="10.13"/>
<choices-outline><line choice="vst3"/><line choice="app"/></choices-outline>
<choice id="vst3" title="VST3 plugin" description="For your DAW"><pkg-ref id="com.vfxaudio.gravewake.vst3"/></choice><choice id="app" title="Standalone application" description="Plays without a DAW"><pkg-ref id="com.vfxaudio.gravewake.app"/></choice>
<pkg-ref id="com.vfxaudio.gravewake.vst3">vst3.pkg</pkg-ref><pkg-ref id="com.vfxaudio.gravewake.app">app.pkg</pkg-ref></installer-gui-script>
X
productbuild --distribution "$W/dist.xml" --package-path "$W" ${SIGN_PKG:+--sign "$SIGN_PKG"} "$W/dmg/Install Gravewake.pkg"
cp "$ROOT/Installer/mac/README.txt" "$W/dmg/Read me first.txt"
for i in 1 2 3; do hdiutil create -volname "Gravewake $V" -srcfolder "$W/dmg" -ov -format UDZO "$ROOT/out/Gravewake-$V-$ID.dmg" && break; sleep 5; done
# prove the installer works
if [ -n "${CI:-}" ]; then M=$(hdiutil attach -nobrowse "$ROOT/out/Gravewake-$V-$ID.dmg" | tail -1 | sed 's/.*\(\/Volumes\/.*\)/\1/'); sudo installer -pkg "$M/Install Gravewake.pkg" -target /; test -d /Library/Audio/Plug-Ins/VST3/Gravewake.vst3; test -d /Applications/Gravewake.app; hdiutil detach "$M"; echo "installer verified"; fi
