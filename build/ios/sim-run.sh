#!/bin/sh
# Install KeeperFX into an iOS/iPadOS Simulator, copy the game data into the
# app's Documents folder and launch it. See docs/ipados.md.
#
# Usage: build/ios/sim-run.sh <build-dir> <game-dir> [device] [-- game args]
#   build-dir  CMake build directory (contains keeperfx.app)
#   game-dir   KeeperFX installation with the original DK files
#              (data copied once; re-run with KFX_SYNC_DATA=1 to update it)
#   device     simulator name or UDID (default: "iPad Pro 13-inch (M5)")
# Example: build/ios/sim-run.sh out-ios-sim ~/Games/keeperfx "" -- -level 1
set -eu

BUILD_DIR=${1:?build dir}
GAME_DIR=${2:?game dir}
DEVICE=${3:-}
[ -n "$DEVICE" ] || DEVICE="iPad Pro 13-inch (M5)"
shift 2; [ $# -gt 0 ] && shift
[ "${1:-}" = "--" ] && shift
BUNDLE_ID=$(/usr/libexec/PlistBuddy -c "Print :CFBundleIdentifier" "$BUILD_DIR/keeperfx.app/Info.plist")

xcrun simctl boot "$DEVICE" 2>/dev/null || true
open -a Simulator
xcrun simctl bootstatus "$DEVICE" -b >/dev/null

# The simulator does not check signatures, but an ad-hoc one keeps the bundle valid.
codesign --force --sign - "$BUILD_DIR/keeperfx.app"
xcrun simctl terminate "$DEVICE" "$BUNDLE_ID" 2>/dev/null || true
xcrun simctl install "$DEVICE" "$BUILD_DIR/keeperfx.app"

DOCS="$(xcrun simctl get_app_container "$DEVICE" "$BUNDLE_ID" data)/Documents"
if [ ! -f "$DOCS/keeperfx.cfg" ] || [ "${KFX_SYNC_DATA:-0}" = 1 ]; then
    echo "Copying game data into $DOCS"
    # Desktop binaries, launchers and logs are not needed in the app.
    rsync -a --exclude='*.exe' --exclude='*.dll' --exclude='*.map' \
        --exclude='/keeperfx' --exclude='/keeperfx_hvlog' --exclude='*.log' \
        --exclude='/launch.sh' --exclude='/launcher*' \
        "$GAME_DIR/" "$DOCS/"
fi

xcrun simctl launch "$DEVICE" "$BUNDLE_ID" "$@"
echo "Log: $DOCS/keeperfx.log"
