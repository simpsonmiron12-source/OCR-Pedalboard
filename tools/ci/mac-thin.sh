#!/bin/bash
# Makes a single-architecture copy of universal Mac builds: mac-thin.sh <universal dir> <out dir> <arm64|x86_64>
# Every Mach-O inside (.vst3 bundles, standalone .app files, OCRActivate) is cut down with lipo -thin, so the
# Apple Silicon and Intel installers are smaller and only install on their own kind of Mac. Run before signing.
set -euo pipefail
SRC="$1"; DST="$2"; ARCH="$3"
rm -rf "$DST"; mkdir -p "$DST"
cp -R "$SRC"/. "$DST"/
n=0
while IFS= read -r -d '' f; do
    if file "$f" | grep -q "Mach-O universal"; then
        lipo "$f" -thin "$ARCH" -output "$f.thin" && mv "$f.thin" "$f" && chmod +x "$f"
        n=$((n + 1))
    fi
done < <(find "$DST" -type f -print0)
echo "thinned $n binaries to $ARCH in $DST"
