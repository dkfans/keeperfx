#!/bin/sh
# Sign KeeperFX for a real iPad, install it, copy the game data into the
# app's Documents folder and launch it. See docs/ipados.md.
#
# Usage: build/ios/device-run.sh <build-dir> [game-dir] [device] [-- game args]
#   build-dir  CMake build directory for the device (contains keeperfx.app)
#   game-dir   KeeperFX game folder with the original DK files, copied into
#              the app's Documents folder (about 650 MB; only needed the
#              first time or after the data changed). "" = do not copy.
#   device     device name or identifier (default: the connected iPad, see
#              `xcrun devicectl list devices`)
# The provisioning profile is the newest one in Xcode's profile folder that
# matches the app's bundle identifier (KFX_PROFILE=<file> picks another);
# the signing identity is the certificate from that profile which is in the
# keychain (KFX_SIGN_IDENTITY=<name or SHA-1> picks another).
# Example: build/ios/device-run.sh out/ios-dev ~/Games/keeperfx "" -- -level 1
set -eu

BUILD_DIR=${1:?build dir}
GAME_DIR=${2:-}
DEVICE=${3:-}
[ $# -gt 0 ] && shift; [ $# -gt 0 ] && shift; [ $# -gt 0 ] && shift
[ "${1:-}" = "--" ] && shift

APP="$BUILD_DIR/keeperfx.app"
BUNDLE_ID=$(/usr/libexec/PlistBuddy -c "Print :CFBundleIdentifier" "$APP/Info.plist")
WORK=$(mktemp -d "${TMPDIR:-/tmp}/kfx-device.XXXXXX")
trap 'rm -rf "$WORK"' EXIT

# Provisioning profile, team and signing identity.
PROFILE_DIR="$HOME/Library/Developer/Xcode/UserData/Provisioning Profiles"
python3 - "$BUNDLE_ID" "$PROFILE_DIR" "${KFX_PROFILE:-}" "${KFX_SIGN_IDENTITY:-}" "$WORK" <<'EOF'
import glob, hashlib, os, plistlib, subprocess, sys
bundle_id, profile_dir, profile, identity, work = sys.argv[1:6]
def decode(path):
    out = subprocess.run(["security", "cms", "-D", "-i", path], capture_output=True, check=True).stdout
    return plistlib.loads(out)
def matches(p):
    app_id = p.get("Entitlements", {}).get("application-identifier", "")
    team = p["TeamIdentifier"][0]
    wanted = app_id[len(team) + 1:]
    return wanted == bundle_id or (wanted.endswith("*") and bundle_id.startswith(wanted[:-1]))
if profile:
    chosen = profile
else:
    found = []
    for path in glob.glob(os.path.join(profile_dir, "*.mobileprovision")):
        try:
            p = decode(path)
        except subprocess.CalledProcessError:
            continue
        if matches(p):
            found.append((p["CreationDate"], path))
    if not found:
        sys.exit("No provisioning profile for %s in %s (see docs/ipados.md)" % (bundle_id, profile_dir))
    chosen = max(found)[1]
p = decode(chosen)
team = p["TeamIdentifier"][0]
if not identity:
    listed = subprocess.run(["security", "find-identity", "-v", "-p", "codesigning"],
                            capture_output=True, text=True, check=True).stdout.upper()
    for cert in p.get("DeveloperCertificates", []):
        sha1 = hashlib.sha1(cert).hexdigest().upper()
        if sha1 in listed:
            identity = sha1
            break
    if not identity:
        sys.exit("None of the profile's certificates is in the keychain")
with open(os.path.join(work, "profile"), "w") as f:
    f.write(chosen)
with open(os.path.join(work, "identity"), "w") as f:
    f.write(identity)
with open(os.path.join(work, "entitlements.plist"), "wb") as f:
    plistlib.dump({"application-identifier": team + "." + bundle_id,
                   "com.apple.developer.team-identifier": team,
                   "get-task-allow": True}, f)
EOF

cp -R "$APP" "$WORK/"
cp "$(cat "$WORK/profile")" "$WORK/keeperfx.app/embedded.mobileprovision"
codesign --force --sign "$(cat "$WORK/identity")" --entitlements "$WORK/entitlements.plist" "$WORK/keeperfx.app"

if [ -z "$DEVICE" ]; then
    xcrun devicectl list devices --quiet --json-output "$WORK/devices.json" >/dev/null
    DEVICE=$(python3 -c '
import json, sys
for d in json.load(open(sys.argv[1]))["result"]["devices"]:
    if d.get("connectionProperties", {}).get("tunnelState") == "connected" \
            and d.get("hardwareProperties", {}).get("deviceType") == "iPad":
        print(d["identifier"]); break
' "$WORK/devices.json")
    [ -n "$DEVICE" ] || { echo "No connected iPad (unlock it, or give the device as the third argument)"; exit 1; }
fi

xcrun devicectl device install app --device "$DEVICE" "$WORK/keeperfx.app"

if [ -n "$GAME_DIR" ]; then
    echo "Copying game data into the app's Documents folder"
    # Desktop binaries, launchers and logs are not needed in the app.
    mkdir -p "$WORK/data"
    rsync -a --exclude='*.exe' --exclude='*.dll' --exclude='*.map' \
        --exclude='/keeperfx' --exclude='/keeperfx_hvlog' --exclude='*.log' \
        --exclude='/launch.sh' --exclude='/launcher*' \
        "$GAME_DIR/" "$WORK/data/"
    xcrun devicectl device copy to --device "$DEVICE" --domain-type appDataContainer \
        --domain-identifier "$BUNDLE_ID" --source "$WORK/data/." --destination Documents
fi

xcrun devicectl device process launch --terminate-existing --device "$DEVICE" "$BUNDLE_ID" "$@"
