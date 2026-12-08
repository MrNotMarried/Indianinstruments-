#!/bin/bash
# Installs both plug-in formats for the current user.
set -eu
cd "$(dirname "$0")"

base="$HOME/Library/Audio/Plug-Ins"
formats=(OpenSvar.component OpenSvar.vst3)
destinations=("$base/Components" "$base/VST3")
stages=("" "")
finished=false

check_bundle() {
    local bundle="$1"
    if [[ ! -s "$bundle/Contents/Info.plist" || ! -s "$bundle/Contents/MacOS/OpenSvar" || ! -x "$bundle/Contents/MacOS/OpenSvar" ]]; then
        echo "Incomplete plug-in bundle: $bundle. Extract the complete OpenSvar download and try again." >&2
        return 1
    fi
    if [[ "$(uname -s)" == Darwin ]]; then
        /usr/bin/plutil -lint "$bundle/Contents/Info.plist" >/dev/null
        /usr/bin/lipo -info "$bundle/Contents/MacOS/OpenSvar" >/dev/null
    fi
}

# Check both downloaded bundles before modifying an existing installation.
for format in "${formats[@]}"; do check_bundle "$format"; done
mkdir -p "${destinations[@]}"

# Serialize replacements. A fixed lock also preserves recovery instructions if
# the Mac powers down in the middle of a rename.
lock="$base/.OpenSvar-install-lock"
if ! mkdir "$lock" 2>/dev/null; then
    echo "Another OpenSvar update is in progress, or a previous update was interrupted." >&2
    echo "If no installer is running, inspect $lock/recovery.txt before retrying." >&2
    exit 1
fi
cleanup() {
    local status=$? keep_lock=false i stage target
    trap - EXIT HUP INT TERM
    set +e
    for i in 0 1; do
        stage="${stages[$i]}"
        [[ -n "$stage" && -d "$stage" ]] || continue
        target="${destinations[$i]}/${formats[$i]}"
        if ! $finished; then
            if [[ -e "$stage/previous" || -L "$stage/previous" ]]; then
                # If a replacement made it in, move it back into staging before restoring.
                if [[ -e "$target" || -L "$target" ]]; then
                    mv "$target" "$stage/failed" || { keep_lock=true; continue; }
                fi
                mv "$stage/previous" "$target" || { keep_lock=true; continue; }
            elif [[ -e "$stage/fresh" && ! -e "$stage/new" ]]; then
                # Fresh install followed by failure of the other format.
                mv "$target" "$stage/failed" || { keep_lock=true; continue; }
            fi
        fi
        rm -rf "$stage"
    done
    if $keep_lock; then
        echo "Recovery files are listed in $lock/recovery.txt" >&2
    else
        rm -f "$lock/recovery.txt"
        rmdir "$lock"
    fi
    exit "$status"
}
trap cleanup EXIT
trap 'exit 1' HUP INT TERM

for i in 0 1; do
    stage=$(mktemp -d "${destinations[$i]}/.OpenSvar-stage.XXXXXX")
    stages[$i]="$stage"
    target="${destinations[$i]}/${formats[$i]}"
    echo "If an interrupted installation left $stage/previous, that is the earlier bundle for $target." >> "$lock/recovery.txt"
    cp -pR "${formats[$i]}" "$stage/new"
    check_bundle "$stage/new"
done

for i in 0 1; do
    stage="${stages[$i]}"
    target="${destinations[$i]}/${formats[$i]}"
    if [[ -e "$target" || -L "$target" ]]; then
        mv "$target" "$stage/previous"
    else
        touch "$stage/fresh"
    fi
    mv "$stage/new" "$target"
done
finished=true

au="${destinations[0]}/${formats[0]}"
vst3="${destinations[1]}/${formats[1]}"
xattr -dr com.apple.quarantine "$au" "$vst3" 2>/dev/null || true
killall -9 AudioComponentRegistrar 2>/dev/null || true

echo
echo "OpenSvar installed:"
echo "  $au"
echo "  $vst3"
echo
echo "In Logic Pro, create a Software Instrument track and choose"
echo "  Instrument slot > AU Instruments > OpenSvar > OpenSvar"
