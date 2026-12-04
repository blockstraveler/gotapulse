#!/usr/bin/env bash
# Build GotaPulse for this Mac (Apple Silicon by default) and install the
# AU + VST3 into ~/Library/Audio/Plug-Ins. Ad-hoc signs and clears the
# quarantine attribute so Gatekeeper doesn't block the locally built bundles.
set -euo pipefail
ARCH="${ARCH:-arm64}"
cd "$(dirname "$0")/.."
cmake -S . -B build-mac -G Xcode -DCMAKE_OSX_ARCHITECTURES="$ARCH"
cmake --build build-mac --config Release --target GotaPulse_AU GotaPulse_VST3 GotaPulse_Standalone GotaPulseTests -- -quiet
./build-mac/GotaPulseTests_artefacts/Release/GotaPulseTests

OUT=build-mac/GotaPulse_artefacts/Release
COMP="$HOME/Library/Audio/Plug-Ins/Components"
VST3="$HOME/Library/Audio/Plug-Ins/VST3"
mkdir -p "$COMP" "$VST3"
rm -rf "$COMP/GotaPulse.component" "$VST3/GotaPulse.vst3"
cp -R "$OUT/AU/GotaPulse.component" "$COMP/"
cp -R "$OUT/VST3/GotaPulse.vst3" "$VST3/"
cp -R "$OUT/Standalone/GotaPulse.app" "$HOME/Applications/" 2>/dev/null || { mkdir -p "$HOME/Applications"; cp -R "$OUT/Standalone/GotaPulse.app" "$HOME/Applications/"; }

for b in "$COMP/GotaPulse.component" "$VST3/GotaPulse.vst3" "$HOME/Applications/GotaPulse.app"; do
  xattr -dr com.apple.quarantine "$b" 2>/dev/null || true
  codesign --force --deep --sign - "$b"
done

killall -9 AudioComponentRegistrar 2>/dev/null || true
auval -v aumu Gp23 Gtap | tail -5
echo "Installed: $COMP/GotaPulse.component, $VST3/GotaPulse.vst3, ~/Applications/GotaPulse.app"
