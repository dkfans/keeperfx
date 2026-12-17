#include "pre_inc.h"
#include "kfx/platform/PlatformIOS.h"
#include "kfx/platform/FileFind.h"
#include "platform.h" // kfxmain
#include "bflib_fileio.h"
#include "config.h" // keeper_runtime_directory (GetUserPrefDir() SDL-less fallback)
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <cstdlib>
#include <cctype>
#include <cstring>
#include <algorithm>
#include <memory>
#include <string>
#include <vector>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/utsname.h>
#include <dirent.h>
#include <fnmatch.h>
#include <unistd.h>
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

const char* PlatformIOS::GetOSVersion() const
{
    static char version[128] = {};
    if (version[0] == '\0') {
        struct utsname u;
        if (uname(&u) == 0) {
            snprintf(version, sizeof(version), "iOS (Darwin %s, %s)", u.release, u.machine);
        } else {
            snprintf(version, sizeof(version), "iOS");
        }
    }
    return version;
}
const void* PlatformIOS::GetImageBase() const { return nullptr; }
const char* PlatformIOS::GetWineVersion() const { return nullptr; } // running native
const char* PlatformIOS::GetWineHost() const { return nullptr; }    // running native

const char* PlatformIOS::GetUserPrefDir()
{
    // <app container>/Library/Application Support/keeperfx/keeperfx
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

TbFileFind* PlatformIOS::FileFindFirst(const char* filespec, TbFileEntry* entry)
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

bool PlatformIOS::VideoInit()
{
    if (!SDL_Init(SDL_INIT_VIDEO))
        return false;
    atexit(SDL_Quit);
    return true;
}

void   PlatformIOS::SetRedbookVolume(SoundVolume) {}
TbBool PlatformIOS::PlayRedbookTrack(int) { return false; }
void   PlatformIOS::PauseRedbookTrack() {}
void   PlatformIOS::ResumeRedbookTrack() {}
void   PlatformIOS::StopRedbookTrack() {}

int  PlatformIOS::InitSteam() { return -1; }
void PlatformIOS::ShutdownSteam() {}

/******************************************************************************/
// Process entry point. <SDL3/SDL_main.h> turns this into SDL_main, which SDL
// calls from inside the UIKit application once it has started.

int main(int argc, char *argv[])
{
    // The game data (KeeperFX files plus the original Dungeon Keeper files)
    // lives in the app's Documents folder: it is writable, survives app
    // updates and is reachable from the Files app (UIFileSharingEnabled).
    // The app bundle itself is read-only.
    std::string data_dir;
    const char* home = getenv("HOME");
    if (home && home[0] != '\0') {
        data_dir = std::string(home) + "/Documents";
    } else {
        const char* docs = SDL_GetUserFolder(SDL_FOLDER_DOCUMENTS);
        if (docs) {
            data_dir = docs;
        }
    }
    if (!data_dir.empty() && chdir(data_dir.c_str()) != 0) {
        // keep the current directory; the check below reports the problem
    }
    if (access("keeperfx.cfg", F_OK) != 0) {
        const std::string msg = "Game data not found.\n\n"
            "Copy a KeeperFX installation together with the original Dungeon "
            "Keeper data files into the app's Documents folder:\n" + data_dir;
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "KeeperFX", msg.c_str(), nullptr);
        return 1;
    }
    // The game takes its runtime directory from argv[0], which here is the
    // (read-only, long) path inside the app bundle. Point it at the data
    // folder instead: "./" keeps every game path relative to Documents.
    static char exe_name[] = "./keeperfx";
    std::vector<char*> args(argv, argv + argc);
    if (args.empty())
        args.push_back(exe_name);
    else
        args[0] = exe_name;
    args.push_back(nullptr);
    const int ret = kfxmain((int)args.size() - 1, args.data());
    // When main returns, SDL on iOS keeps the app running (it leaves the
    // UIKit loop going on purpose), so after Quit only a black screen would
    // stay. The game is over: end the process.
    exit(ret);
}
