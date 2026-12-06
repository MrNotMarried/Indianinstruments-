#!/bin/bash
# Installs OpenSvar for the current user.
# Logic Pro uses the Audio Unit (OpenSvar.component); other DAWs can use the VST3.
set -e
cd "$(dirname "$0")"

AU_DIR="$HOME/Library/Audio/Plug-Ins/Components"
VST3_DIR="$HOME/Library/Audio/Plug-Ins/VST3"
mkdir -p "$AU_DIR" "$VST3_DIR"

rm -rf "$AU_DIR/OpenSvar.component" "$VST3_DIR/OpenSvar.vst3"
cp -R OpenSvar.component "$AU_DIR/"
cp -R OpenSvar.vst3 "$VST3_DIR/"

# The download is not notarised by Apple, so remove the quarantine flag
xattr -dr com.apple.quarantine "$AU_DIR/OpenSvar.component" "$VST3_DIR/OpenSvar.vst3" 2>/dev/null || true

# Make macOS rescan Audio Units
killall -9 AudioComponentRegistrar 2>/dev/null || true

echo
echo "OpenSvar installed:"
echo "  $AU_DIR/OpenSvar.component"
echo "  $VST3_DIR/OpenSvar.vst3"
echo
echo "In Logic Pro: create a Software Instrument track, then choose"
echo "  Instrument slot > AU Instruments > OpenSvar > OpenSvar"
