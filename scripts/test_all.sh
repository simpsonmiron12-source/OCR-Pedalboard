#!/usr/bin/env bash
# Builds and runs the headless tests (no JUCE needed): all 30 pedals, the board engine and the tuner.
# Usage: scripts/test_all.sh            (SAN=1 adds address + undefined-behaviour sanitizers)
set -u
cd "$(dirname "$0")/.."
CXX=${CXX:-g++}
EXTRA=""
[ "${SAN:-0}" = "1" ] && EXTRA="-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined"
mkdir -p build-tests
$CXX -std=c++17 -O2 -Wall -Wextra -Wno-unused-parameter -Wno-mismatched-new-delete -pthread $EXTRA -Ishared/dsp -Iplugins/Pedalboard \
    tests/test_pedals.cpp -o build-tests/Pedalboard || { echo "[Pedalboard] COMPILE FAILED"; exit 1; }
./build-tests/Pedalboard
