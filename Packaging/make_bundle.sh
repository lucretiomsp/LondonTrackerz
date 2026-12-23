#!/bin/bash
# Pack the finished DMG together with the sample folders:
#   dist/SoftComputingTracker-<version>-macOS-with-samples.zip
#     SoftComputingTracker-<version>-macOS.dmg
#     SoftComputingSamples.zip   (SoftComputingLoops/ + RaveShapedDrums/)
#
# Run after make_dmg.sh: the DMG is copied as is, so its signature and stapled
# notarization ticket stay valid.
#
# Usage:
#   Packaging/make_bundle.sh          # build the zip
#   Packaging/make_bundle.sh --check  # only check that the sample folders exist
set -euo pipefail

cd "$(dirname "$0")/.."

APP="${APP:-build/SoftComputingTracker_artefacts/Release/Soft Computing Tracker.app}"
DIST="$PWD/dist"
SAMPLE_DIRS=(SoftComputingLoops RaveShapedDrums)

for dir in "${SAMPLE_DIRS[@]}"; do
    [ -d "$dir" ] || { echo "Sample folder not found: $PWD/$dir"; exit 1; }
done
[ "${1:-}" = "--check" ] && exit 0

[ -d "$APP" ] || { echo "App not found: $APP (build Release first)"; exit 1; }
VERSION=$(/usr/libexec/PlistBuddy -c "Print CFBundleShortVersionString" "$APP/Contents/Info.plist")
DMG="$DIST/SoftComputingTracker-$VERSION-macOS.dmg"
BUNDLE="$DIST/SoftComputingTracker-$VERSION-macOS-with-samples.zip"
[ -f "$DMG" ] || { echo "DMG not found: $DMG (run Packaging/make_dmg.sh first)"; exit 1; }

STAGE=$(mktemp -d)
trap 'rm -rf "$STAGE"' EXIT

echo "==> Zipping samples: ${SAMPLE_DIRS[*]}"
zip -r -q -X "$STAGE/SoftComputingSamples.zip" "${SAMPLE_DIRS[@]}" -x '*.DS_Store'

echo "==> Creating $BUNDLE"
cp "$DMG" "$STAGE/"
rm -f "$BUNDLE"
# Both files are compressed already, so just store them (-0).
(cd "$STAGE" && zip -q -X -0 "$BUNDLE" "$(basename "$DMG")" SoftComputingSamples.zip)
unzip -tq "$BUNDLE"
echo "==> Done: $BUNDLE"
