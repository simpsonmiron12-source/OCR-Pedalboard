#!/bin/bash
# OCR Pedalboard Builder for macOS - double-click (first time: right-click > Open).
# Same steps as the Windows builder: pick plug-ins, DEV / RELEASE builds (universal), install, installers (.pkg).
cd "$(dirname "$0")" || exit 1

[ -x /Applications/CMake.app/Contents/bin/cmake ] && export PATH="/Applications/CMake.app/Contents/bin:$PATH"
[ -x /opt/homebrew/bin/brew ] && export PATH="/opt/homebrew/bin:$PATH"
[ -x /usr/local/bin/brew ] && export PATH="/usr/local/bin:$PATH"

PURPLE=$'\033[38;5;135m'; DIM=$'\033[2m'; GREEN=$'\033[32m'; RED=$'\033[31m'; OFF=$'\033[0m'
ok()   { echo "  ${GREEN}[OK]${OFF} $*"; }
fail() { echo "  ${RED}[X]${OFF} $*"; return 1; }
pause_menu() { echo; read -n1 -r -s -p "  Press any key to return to the menu..."; echo; }
mkdir -p build-logs
SEL_FILE=build-logs/selected-plugins.txt

all_plugins() { python3 -c "import json;print('\n'.join(p['folder']+'|'+p['name']+'|'+p['version'] for p in json.load(open('plugins.json'))['plugins']))"; }
selected() { [ -f "$SEL_FILE" ] && cat "$SEL_FILE" || echo ""; }

license_status() {
    if grep -qE 'publicKeyModulusHex *= *"[0-9a-fA-F]+"' Source/ocr_licensing/LicenseServerConfig.h 2>/dev/null; then
        echo "${GREEN}ON${OFF} (release builds: trial + OCRA keys)"
    else
        echo "${RED}OFF${OFF} (every build unlocked - set it up in the Windows builder, or copy LicenseServerConfig.h from CompMan)"
    fi
}

check_tools() {
    echo; echo " [ CHECK TOOLS ]"
    if ! xcode-select -p >/dev/null 2>&1; then
        echo "  Installing Xcode Command Line Tools (a window pops up)..."; xcode-select --install
        fail "Finish that installer, then run Check tools again."; return 1
    fi
    ok "Xcode Command Line Tools"
    if ! command -v cmake >/dev/null 2>&1; then
        if command -v brew >/dev/null 2>&1; then echo "  Installing CMake with Homebrew..."; brew install cmake || return 1
        else echo "  CMake not found. Get the macOS .dmg from https://cmake.org/download/"; open "https://cmake.org/download/"; return 1; fi
    fi
    ok "CMake $(cmake --version | head -1 | awk '{print $3}')"
    command -v git >/dev/null 2>&1 && ok "Git" || fail "Git missing (comes with the Command Line Tools)"
    command -v python3 >/dev/null 2>&1 && ok "Python 3" || fail "python3 missing (comes with the Command Line Tools)"
}

pick_plugins() {
    echo; echo " [ PICK PLUG-INS ]  (empty = all 61 + the master bundle)"
    local i=1
    while IFS='|' read -r f n v; do printf "  %2d  %-26s v%s\n" "$i" "${n#OCR }" "$v"; i=$((i+1)); done < <(all_plugins)
    echo
    read -r -p "  Numbers separated by spaces (e.g. 1 9 61), or Enter for ALL: " nums
    if [ -z "$nums" ]; then : > "$SEL_FILE"; ok "All plug-ins"; return; fi
    local list="" folders
    folders=($(all_plugins | cut -d'|' -f1))
    for n in $nums; do [ "$n" -ge 1 ] 2>/dev/null && [ "$n" -le "${#folders[@]}" ] && list="$list;${folders[$((n-1))]}"; done
    echo "${list#;}" > "$SEL_FILE"
    ok "Selected: ${list#;}"
}

cpu_threads() { cat build-logs/cpu-threads.txt 2>/dev/null || echo 2; }

set_cpu() {
    local cores; cores=$(sysctl -n hw.ncpu 2>/dev/null || echo 4)
    echo; echo " [ CPU WHILE BUILDING ]  (plug-ins always build one at a time, at low priority)"
    echo "   1  Low    - 2 cores (Mac stays smooth)"
    echo "   2  Medium - $((cores / 2)) of $cores cores"
    echo "   3  High   - all $cores cores"
    read -n1 -r -p "  Choice: " c; echo
    case "$c" in 1) echo 2 > build-logs/cpu-threads.txt ;; 2) echo $((cores / 2)) > build-logs/cpu-threads.txt ;; 3) echo "$cores" > build-logs/cpu-threads.txt ;; esac
    ok "CPU: $(cpu_threads) cores"
}

build() {   # dev|release [all]
    local dir="build-mac-$1" flag="ON" out="dist/macOS-DEV" sel
    [ "$1" = "release" ] && flag="OFF" && out="dist/macOS"
    sel=$(selected); [ "${2:-}" = "all" ] && sel=""
    echo; echo " [ BUILD $(echo "$1" | tr a-z A-Z) - universal, one plug-in at a time, $(cpu_threads) cores, low priority ]"
    nice -n 10 cmake -S . -B "$dir" -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" \
          -DFX_DEVELOPER_BUILD=$flag "-DFX_PLUGINS=$sel" -Wno-dev || return 1
    mkdir -p "$out"
    nice -n 10 cmake --build "$dir" --config Release --target OCRActivate --parallel "$(cpu_threads)" || return 1
    cp "$dir/OCRActivate_artefacts/Release/OCRActivate" "$out/" && codesign --force --sign - "$out/OCRActivate" >/dev/null 2>&1
    local total n=0 failed=""
    total=$(grep -c . "$dir/installer/selected.txt")
    while IFS= read -r f; do
        [ -z "$f" ] && continue
        n=$((n + 1))
        echo; echo "  ---- [$n/$total] $f  ($(date +%H:%M:%S)) ----"
        if nice -n 10 cmake --build "$dir" --config Release --target "${f}_VST3" --parallel "$(cpu_threads)"; then
            for b in "$dir/${f}_artefacts/Release/VST3/"*.vst3; do
                rm -rf "$out/$(basename "$b")"; cp -R "$b" "$out/"
                codesign --force --deep --sign - "$out/$(basename "$b")" >/dev/null 2>&1
                ok "$(basename "$b")"
            done
            if nice -n 10 cmake --build "$dir" --config Release --target "${f}_Standalone" --parallel "$(cpu_threads)"; then
                mkdir -p "$out/Standalone"
                for a in "$dir/${f}_artefacts/Release/Standalone/"*.app; do
                    rm -rf "$out/Standalone/$(basename "$a")"; cp -R "$a" "$out/Standalone/"
                    codesign --force --deep --sign - "$out/Standalone/$(basename "$a")" >/dev/null 2>&1
                    ok "$(basename "$a") (standalone app)"
                done
            fi
        else
            failed="$failed $f"; echo "  ${RED}[X] $f failed - carrying on${OFF}"
        fi
    done < "$dir/installer/selected.txt"
    echo "$out" > dist/last-mac-build.txt
    echo "$dir" > dist/last-mac-buildtree.txt
    [ -z "$failed" ] && ok "Built into $out" || fail "Failed:$failed"
}

install_local() {
    local src; src=$(cat dist/last-mac-build.txt 2>/dev/null)
    [ -d "$src" ] || { fail "Build first"; return 1; }
    local dest="$HOME/Library/Audio/Plug-Ins/VST3/OCR Audio"
    mkdir -p "$dest"
    for b in "$src"/*.vst3; do rm -rf "$dest/$(basename "$b")"; cp -R "$b" "$dest/"; ok "$(basename "$b")"; done
    echo "  Installed for your user in $dest - rescan plug-ins in your DAW."
}

installers() {   # bundle|singles|both
    local src tree; src=$(cat dist/last-mac-build.txt 2>/dev/null); tree=$(cat dist/last-mac-buildtree.txt 2>/dev/null)
    [ -d "$src" ] && [ -f "$tree/installer/plugins.txt" ] || { fail "Build first"; return 1; }
    echo; echo " [ INSTALLERS ($1) - each with the license step: enter key or Skip ]"
    installer/mac/build-pkg.sh "$src" dist/Installers "$tree/installer/plugins.txt" "$1" "$(selected | tr ';' ',')" \
        && ok "dist/Installers" && open dist/Installers
}

while true; do
    clear
    echo "${PURPLE}  OCR AUDIO  -  FX BUILDER (Mac)${OFF}"
    echo "  ${DIM}Plug-ins: $( [ -n "$(selected)" ] && selected || echo 'ALL 61 + master bundle')${OFF}"
    echo "  ${DIM}Licensing: $(license_status)   CPU: $(cpu_threads) cores, one plug-in at a time${OFF}"
    echo
    echo "   1  Check tools"
    echo "   2  Pick plug-ins"
    echo "   3  Build DEV      (unlocked, free forever)"
    echo "   4  Build RELEASE  (30-day trial + OCR Audio license)"
    echo "   5  Install the last build for this user"
    echo "   6  Single installers (.pkg, one per ticked plug-in)"
    echo "   7  MASTER BUNDLE installer (.pkg, every built plug-in + license step)"
    echo "   8  Release FULL BUNDLE (build all 61 one at a time + bundle + singles)"
    echo "   9  CPU while building"
    echo "   o  Open output folder"
    echo "   q  Quit"
    echo
    read -n1 -r -p "  Choice: " c; echo
    case "$c" in
        1) check_tools; pause_menu ;;
        2) pick_plugins; pause_menu ;;
        3) build dev; pause_menu ;;
        4) build release; pause_menu ;;
        5) install_local; pause_menu ;;
        6) installers singles; pause_menu ;;
        7) installers bundle; pause_menu ;;
        8) build release all && installers both; pause_menu ;;
        9) set_cpu; pause_menu ;;
        o|O) mkdir -p dist; open dist ;;
        q|Q) exit 0 ;;
    esac
done
