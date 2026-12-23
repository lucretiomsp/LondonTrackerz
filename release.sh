#!/bin/bash
# One-shot release: build Release -> codesign (Developer ID, hardened runtime)
# -> notarize with Apple -> staple -> dist/SoftComputingTracker-<version>-macOS.zip
# and .dmg, plus ...-macOS-with-samples.zip (the DMG + a zip of the sample folders
# SoftComputingLoops and RaveShapedDrums)
#
#   ./release.sh              full build + sign + notarize
#   ./release.sh --sign-only  build + sign, skip notarization
#   ./release.sh --no-build   sign + notarize the existing build
#
# The first run asks for your Apple ID and an app-specific password
# (create one at https://account.apple.com -> Sign-In and Security ->
# App-Specific Passwords) and stores them in the login keychain as the
# profile "SoftComputingTrackerNotary" (an existing "LondonTrackerNotary" profile
# from before the rename is reused). Later runs need no input.
set -euo pipefail

cd "$(dirname "$0")"
export PATH=/opt/homebrew/bin:$PATH

PROFILE="${NOTARY_PROFILE:-SoftComputingTrackerNotary}"
if [ -z "${NOTARY_PROFILE:-}" ] && ! xcrun notarytool history --keychain-profile "$PROFILE" >/dev/null 2>&1 \
   && xcrun notarytool history --keychain-profile LondonTrackerNotary >/dev/null 2>&1; then
    PROFILE=LondonTrackerNotary
fi
TEAM_ID="942QZZDHJ8"

BUILD=1
SIGN_ARGS=()
for arg in "$@"; do
    case "$arg" in
        --no-build)  BUILD=0 ;;
        --sign-only) SIGN_ARGS+=(--sign-only) ;;
        *) echo "Unknown option: $arg"; exit 1 ;;
    esac
done

# Fail now rather than after the build if the sample folders are missing.
Packaging/make_bundle.sh --check

# --- 1. Notary credentials (one-time) -------------------------------------
if [ ${#SIGN_ARGS[@]} -eq 0 ]; then
    if ! xcrun notarytool history --keychain-profile "$PROFILE" >/dev/null 2>&1; then
        echo "==> No notarization credentials stored yet (profile: $PROFILE)."
        read -r -p "Apple ID (email): " APPLE_ID
        echo "You will now be asked for the app-specific password."
        xcrun notarytool store-credentials "$PROFILE" \
            --apple-id "$APPLE_ID" --team-id "$TEAM_ID"
    fi
fi

# --- 2. Build ---------------------------------------------------------------
if [ "$BUILD" -eq 1 ]; then
    echo "==> Building Release"
    if [ ! -f build/CMakeCache.txt ]; then
        cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    fi
    cmake --build build -j10 --config Release
fi

# --- 3. Sign + notarize + staple -------------------------------------------
Packaging/sign_and_notarize.sh "${SIGN_ARGS[@]+"${SIGN_ARGS[@]}"}"

# --- 4. DMG installer (drag to Applications), signed + notarized + stapled --
Packaging/make_dmg.sh "${SIGN_ARGS[@]+"${SIGN_ARGS[@]}"}"

# --- 5. Zip with the DMG + the samples zip -----------------------------------
Packaging/make_bundle.sh
