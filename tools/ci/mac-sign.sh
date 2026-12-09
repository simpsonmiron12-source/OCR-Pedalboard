#!/bin/bash
# Signs every .vst3 bundle, standalone .app + OCRActivate in a folder with your Developer ID (hardened runtime, timestamp).
# Without the certificate secrets it ad-hoc signs instead (works, but Gatekeeper warns on other Macs).
# Secrets (same names as your other OCR Audio cloud builds):
#   MACOS_CERT_P12 (base64 .p12 with "Developer ID Application" + "Developer ID Installer"), MACOS_CERT_PASSWORD,
#   MACOS_DEV_ID_APP  e.g. "Developer ID Application: OCR Audio LLC (TEAMID1234)"
set -euo pipefail
DIR="$1"
if [ -n "${MACOS_CERT_P12:-}" ]; then
    KEYCHAIN="$RUNNER_TEMP/ocr-signing.keychain-db"
    KC_PASS="$(uuidgen)"
    echo "$MACOS_CERT_P12" | base64 --decode > "$RUNNER_TEMP/cert.p12"
    security create-keychain -p "$KC_PASS" "$KEYCHAIN"
    security set-keychain-settings -lut 21600 "$KEYCHAIN"
    security unlock-keychain -p "$KC_PASS" "$KEYCHAIN"
    security import "$RUNNER_TEMP/cert.p12" -P "$MACOS_CERT_PASSWORD" -A -t cert -f pkcs12 -k "$KEYCHAIN"
    security set-key-partition-list -S apple-tool:,apple: -k "$KC_PASS" "$KEYCHAIN" > /dev/null
    security list-keychains -d user -s "$KEYCHAIN" $(security list-keychains -d user | tr -d '"')
    rm -f "$RUNNER_TEMP/cert.p12"
    ID="$MACOS_DEV_ID_APP"
    OPTS=(--options runtime --timestamp)
else
    echo "No Apple certificate secrets - ad-hoc signing (users may need right-click > Open / System Settings > Privacy)"
    ID="-"
    OPTS=()
fi
shopt -s nullglob
for b in "$DIR"/*.vst3 "$DIR"/*.component "$DIR/OCRActivate"; do
    [ -e "$b" ] || continue
    codesign --force --deep ${OPTS[@]+"${OPTS[@]}"} --sign "$ID" "$b"
    codesign --verify --strict --verbose=1 "$b"
done
# standalone apps: keep the microphone permission under the hardened runtime
for a in "$DIR"/Standalone/*.app; do
    codesign --force --deep ${OPTS[@]+"${OPTS[@]}"} --entitlements "$(dirname "$0")/standalone.entitlements" --sign "$ID" "$a"
    codesign --verify --strict --verbose=1 "$a"
done
echo "Signed bundles in $DIR"
