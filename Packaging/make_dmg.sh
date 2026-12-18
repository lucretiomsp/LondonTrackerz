#!/bin/bash
# Build a drag-to-Applications DMG from the (signed + stapled) app, sign it,
# notarize it and staple the ticket -> dist/SoftComputingTracker-<version>-macOS.dmg
#
# Usage:
#   Packaging/make_dmg.sh              # dmg + sign + notarize + staple
#   Packaging/make_dmg.sh --sign-only  # dmg + sign, skip notarization
set -euo pipefail

cd "$(dirname "$0")/.."

IDENTITY="${SIGN_IDENTITY:-Developer ID Application: Domenico Cipriani (942QZZDHJ8)}"
PROFILE="${NOTARY_PROFILE:-SoftComputingTrackerNotary}"
if [ -z "${NOTARY_PROFILE:-}" ] && ! xcrun notarytool history --keychain-profile "$PROFILE" >/dev/null 2>&1 \
   && xcrun notarytool history --keychain-profile LondonTrackerNotary >/dev/null 2>&1; then
    PROFILE=LondonTrackerNotary
fi
APP="${APP:-build/SoftComputingTracker_artefacts/Release/Soft Computing Tracker.app}"
DIST="dist"
VOLNAME="Soft Computing Tracker"

[ -d "$APP" ] || { echo "App not found: $APP (build Release first)"; exit 1; }
VERSION=$(/usr/libexec/PlistBuddy -c "Print CFBundleShortVersionString" "$APP/Contents/Info.plist")
DMG="$DIST/SoftComputingTracker-$VERSION-macOS.dmg"

mkdir -p "$DIST"
STAGE=$(mktemp -d)
trap 'rm -rf "$STAGE"' EXIT

echo "==> Staging"
ditto "$APP" "$STAGE/$(basename "$APP")"
ln -s /Applications "$STAGE/Applications"

# License folder next to the app: GPLv3 text, licensing notes, third-party
# notices and a README with the source-code offer (GPLv3 §4-§6).
LIC="$STAGE/Licenses"
mkdir -p "$LIC"
cp LICENSE "$LIC/LICENSE.txt"
cp LICENSING.md THIRD_PARTY_NOTICES.md "$LIC/"
ditto licenses "$LIC/licenses"
cat > "$LIC/README.txt" <<EOF
Soft Computing Tracker $VERSION
Copyright (C) 2026 Domenico Cipriani / Soft Computing

Soft Computing Tracker is free software, released under the GNU General
Public License, version 3 or (at your option) any later version. You may run,
study, modify, give away and sell copies of it under those terms.

Files in this folder:
  LICENSE.txt             GNU General Public License v3 (full text)
  LICENSING.md            scope, source-code offer, modifications, trademarks
  THIRD_PARTY_NOTICES.md  licenses of the bundled third-party components
  licenses/               full texts of those licenses

The same files are inside the app: Soft Computing Tracker.app/Contents/
Resources/Licenses (also summarised in the Help window, LICENSE tab).

SOURCE CODE
The complete Corresponding Source of this version is available at:
  https://github.com/lucretiomsp/LondonTrackerz
(tag: v$VERSION), including the exact Tracktion Engine revision, JUCE and Cmajor
sources and the build scripts. See LICENSING.md section 2.

This program comes with ABSOLUTELY NO WARRANTY; see sections 15-17 of the
GPL for details.
EOF

echo "==> Creating $DMG"
rm -f "$DMG"
hdiutil create -volname "$VOLNAME" -srcfolder "$STAGE" -ov -format UDZO -fs HFS+ "$DMG" >/dev/null

echo "==> Signing DMG"
codesign --force --timestamp --sign "$IDENTITY" "$DMG"
codesign --verify --verbose=2 "$DMG"

if [ "${1:-}" = "--sign-only" ]; then
    echo "==> DMG signed (not notarized): $DMG"
    exit 0
fi

echo "==> Notarizing DMG (profile: $PROFILE)"
xcrun notarytool submit "$DMG" --keychain-profile "$PROFILE" --wait | tee "$DIST/notary-dmg.log"
if ! grep -q "status: Accepted" "$DIST/notary-dmg.log"; then
    ID=$(awk '/^  id:/{print $2; exit}' "$DIST/notary-dmg.log")
    [ -n "$ID" ] && xcrun notarytool log "$ID" --keychain-profile "$PROFILE"
    exit 1
fi

xcrun stapler staple "$DMG"
xcrun stapler validate "$DMG"
spctl --assess --type open --context context:primary-signature --verbose=4 "$DMG"
echo "==> Done: $DMG"
