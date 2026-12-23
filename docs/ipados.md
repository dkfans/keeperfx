# KeeperFX on iPad (iPadOS)

> **Status: early, experimental.** KeeperFX builds for the **iPad Simulator**
> and for a **real iPad**, and runs on both: intro movies, menus, campaigns,
> sound, software renderer. It can be played with fingers alone
> ([Touch](#touch)); a mouse, trackpad or keyboard keep working too.

KeeperFX is not available in the App Store. You build it yourself on a Mac,
install it on your own iPad with a free Apple account
([section 4](#4-build-and-install-on-an-ipad)) and provide your own copy of
the original Dungeon Keeper files.

## What is different from the desktop versions

| | Desktop | iPad |
|---|---|---|
| Renderer | OpenGL or software | **software** (shown through Metal); iOS has no desktop OpenGL, `RENDERER=OPENGL` silently uses software |
| Intro and cut-scene movies | played (FFmpeg) | played (a minimal FFmpeg build that only reads the game's Smacker `.smk` movies) |
| Online matchmaking | yes (libcurl) | **no**; LAN / direct IP multiplayer code is still built |
| Automatic port forwarding | UPnP / NAT-PMP | **no** |
| Lua scripting | LuaJIT | LuaJIT **interpreter only** (iOS forbids JIT code) |
| Game data | the game folder | the app's **Documents** folder |
| Quit | main menu button | **no Quit button**; close the app from the app switcher |

These are CMake options: `KFX_WITH_CURL`, `KFX_WITH_PORTFORWARD` and
`KFX_WITH_OPENGL` are off by default for mobile builds; `KFX_WITH_FFMPEG`
is on (`-DKFX_WITH_FFMPEG=OFF` skips movies and the FFmpeg build).

## 1. Requirements

- A Mac with **Xcode** (tested: Xcode 26.6) and its iOS platform and
  simulator runtime installed (Xcode → Settings → Components). The Command
  Line Tools alone are not enough.
- `cmake` and `ninja`: `brew install cmake ninja` (see [macOS](macos.md)).
- A KeeperFX game folder with the original Dungeon Keeper files, prepared as
  described in [KeeperFX on macOS, section 4](macos.md#4-prepare-the-game-folder).
  The same folder works for the iPad build.

No other libraries need to be installed: SDL3, SDL3_image, OpenAL Soft,
libspng, minizip, LuaJIT, FFmpeg, enet6, centijson and astronomy are
downloaded at fixed versions (checked by SHA256) and built from source for
iOS. zlib and iconv come from the iOS SDK.

## 2. Build for the iPad Simulator

From the source checkout:

```bash
cmake -S . -B out/ios-sim -G Ninja \
    -DCMAKE_SYSTEM_NAME=iOS \
    -DCMAKE_OSX_SYSROOT=iphonesimulator \
    -DCMAKE_OSX_ARCHITECTURES=arm64 \
    -DCMAKE_OSX_DEPLOYMENT_TARGET=16.0 \
    -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build out/ios-sim --target keeperfx
```

The result is the app bundle `out/ios-sim/keeperfx.app`. The
`keeperfx_hvlog` target builds `keeperfx_hvlog.app` (heavy logging) the same
way. The `ld: warning: pointer not aligned` messages are expected (see
[macOS notes](macos.md#notes-for-developers)).

## 3. Run in the simulator

```bash
build/ios/sim-run.sh out/ios-sim ~/Games/keeperfx
```

The script boots the simulator (default device: *iPad Pro 13-inch (M5)*; give
another name or UDID as the third argument, see `xcrun simctl list devices`),
installs the app, copies the game folder into the app's Documents folder on
the first run (about 650 MB; `KFX_SYNC_DATA=1` copies it again) and starts
the game. Game options go after `--`, for example to start the first
campaign level directly:

```bash
build/ios/sim-run.sh out/ios-sim ~/Games/keeperfx "" -- -level 1
```

- **Turn the simulated iPad to landscape** (Device → Rotate Left/Right, or
  ⌘← / ⌘→). The game runs in landscape only; on iPadOS 26 a portrait device
  shows it small and sideways.
- The pointer: clicks in the simulator window are taps (see [Touch](#touch)).
  Hold ⌥ Option while clicking to touch with two fingers (a right click).
  I/O → Input → Send Pointer to Device turns the Mac's mouse/trackpad into
  an iPad pointer instead, with real left and right buttons.
- The log is `keeperfx.log` in the Documents folder; the script prints its
  path. Saves, screenshots and settings are written there too.

If the game data is missing, the app shows a message with the expected
folder and quits.

## 4. Build and install on an iPad

No App Store and no paid developer account are needed: Xcode can sign apps
for your own devices with a free Apple account. Such an app works for
**7 days**; after that, install it again (step 7). With a paid Apple
Developer Program membership the signature lasts a year.

### Step 1: Prepare the iPad (once)

1. Connect the iPad to the Mac with a cable, unlock it and tap **Trust**.
2. Open Xcode → Window → Devices and Simulators. Select the iPad and wait
   until Xcode has finished preparing it.
3. On the iPad: Settings → Privacy & Security → **Developer Mode** → on.
   The iPad restarts; after the restart confirm Developer Mode.

Later installs also work over Wi-Fi when "Connect via network" is enabled
for the iPad in Devices and Simulators (the iPad must be unlocked).

### Step 2: Add your Apple account to Xcode (once)

Xcode → Settings → Accounts → **+** → Apple Account. Your account gets a
"Personal Team". Xcode creates a signing certificate ("Apple Development:
…") for it the first time it signs an app (step 3).

### Step 3: Get a provisioning profile (once, renewed by Xcode)

The build signs the app outside Xcode, but the profile that allows it to
run on your iPad comes from Xcode. Xcode makes one for any app it builds
for the device, so build an empty app once with the same bundle id:

1. Choose a bundle id prefix that is unique to you, e.g. `com.yourname`.
   The app id becomes `<prefix>.keeperfx` (`com.yourname.keeperfx`).
2. Xcode → File → New → Project → iOS → **App**. Product Name `keeperfx`,
   Team: your Personal Team, Organization Identifier: your prefix. Check
   that the shown bundle identifier is `<prefix>.keeperfx`.
3. Select your iPad as the run destination at the top of the window and
   press **Run** (⌘R). The empty app starts on the iPad. (If the iPad says
   the developer is not trusted, see step 6.)

The profile is now in `~/Library/Developer/Xcode/UserData/Provisioning Profiles/`.
The empty app can be deleted from the iPad; the Xcode project can be
deleted too, but keep it if you want to renew the profile later by pressing
Run again (free profiles expire after 7 days).

### Step 4: Build

Same as for the simulator, but for the device (`iphoneos`) and with your
prefix:

```bash
cmake -S . -B out/ios-dev -G Ninja \
    -DCMAKE_SYSTEM_NAME=iOS \
    -DCMAKE_OSX_SYSROOT=iphoneos \
    -DCMAKE_OSX_ARCHITECTURES=arm64 \
    -DCMAKE_OSX_DEPLOYMENT_TARGET=16.0 \
    -DCMAKE_BUILD_TYPE=RelWithDebInfo \
    -DKFX_IOS_BUNDLE_PREFIX=com.yourname
cmake --build out/ios-dev --target keeperfx
```

### Step 5: Sign, install, copy the game data and start

With the iPad connected and unlocked:

```bash
build/ios/device-run.sh out/ios-dev ~/Games/keeperfx
```

The script

- finds the newest provisioning profile for the app's bundle id and the
  matching certificate in your keychain (`KFX_PROFILE=<file>` and
  `KFX_SIGN_IDENTITY=<name or SHA-1>` choose others),
- signs a copy of the app with it, installs it on the connected iPad (or on
  the device given as the third argument, see `xcrun devicectl list devices`),
- copies the game folder into the app's Documents folder (about 650 MB;
  desktop executables and logs are left out),
- starts the game. Game options go after `--`, as for the simulator.

The data only needs to be copied once. Later installs (a new build, or a
renewal after 7 days) skip it with an empty game folder argument:

```bash
build/ios/device-run.sh out/ios-dev ""
```

Copying the data again overwrites the files on the iPad with the ones from
the game folder, including `keeperfx.cfg`; saves and other files that are
only on the iPad stay.

Instead of the script the data can also be copied with the Finder: select
the iPad in the sidebar → **Files** → drag the *contents* of the game folder
onto **keeperfx**.

### Step 6: Trust the developer (once)

The first start may fail with "Untrusted Developer". On the iPad: Settings →
General → **VPN & Device Management** → your Apple account → **Trust**. Then
tap the KeeperFX icon (or run the script again).

### Step 7: Every 7 days

When the free signature expires the app no longer starts. Renew the profile
(open the empty Xcode project from step 3 and press Run) and install again
with `build/ios/device-run.sh out/ios-dev ""`. The game data, saves and
settings stay on the iPad.

### Doing it by hand

What the script does, for reference (`<…>` are your values):

```bash
security find-identity -v -p codesigning          # the "Apple Development" identity
security cms -D -i <profile>.mobileprovision      # shows TeamIdentifier and the app id
cp -R out/ios-dev/keeperfx.app /tmp/ && cd /tmp
cp <profile>.mobileprovision keeperfx.app/embedded.mobileprovision
# entitlements.plist: application-identifier = <TEAMID>.<prefix>.keeperfx,
# com.apple.developer.team-identifier = <TEAMID>, get-task-allow = true
codesign --force --sign <identity> --entitlements entitlements.plist keeperfx.app
xcrun devicectl device install app --device <device> keeperfx.app
xcrun devicectl device copy to --device <device> --domain-type appDataContainer \
    --domain-identifier <prefix>.keeperfx --source <game folder>/. --destination Documents
xcrun devicectl device process launch --device <device> <prefix>.keeperfx
```

## Touch

KeeperFX was made for a mouse and a keyboard. On a touch screen the fingers
stand in for the mouse buttons, two-finger gestures move the camera, and
on-screen buttons stand in for the few keys that are needed. A mouse, a
trackpad, an Apple Pencil or a keyboard keep working as usual and can be
mixed with touches; the on-screen buttons hide when a key is pressed or a
mouse moves, and come back with the next touch. Moving the cursor to a
screen edge pans the camera only while a mouse or trackpad is used: after a
touch the cursor stays where the finger left it.

### Fingers as mouse buttons

The game cursor jumps to the first finger that touches the screen.

| Gesture | Mouse |
|---|---|
| Tap | left click |
| Touch and move | on the dungeon view: move the map, or after holding still tag an area (see [Camera](#camera)); elsewhere (menus, sliders, the side panel): left button held while moving |
| Two fingers tap together | right click (at the first finger) |
| Keep one finger on the target, tap anywhere with another finger | right click on the target; tap again for another right click (e.g. slap repeatedly) |
| Keep one finger on the target and another finger down for a moment | right button held |
| Keep the second finger still, move the first one | right drag |
| Second finger during a left drag | the left button is released and the right one pressed |

### Camera

On the dungeon view (not on the side panel or a menu window):

| Gesture | Action |
|---|---|
| Move one finger | move the map (it follows the finger); lifting it does not click |
| Hold one finger still for a moment, then move it | left button held: tag an area to dig, or drag a room |
| Move one finger while a room, trap or door is chosen, or while selling | left button held at once: size the room, place or sell along the way (the map does not move) |
| Pinch / spread | zoom out / in |
| Twist two fingers | rotate the view around the fingers |

A finger that starts moving at once moves the map; one that stays still for
about 0.3 s presses the left button there (the tile under it is tagged) and
then drags with it. Two fingers do not move the map. A two-finger touch does one thing until the
fingers lift: the first few millimetres of pinching or twisting decide
whether it zooms or rotates, so zooming never turns the view. During a pinch or twist the
cursor sits between the fingers, and the view zooms and turns around that
point. A second finger that comes down while one finger moves the map can zoom or
rotate; it never clicks.

The other two-finger touches stay as above: both fingers tap for a right
click, and if the second finger stays still the right button is held (after
about 0.3 s, or as soon as the first finger moves). The first finger presses
the left button only when it lifts, so a second finger can still turn the
touch into a right click or a two-finger gesture. A mouse, a trackpad or an
Apple Pencil keep working as usual.

In the simulator, ⌥-drag pinches and twists, ⌥⇧-drag moves two fingers
together.

### Playing a level

| To | Do |
|---|---|
| Dig | tap a rock tile, or hold a finger on one and then drag over several (tags them) |
| Undo a dig tag | tap the tagged tile again |
| Pick up a creature or gold | tap it (the Hand takes it) |
| Drop what the Hand holds | right click: tap with two fingers, or keep one finger on the spot and tap with another |
| Slap | right click on the creature; tap the second finger again to slap again |
| Build a room, cast a spell, place a trap or door | choose it in the side panel, then tap (or drag for rooms) in the dungeon |
| Stop building / casting | tap the chosen button in the side panel again, or right click |
| Go to the next room / trap / door of a kind | double tap its button in the side panel |
| Battle window: go to a creature / pick it up | tap it / tap it again quickly (with a spell chosen, a tap casts it on the creature) |
| Possess a creature | choose the **Possess** spell in the side panel, then tap the creature |
| Open a map (e.g. the overview) | the map buttons at the top of the side panel |
| Game menu (options, save, load) | the menu button at the top of the side panel; a tap outside the window closes it |
| Finish the level after winning or losing | the **Finish Level** button in the top right corner |

In the side panel, touching the chosen room, spell, trap, door or the sell
button again cancels it (with a mouse that is the right button). A quick
double tap on a room, spell, trap or door button does what the right button
does there: the view moves to the next one of that kind. While touches are
used the pointer is not shown over the side panel.

Querying a creature with the Hand (Q held while clicking) still needs a
keyboard; possessing works through the Possess spell instead of Shift.

### Possessing a creature

While possessing a creature the screen works like a first-person game:

| Touch | Action |
|---|---|
| Finger on the right half, then move it | joystick: walk (the movement keys); shown faintly in the bottom right corner while not used |
| Drag on the left half | look around (like moving the mouse); this pad is shown faintly at the bottom left, next to the panel |
| Tap on the left half | attack (left click) |
| Hold a finger still on the left half | keep attacking; it can also move to aim |
| **Ascend** / **Descend** buttons on the right edge (flying creatures) | fly up / down |
| **Exit** button | leave the creature |

Touches on the creature panel work as usual (a tap on an ability chooses
it, like its number key; they do not attack), except that two fingers do not
give a right click there (it would leave the creature by accident): only the
**Exit** button leaves the creature. The joystick and the buttons can be
used together with looking around. The pointer is not shown.

### Menus, campaign map and other screens

| Screen | Touch |
|---|---|
| Menus | tap the buttons; scroll lists with their arrows |
| Message window (events, objectives) | drag a finger over the text to scroll it |
| Campaign map | drag a finger to scroll the map; tap a flag to choose the level (a drag never starts one); the **Back** button in the top right corner goes back to the campaign list. The pointer is hidden. |
| Level description and other screens with a continue button | tap |
| Torture screen | tap to torture; the **Finish Level** button leaves it |
| Text entry (e.g. a name for the high score table) | the on-screen keyboard opens; if it was hidden, touching the screen brings it back |
| Leaving the game | there is no Quit button; close the app from the app switcher |

### On-screen buttons

| Button | Where | Shown | Same as |
|---|---|---|---|
| **Finish Level** | top right | after a level is won or lost, and on the torture screen | Space |
| **Exit** | top right | while possessing a creature | right mouse button |
| **Ascend** / **Descend** | right edge | while possessing a flying creature | the ascend / descend keys |
| **Back** | top right | on the campaign map | Esc |
| **Heart** / **Pause** | side panel, below the room and spell buttons | while playing a level | H / P |

What the buttons do in the game, and which actions still need a keyboard,
is listed in [Mouse actions](mouse-actions.md).

## Troubleshooting

- **`No provisioning profile for <id>`** from `device-run.sh` — build the
  empty Xcode app with exactly that bundle id (step 3). The id is
  `<KFX_IOS_BUNDLE_PREFIX>.keeperfx`.
- **"Untrusted Developer"** on the iPad — see step 6.
- **The app icon is there but the app does not open** — the 7-day free
  signature has expired, see step 7.
- **`Developer Mode disabled`** — see step 1.
- **The device is not found** — unlock the iPad and keep it on the cable, or
  give its name as the third argument of `device-run.sh`.

- **`Required /fxdata/cat.zip is missing` and `font12.fxfont`/`font16.fxfont`
  errors in the log** — the same known gap as on
  [macOS](macos.md#troubleshooting): these files are not in the release or
  alpha patch data. The game runs without them.
- **The configure step fails to download** — the dependency sources come
  from GitHub; check the network, then delete `out/ios-sim` and configure
  again.
- **The app starts and quits at once** — look at `keeperfx.log` in Documents;
  if there is no log, check the simulator's console:
  `xcrun simctl launch --console-pty booted io.github.keeperfx.keeperfx`.

## Notes for developers

- App icon: `build/ios/Assets.xcassets` (1024 px, made from
  `res/keeperfx_icon512-24bpp.png` on an opaque background) is compiled into
  each bundle by `actool` after linking.
- CMake: `CMAKE_SYSTEM_NAME=iOS` sets `KFX_MOBILE`. `Dependencies.cmake`
  then hands over to `DependenciesMobile.cmake`, which builds everything from
  source through `SourceDeps.cmake` (shared with macOS for enet6, centijson
  and astronomy). Host packages (Homebrew) are kept out of the cross build.
  Android is meant to reuse the same mobile path.
- Platform code: `src/kfx/platform/PlatformIOS.cpp`. Its `main` is turned
  into `SDL_main` by `<SDL3/SDL_main.h>`. It changes to the Documents folder
  and passes `./keeperfx` as `argv[0]`, so the game's runtime directory is
  the data folder rather than the read-only app bundle.
- App bundle: `build/ios/Info.plist.in` (landscape, full screen, launch
  screen for native resolution, file sharing for Documents, indirect pointer
  input). The bundle id prefix is the `KFX_IOS_BUNDLE_PREFIX` cache variable.
- Movies: `kfx_source_ffmpeg_minimal()` in `SourceDeps.cmake` builds FFmpeg
  (same version as Homebrew's) with its own `configure`, with only the file
  protocol, the Smacker demuxer and decoders and libswresample; no assembly,
  nothing autodetected, LGPL components only. Mods with movies in other
  formats need more decoders enabled there.
- The app path inside the simulator is longer than the classic 144-byte
  `DISKPATH_SIZE`; the error log buffer uses `OS_ABSPATH_SIZE` for that reason.
- Touch: `src/kfx/input/TouchMouse.cpp` is the gesture state machine (no
  SDL dependency; tests in `tests/touch`, `-DKFX_TOUCH_TESTS=ON` + `ctest`).
  Its camera deltas go to `src/kfx/input/CameraGesture.cpp`, shared with the
  macOS trackpad gestures (see [macOS notes](macos.md#notes-for-developers)).
  `src/bflib_inputctrl.cpp` feeds it the `SDL_EVENT_FINGER_*` events and
  moves the cursor to the finger itself; SDL's touch-to-mouse events are
  ignored on iOS (only the left button, and no relative motion
  for the first touch, so the cursor would not follow the finger).
- Device builds are signed after the build by `build/ios/device-run.sh`
  rather than by CMake, so the build itself needs no Apple account and the
  same build directory can be installed by anyone with a profile for its
  bundle id.
- Not done yet: a full on-screen keyboard for the game's key bindings, data
  import inside the app, a GPU renderer (OpenGL ES / Metal).
