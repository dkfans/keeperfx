# KeeperFX on macOS

> **Status: experimental.** Building and running work on Apple Silicon
> (tested on macOS 26, M5): intro, menus, OpenGL and software renderers,
> sound and music. Gameplay and multiplayer with other platforms still need
> wider testing — please report problems with `keeperfx.log` attached.

KeeperFX is not distributed through the Mac App Store. You build it yourself
from source and run it with your own copy of the original Dungeon Keeper files.

Supported: Apple Silicon (arm64) Macs, macOS 14 or newer. Intel Macs should
work the same way but are not tested.

## 1. Install the build tools

1. **Xcode Command Line Tools** (compiler, git):

   ```bash
   xcode-select --install
   ```

   A full Xcode install also works.

2. **Homebrew** — follow https://brew.sh if `brew --version` does not work.

3. **Libraries and build tools:**

   ```bash
   brew install cmake ninja pkgconf git \
       sdl3 sdl3_image ffmpeg openal-soft luajit libspng minizip zlib \
       miniupnpc libnatpmp openssl@3 zstd curl
   ```

   | Package | Used for |
   |---|---|
   | `cmake`, `ninja`, `pkgconf` | build system |
   | `sdl3`, `sdl3_image` | window, input, OpenGL context, image loading |
   | `ffmpeg` | audio/video decoding |
   | `openal-soft` | 3D sound (Apple's built-in OpenAL is deprecated and lacks extensions the game needs) |
   | `luajit` | Lua scripting of maps and campaigns |
   | `libspng`, `zlib`, `minizip` | PNG, compression, zip archives |
   | `miniupnpc`, `libnatpmp` | automatic port forwarding for multiplayer |
   | `openssl@3`, `zstd`, `curl` | networking (libcurl dependencies) |

   Astronomy, centijson and ENet6 are not in Homebrew; CMake downloads them
   (pinned versions, checked by SHA256) and compiles them as part of the build.

4. **Keg-only packages.** `openal-soft`, `zlib` and `curl` are "keg-only" in
   Homebrew: installed but not linked into `/opt/homebrew`, so pkg-config does
   not see them by default. CMake adds their paths automatically when `brew`
   is on your `PATH`; nothing to do. To check them manually, export the paths
   first:

   ```bash
   export PKG_CONFIG_PATH="$(brew --prefix openal-soft)/lib/pkgconfig:$(brew --prefix zlib)/lib/pkgconfig:$(brew --prefix curl)/lib/pkgconfig:$PKG_CONFIG_PATH"
   ```

   and check that everything is found:

   ```bash
   for m in sdl3 sdl3-image libavformat libavcodec libswresample libavutil \
            openal luajit spng minizip zlib miniupnpc libcurl; do
       printf "%-14s %s\n" "$m" "$(pkg-config --modversion $m 2>&1 | head -1)"
   done
   ```

   Every line must show a version number. (`libnatpmp` has no pkg-config file;
   that is expected.)

## 2. Get the source

```bash
git clone https://github.com/dkfans/keeperfx.git
cd keeperfx
```

## 3. Build

```bash
cmake -S . -B out -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build out --target keeperfx keeperfx_hvlog
```

The first configure downloads ENet6, centijson and Astronomy (internet access
needed once). The results are `out/keeperfx` and `out/keeperfx_hvlog` (the
heavy-logging variant used for bug reports).

The linker prints many `alignment ... is too small` / `pointer not aligned`
warnings: the game uses byte-packed data tables, and they are expected.

Do not build in the source root; CMake refuses it. Delete `out/` to start
over from scratch.

## 4. Prepare the game folder

The executable needs a folder with the KeeperFX game data plus the original
Dungeon Keeper files. The game data is identical on every platform.

1. **KeeperFX data.** Download the latest complete release (the Windows
   `.7z`/`.zip` archive is fine, the data inside is the same) from
   [keeperfx.net](https://keeperfx.net) or the
   [GitHub releases](https://github.com/dkfans/keeperfx/releases) and unpack
   it, for example to `~/Games/keeperfx`. To unpack `.7z`:
   `brew install sevenzip && 7zz x keeperfx-*.7z -o"$HOME/Games/keeperfx"`.
   The Windows `.exe`/`.dll` files in it are not needed on macOS.

   **Building from `master`?** The source moves ahead of the last release and
   may need newer data files (configs, campaigns). Overlay the data from the
   latest *alpha patch* built from the same commit: on GitHub, open the
   [`build-alpha-patch` workflow runs](https://github.com/dkfans/keeperfx/actions),
   pick the run for your commit and download the `keeperfx-<ver>-Alpha-patch`
   artifact (needs a GitHub login), or with the GitHub CLI:

   ```bash
   gh run download <run-id> -R dkfans/keeperfx -n keeperfx-<ver>-Alpha-patch -D alpha
   rsync -a --exclude '*.exe' --exclude '*.map' --exclude '*.dll' alpha/ ~/Games/keeperfx/
   ```

2. **Original Dungeon Keeper files.** Copy the files listed in
   [files_required_from_original_dk.txt](files_required_from_original_dk.txt)
   (`data/*.dat|pal|col` and `sound/*.sbk`) into the same folders of the
   KeeperFX install. File name case does not matter. Where to get them:

   - **GOG:** download the *offline installer* for Windows from your GOG
     library and unpack it without Windows:
     ```bash
     brew install innoextract
     innoextract -d ~/dk-gog setup_dungeon_keeper_gold_*.exe
     ```
     The files are under `~/dk-gog` (look for `DATA/` and `SOUND/`, possibly
     inside a `game.gog`/`.ins` disc image — see the KeeperFX wiki if so).
   - **CD:** copy `KEEPER/DATA` and `KEEPER/SOUND` from the disc.
   - **CD image (`.bin`/`.cue`, e.g. Dungeon Keeper Gold):** split the image
     into a data track and audio tracks, then extract the data folders from
     the ISO (tested with a DK Gold image):
     ```bash
     brew install bchunk sevenzip
     bchunk -w DKGOLD.bin DKGOLD.cue track     # track01.iso + track02..07.wav
     7zz x -oiso track01.iso "Keeper/data/*" "Keeper/sound/*"
     ```
     The required files are in `iso/Keeper/data` and `iso/Keeper/sound`.
     If the image comes in a `.rar` archive, unpack it with
     `brew install unar && unar archive.rar` (Homebrew's 7-Zip has no RAR support).

   **Music (optional).** The original soundtrack is the CD audio tracks 2–7.
   KeeperFX plays files from the `music/` folder in name order, the first file
   being CD track 2. With the `.wav` files from `bchunk` above:

   ```bash
   mkdir -p ~/Games/keeperfx/music
   for n in 02 03 04 05 06 07; do
       ffmpeg -i track$n.wav -c:a flac ~/Games/keeperfx/music/keeper$n.flac
   done
   ```

   FLAC is lossless and preferred by the game; `.wav`, `.ogg` and `.mp3` work
   too. (Homebrew's `ffmpeg` cannot encode `.ogg`, hence FLAC.)
   - **Steam / EA:** install on any Windows PC (or download the Windows depot
     with SteamCMD) and copy the files from the install folder.

3. **Copy in the macOS executable** you built:

   ```bash
   cp out/keeperfx out/keeperfx_hvlog ~/Games/keeperfx/
   ```

## 5. Run

```bash
cd ~/Games/keeperfx && ./keeperfx
```

The game runs from its game folder: started from another directory (or from
Finder) without a `keeperfx.cfg` there, it switches to the folder of the
executable, unless `-config` names a config file. Command line options are the
same as on other platforms, see
[Command Line Options](https://github.com/dkfans/keeperfx/wiki/Command-Line-Options).
The game writes `keeperfx.log`, saves (`save/`), screenshots (`scrshots/`)
and replays (`replays/`) in the game folder; only the renderer preferences
(`renderer_prefs.ini`) go to `~/Library/Application Support/keeperfx/keeperfx/`.

- **Renderer:** `RENDERER=OPENGL` in `keeperfx.cfg` uses OpenGL 4.1 (provided
  by macOS on top of Metal); `RENDERER=SOFTWARE` uses the original CPU
  renderer. Both work.
- **Right click on a trackpad:** click with two fingers (or enable
  *Secondary click* in System Settings → Trackpad). Ctrl+click is not a right
  click: the game uses Ctrl with the left button itself.
- **Replay rewind is not available.** It relies on kernel memory tracking,
  which KeeperFX implements only for Windows and Linux; on macOS the log says
  `Kernel memory tracking is unavailable; replay rewind disabled`. Replays
  themselves play normally.
- **Trackpad camera:** in the dungeon view, scroll with two fingers to move
  the map (it follows the fingers), pinch to zoom, and twist two fingers to
  rotate the view around the point under the cursor. In menus and lists two
  fingers scroll as usual. A mouse wheel keeps zooming.
- **First start:** `keeperfx.log` reports that `data/tables.dat`,
  `data/alpha.col` and `data/colours.col` could not be read. The game computes
  these tables and saves them; the messages do not appear again.

### Running a build you received from someone else

macOS blocks unsigned programs downloaded from the internet ("cannot be
opened because the developer cannot be verified"). If you trust the source,
remove the quarantine flag once:

```bash
xattr -dr com.apple.quarantine ~/Games/keeperfx
```

Builds you compiled yourself are not affected.

## Troubleshooting

- **`Package 'openal' not found` / `zlib` / `libcurl` not found** — `brew` is
  not on `PATH` when running CMake, so the keg-only paths are not added; fix
  `PATH` or export `PKG_CONFIG_PATH` as in step 1.4.
- **`Unsupported platform`** during configure — your checkout does not yet
  contain the macOS port.
- **Black screen or "OpenGL could not start"** — macOS supports OpenGL up to
  4.1; if the context cannot be created the game falls back to the software
  renderer automatically. If the window stays black with `RENDERER=OPENGL`,
  set `RENDERER=SOFTWARE` in `keeperfx.cfg` and report it with
  `keeperfx.log` attached.
- **Game exits right after start** — read `keeperfx.log`; most often original
  DK files are missing from `data/` or `sound/`.
- **Multiplayer with Windows/Linux players** — the simulation must be
  bit-identical across platforms. Cross-platform play from Apple Silicon is
  not verified yet; report desyncs with logs.
- **`Required /fxdata/cat.zip is missing` / `firefly.zip` / `font12.fxfont`**
  — assets added to `master` after the last release (Heroes Journey campaign,
  Unicode fonts). They are not part of the alpha patch; the official launcher
  installs them. The game runs without them; that campaign and some
  non-Latin text may not display correctly.

## Notes for developers

- Platform layer: `src/kfx/platform/PlatformMacOS.cpp` (POSIX + SDL3, modelled
  on `PlatformLinux`); each platform compiles exactly one `Platform<Name>.cpp`.
- Dependencies (`build/cmake/modules/Dependencies.cmake`, `if(APPLE)`):
  Homebrew via pkg-config; ENet6, centijson and Astronomy built from source
  (`SourceDeps.cmake`, shared with the [iPad build](ipados.md)).
- Linking uses `-Wl,-no_fixup_chains`: `#pragma pack(1)` GUI tables hold
  unaligned pointers, which Apple's chained fixups reject.
- `kfx_rewindable` variables live in the Mach-O section `__DATA,kfx_rwd`
  (replay rewind still needs a Darwin backend in `kernel_memtracker.c`).
- OpenGL: the renderer swaps on its own thread. On macOS the default
  framebuffer must be bound at swap time and SDL must update the
  `NSOpenGLContext` asynchronously (`SDL_HINT_MAC_OPENGL_ASYNC_DISPATCH`),
  otherwise the window stays black.
- Trackpad gestures: `src/bflib_inputctrl.cpp` tells a trackpad from a mouse
  by its events (precise scrolling gives fractional wheel values; only
  trackpads send pinch events) and feeds `src/kfx/input/CameraGesture.cpp`,
  which turns them into camera moves (`pan_local_camera()` /
  `turn_local_camera()` in `local_camera.c`, zoom through the usual zoom
  packets). SDL does not forward the rotate gesture, so
  `src/kfx/platform/PlatformMacOSGestures.mm` collects it with an `NSEvent`
  monitor. The camera is local view state only, so gestures do not affect
  multiplayer synchronisation.
- CI: `.github/workflows/build-macos.yml` (build + save format tests on
  `macos-15`); `.github/workflows/save-tests.yml` also writes and reads sample
  saves on macOS arm64 and x86_64 and compares them with the other platforms.
