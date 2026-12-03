#!/bin/bash
# Sign "Soft Computing Tracker.app" with Developer ID + hardened runtime, notarize, staple.
#
# One-time setup of notarization credentials (stored in the login keychain):
#   xcrun notarytool store-credentials SoftComputingTrackerNotary \
#       --apple-id <your-apple-id> --team-id 942QZZDHJ8 \
#       --password <app-specific-password from appleid.apple.com>
#
# Usage:
#   Packaging/sign_and_notarize.sh            # sign + notarize + staple
#   Packaging/sign_and_notarize.sh --sign-only
set -euo pipefail

cd "$(dirname "$0")/.."

IDENTITY="${SIGN_IDENTITY:-Developer ID Application: Domenico Cipriani (942QZZDHJ8)}"
PROFILE="${NOTARY_PROFILE:-SoftComputingTrackerNotary}"
# Credentials stored before the rename (profile "LondonTrackerNotary") still work
if [ -z "${NOTARY_PROFILE:-}" ] && ! xcrun notarytool history --keychain-profile "$PROFILE" >/dev/null 2>&1 \
   && xcrun notarytool history --keychain-profile LondonTrackerNotary >/dev/null 2>&1; then
    PROFILE=LondonTrackerNotary
fi
APP="${APP:-build/SoftComputingTracker_artefacts/Release/Soft Computing Tracker.app}"
ENT="Packaging/SoftComputingTracker.entitlements"
DIST="dist"

[ -d "$APP" ] || { echo "App not found: $APP (build Release first)"; exit 1; }

VERSION=$(/usr/libexec/PlistBuddy -c "Print CFBundleShortVersionString" "$APP/Contents/Info.plist")

echo "==> Signing $APP"
codesign --force --timestamp --options runtime \
    --entitlements "$ENT" \
    --sign "$IDENTITY" \
    "$APP"

codesign --verify --deep --strict --verbose=2 "$APP"
codesign -d --entitlements - "$APP" >/dev/null

if [ "${1:-}" = "--sign-only" ]; then
    echo "==> Signed (not notarized)."
    exit 0
fi

mkdir -p "$DIST"
ZIP="$DIST/SoftComputingTracker-$VERSION-notarize.zip"
rm -f "$ZIP"
ditto -c -k --keepParent "$APP" "$ZIP"

echo "==> Submitting to Apple notary service (profile: $PROFILE)"
xcrun notarytool submit "$ZIP" --keychain-profile "$PROFILE" --wait | tee "$DIST/notary.log"

if ! grep -q "status: Accepted" "$DIST/notary.log"; then
    ID=$(awk '/^  id:/{print $2; exit}' "$DIST/notary.log")
    echo "==> Notarization failed. Log:"
    [ -n "$ID" ] && xcrun notarytool log "$ID" --keychain-profile "$PROFILE"
    exit 1
fi

echo "==> Stapling"
xcrun stapler staple "$APP"
xcrun stapler validate "$APP"

spctl --assess --type execute --verbose=4 "$APP"

# Final distributable zip (with stapled ticket)
OUT="$DIST/SoftComputingTracker-$VERSION-macOS.zip"
rm -f "$OUT" "$ZIP"
ditto -c -k --keepParent "$APP" "$OUT"
echo "==> Done: $OUT"
