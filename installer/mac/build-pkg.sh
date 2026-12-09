#!/bin/bash
# OCR Pedalboard - macOS installers (universal): the BUNDLE .pkg (Customize = pick plug-ins) and one .pkg per plug-in.
# Every installer ends with the license step (enter key or Skip) - see installer/mac/scripts/postinstall.
#
# Usage: installer/mac/build-pkg.sh <folder with the .vst3 bundles + OCRActivate> <output dir> <plugins.txt> [bundle|singles|both] [only,these]
#   plugins.txt is written by CMake: <build>/installer/plugins.txt  (folder|name|version|description|category)
#   bundle  = the master bundle with every plug-in found in the folder
#   singles = one installer per plug-in (only the listed ones, if given)
# Env (optional): MAC_INSTALLER_IDENTITY="Developer ID Installer: ..."  signs the .pkg files
set -euo pipefail
cd "$(dirname "$0")/../.."

SRC="$1"; OUT="$2"; LIST="$3"; MODE="${4:-both}"; ONLY="${5:-}"
# PKG_ARCH: universal (default) | arm64 | x86_64 -> which Macs the installer runs on, and the file-name tag
PKG_ARCH="${PKG_ARCH:-universal}"
case "$PKG_ARCH" in
    arm64)  HOSTARCH="arm64";        TAG="macOS-AppleSilicon"; ALABEL="Apple Silicon" ;;
    x86_64) HOSTARCH="x86_64";       TAG="macOS-Intel";        ALABEL="Intel" ;;
    *)      HOSTARCH="arm64,x86_64"; TAG="macOS-Universal";    ALABEL="Universal" ;;
esac
SUITE_VERSION=$(grep -m1 '"version"' plugins.json | sed -E 's/.*"([0-9.]+)".*/\1/')
WORK=$(mktemp -d)
mkdir -p "$OUT" "$WORK/pkgs"
LOC="/Library/Audio/Plug-Ins/VST3/OCR Audio"
APPLOC="/Applications/OCR Audio"

xml() { printf '%s' "$1" | sed -e 's/&/\&amp;/g' -e 's/</\&lt;/g' -e 's/>/\&gt;/g' -e 's/"/\&quot;/g'; }

# ---- the activator + license step (part of every installer)
mkdir -p "$WORK/act/root"
cp "$SRC/OCRActivate" "$WORK/act/root/"
chmod +x "$WORK/act/root/OCRActivate" installer/mac/scripts/postinstall
pkgbuild --root "$WORK/act/root" --identifier com.ocraudio.fx.activator --version "$SUITE_VERSION" \
         --install-location "/Library/Application Support/OCR Audio/FX" --scripts installer/mac/scripts \
         "$WORK/pkgs/OCRActivate.pkg"

# ---- one component package per plug-in
ENTRIES=()
SINGLES=()
while IFS='|' read -r folder name version desc category; do
    [ -z "$folder" ] && continue
    bundle="$SRC/$name.vst3"
    [ -d "$bundle" ] || { echo "  (not built, skipped: $name)"; continue; }
    mkdir -p "$WORK/$folder/root"
    cp -R "$bundle" "$WORK/$folder/root/"
    pkgbuild --analyze --root "$WORK/$folder/root" "$WORK/$folder/c.plist"
    plutil -replace 0.BundleIsRelocatable -bool NO "$WORK/$folder/c.plist"
    pkgbuild --root "$WORK/$folder/root" --component-plist "$WORK/$folder/c.plist" \
             --identifier "com.ocraudio.fx.$folder" --version "$version" --install-location "$LOC" \
             "$WORK/pkgs/$folder.pkg"
    app="$SRC/Standalone/$name.app"          # standalone app (optional) -> /Applications/OCR Audio
    if [ -d "$app" ]; then
        mkdir -p "$WORK/$folder/app"
        cp -R "$app" "$WORK/$folder/app/"
        pkgbuild --analyze --root "$WORK/$folder/app" "$WORK/$folder/a.plist"
        plutil -replace 0.BundleIsRelocatable -bool NO "$WORK/$folder/a.plist"
        pkgbuild --root "$WORK/$folder/app" --component-plist "$WORK/$folder/a.plist" \
                 --identifier "com.ocraudio.fx.$folder.app" --version "$version" --install-location "$APPLOC" \
                 "$WORK/pkgs/$folder-app.pkg"
    fi
    ENTRIES+=("$folder|$name|$version|$desc|$category")
    if [ -z "$ONLY" ] || [[ ",$ONLY," == *",$folder,"* ]]; then SINGLES+=("$folder|$name|$version|$desc|$category"); fi
done < "$LIST"
[ ${#ENTRIES[@]} -gt 0 ] || { echo "No built plug-ins found in $SRC"; exit 1; }

write_dist () {   # file title grouped entries...
    local file="$1" title="$2" grouped="$3"; shift 3
    {
        echo '<?xml version="1.0" encoding="utf-8"?>'
        echo '<installer-gui-script minSpecVersion="2">'
        echo "    <title>$(xml "$title")</title>"
        echo '    <organization>com.ocraudio</organization>'
        echo '    <background file="background.png" alignment="bottomleft" scaling="none" mime-type="image/png"/>'
        echo '    <background-darkAqua file="background.png" alignment="bottomleft" scaling="none" mime-type="image/png"/>'
        echo '    <welcome file="welcome.html" mime-type="text/html"/>'
        echo '    <license file="EULA.txt"/>'
        echo '    <conclusion file="conclusion.html" mime-type="text/html"/>'
        echo '    <options customize="allow" require-scripts="false" hostArchitectures="'"$HOSTARCH"'"/>'
        echo '    <domains enable_localSystem="true"/>'
        echo '    <allowed-os-versions><os-version min="10.13"/></allowed-os-versions>'
        echo '    <choices-outline>'
        if [ "$grouped" = "1" ]; then
            local cats
            cats=$(printf '%s\n' "$@" | cut -d'|' -f5 | awk '!seen[$0]++')
            while read -r cat; do
                echo "        <line choice=\"cat_$(echo "$cat" | tr -cd 'A-Za-z')\">"
                for e in "$@"; do [ "$(echo "$e" | cut -d'|' -f5)" = "$cat" ] && echo "            <line choice=\"$(echo "$e" | cut -d'|' -f1)\"/>"; done
                echo '        </line>'
            done <<< "$cats"
        else
            for e in "$@"; do echo "        <line choice=\"$(echo "$e" | cut -d'|' -f1)\"/>"; done
        fi
        echo '        <line choice="license"/>'
        echo '    </choices-outline>'
        if [ "$grouped" = "1" ]; then
            printf '%s\n' "$@" | cut -d'|' -f5 | awk '!seen[$0]++' | while read -r cat; do
                echo "    <choice id=\"cat_$(echo "$cat" | tr -cd 'A-Za-z')\" title=\"$(xml "$cat")\" description=\"$(xml "$cat") plug-ins\"/>"
            done
        fi
        for e in "$@"; do
            IFS='|' read -r f n v d c <<< "$e"
            echo "    <choice id=\"$f\" title=\"$(xml "$n")\" description=\"$(xml "$d") - VST3 in $LOC, app in $APPLOC\" start_selected=\"true\">"
            echo "        <pkg-ref id=\"com.ocraudio.fx.$f\"/>"
            [ -f "$WORK/pkgs/$f-app.pkg" ] && echo "        <pkg-ref id=\"com.ocraudio.fx.$f.app\"/>"
            echo '    </choice>'
            echo "    <pkg-ref id=\"com.ocraudio.fx.$f\" version=\"$v\" onConclusion=\"none\">$f.pkg</pkg-ref>"
            [ -f "$WORK/pkgs/$f-app.pkg" ] && echo "    <pkg-ref id=\"com.ocraudio.fx.$f.app\" version=\"$v\" onConclusion=\"none\">$f-app.pkg</pkg-ref>"
        done
        echo '    <choice id="license" title="License activation" description="Enter your OCR Audio key at the end of setup (or Skip and activate later inside any plug-in)." visible="false" start_selected="true">'
        echo '        <pkg-ref id="com.ocraudio.fx.activator"/>'
        echo '    </choice>'
        echo "    <pkg-ref id=\"com.ocraudio.fx.activator\" version=\"$SUITE_VERSION\" onConclusion=\"none\">OCRActivate.pkg</pkg-ref>"
        echo '</installer-gui-script>'
    } > "$file"
}

mkdir -p "$WORK/res"
cp installer/mac/resources/* "$WORK/res/"
cp installer/EULA.txt "$WORK/res/EULA.txt"

product () {   # dist output
    local args=(--distribution "$1" --resources "$WORK/res" --package-path "$WORK/pkgs")
    if [ -n "${MAC_INSTALLER_IDENTITY:-}" ]; then args+=(--sign "$MAC_INSTALLER_IDENTITY"); fi
    productbuild "${args[@]}" "$2"
    echo "Built $2"
}

# ---- master bundle: every plug-in that was found
if [ "$MODE" != "singles" ]; then
    write_dist "$WORK/bundle.xml" "OCR Pedalboard Bundle $SUITE_VERSION ($ALABEL)" 1 "${ENTRIES[@]}"
    product "$WORK/bundle.xml" "$OUT/OCR-Pedalboard-Bundle-$SUITE_VERSION-$TAG.pkg"
fi
# ---- one installer per plug-in
[ "$MODE" = "bundle" ] && SINGLES=()
for e in ${SINGLES[@]+"${SINGLES[@]}"}; do
    IFS='|' read -r f n v d c <<< "$e"
    write_dist "$WORK/$f.xml" "$n $v ($ALABEL)" 0 "$e"
    product "$WORK/$f.xml" "$OUT/$(echo "$n" | tr ' ' '-')-$v-$TAG.pkg"
done
rm -rf "$WORK"
