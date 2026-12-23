#include "pre_inc.h"
#include "kfx/platform/PlatformMacOS.h"
#include "kfx/platform/FileFind.h"
#include "platform.h" // kfxmain
#include "bflib_fileio.h"
#include "config.h" // keeper_runtime_directory (GetUserPrefDir() SDL-less fallback)
#include <SDL3/SDL.h>
#include <cstdlib>
#include <cctype>
#include <cstring>
#include <climits>
#include <cstdio>
#include <strings.h>
#include <algorithm>
#include <memory>
#include <string>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/utsname.h>
#include <dirent.h>
#include <fnmatch.h>
#include <unistd.h>
#include "kfx/platform/PlatformMacOSGestures.h"
#include "post_inc.h"

static bool filespec_is_pattern(const char* filespec)
{
    return strchr(filespec, '*') != nullptr;
}

static std::string directory_from_filespec(const char* filespec)
{
    const auto sep = strrchr(filespec, '/');
    if (sep && sep != filespec) {
        return std::string(filespec, sep - filespec);
    }
    return ".";
}

const char* PlatformMacOS::GetOSVersion() const
{
    static char version[128] = {};
    if (version[0] == '\0') {
        struct utsname u;
        if (uname(&u) == 0) {
            snprintf(version, sizeof(version), "macOS (Darwin %s, %s)", u.release, u.machine);
        } else {
            snprintf(version, sizeof(version), "macOS");
        }
    }
    return version;
}
const void* PlatformMacOS::GetImageBase() const { return nullptr; }
const char* PlatformMacOS::GetWineVersion() const { return nullptr; } // running native
const char* PlatformMacOS::GetWineHost() const { return nullptr; }    // running native

const char* PlatformMacOS::GetUserPrefDir()
{
    // ~/Library/Application Support/keeperfx/keeperfx
    static char pref_path[1024] = {};
    if (pref_path[0] != '\0')
        return pref_path;
    char* sdl_path = SDL_GetPrefPath("keeperfx", "keeperfx");
    if (sdl_path)
    {
        snprintf(pref_path, sizeof(pref_path), "%s", sdl_path);
        size_t len = strlen(pref_path);
        if (len > 0 && pref_path[len - 1] == '/')
            pref_path[len - 1] = '\0';
        SDL_free(sdl_path);
    }
    else
    {
        snprintf(pref_path, sizeof(pref_path), "%s", keeper_runtime_directory);
    }
    return pref_path;
}

TbFileFind* PlatformMacOS::FileFindFirst(const char* filespec, TbFileEntry* entry)
{
    try {
        auto ff = std::make_unique<TbFileFind>();
        bool is_pattern = filespec_is_pattern(filespec);
        std::string path = is_pattern ? directory_from_filespec(filespec) : filespec;
        DIR* handle = opendir(path.c_str());
        if (handle) {
            while (auto de = readdir(handle)) {
                if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0) {
                    continue;
                }
                const std::string file_path = path + "/" + de->d_name;
                if (is_pattern && fnmatch(filespec, file_path.c_str(), FNM_PATHNAME | FNM_CASEFOLD) != 0) {
                    continue;
                }
                struct stat sb;
                if (stat(file_path.c_str(), &sb) < 0 || !S_ISREG(sb.st_mode)) {
                    continue;
                }
                std::string key = de->d_name;
                for (size_t i = 0; i < key.size(); i++) {
                    key[i] = (char)tolower((unsigned char)key[i]);
                }
                ff->names.emplace_back(key, de->d_name);
            }
            closedir(handle);
        }
        if (!ff->names.empty()) {
            std::sort(ff->names.begin(), ff->names.end());
            entry->Filename = ff->names[0].second.c_str();
            return ff.release();
        }
    } catch (...) {}
    return nullptr;
}

bool PlatformMacOS::VideoInit()
{
    // The OpenGL renderer swaps buffers on its own thread. SDL then updates the
    // NSOpenGLContext on the main thread; doing that synchronously stalls the
    // presentation after the first frame (black window). Dispatch it async.
    SDL_SetHint(SDL_HINT_MAC_OPENGL_ASYNC_DISPATCH, "1");
    if (!SDL_Init(SDL_INIT_VIDEO))
        return false;
    atexit(SDL_Quit);
    // Trackpad rotation for the camera; SDL does not forward it.
    macos_gestures_install();
    return true;
}

void   PlatformMacOS::SetRedbookVolume(SoundVolume) {}
TbBool PlatformMacOS::PlayRedbookTrack(int) { return false; }
void   PlatformMacOS::PauseRedbookTrack() {}
void   PlatformMacOS::ResumeRedbookTrack() {}
void   PlatformMacOS::StopRedbookTrack() {}

int  PlatformMacOS::InitSteam() { return -1; }
void PlatformMacOS::ShutdownSteam() {}

/******************************************************************************/
// Process entry point.

/** True if the command line names a config file (-config / /config). */
static bool has_config_option(int argc, char *argv[])
{
    for (int i = 1; i < argc; i++) {
        const char* arg = argv[i];
        if ((arg[0] == '-' || arg[0] == '/') && strcasecmp(arg + 1, "config") == 0)
            return true;
    }
    return false;
}

int main(int argc, char *argv[])
{
    // Started from Finder (or an .app bundle) the working directory is "/".
    // The game expects to run from its data folder, so if keeperfx.cfg is not
    // in the current directory, switch to the directory of the executable.
    // An explicit -config path is relative to the launch directory, so it
    // keeps the current directory.
    static char exe_path[PATH_MAX];
    if ((argc > 0) && (access("keeperfx.cfg", F_OK) != 0) && !has_config_option(argc, argv)) {
        const char* base = SDL_GetBasePath();
        if (base && base[0] != '\0' && chdir(base) == 0) {
            // The game takes its runtime directory from argv[0]; a relative
            // path would now point below the new working directory.
            const char* name = strrchr(argv[0], '/');
            snprintf(exe_path, sizeof(exe_path), "./%s", name ? name + 1 : argv[0]);
            argv[0] = exe_path;
        }
    }
    return kfxmain(argc, argv);
}
