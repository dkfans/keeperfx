#include "pre_inc.h"
#include "kfx/display/DisplaySettings.h"
#include "kfx/display/DisplayLog.h"
#include <cstdio>
#include <cstring>
#include <strings.h>
#include <vector>
#include "post_inc.h"

namespace {
struct Size { int32_t w, h; };                       // 0x0 = desktop
struct Settings {
    enum DisplayWindowKind kind = DWK_Borderless;
    bool kind_set = false;
    std::vector<Size> list;
    bool list_set = false;
    int32_t monitor = 0;
    int32_t pos = 0;
    std::vector<Size> legacy_list;
    enum DisplayWindowKind legacy_kind = DWK_Borderless;
    bool legacy_seen = false;
    bool frontend_res_seen = false;
    bool finalised = false;
};
Settings s;

bool parse_size(const char *word, Size *out)
{
    if (strcasecmp(word, "DESKTOP") == 0) { *out = {0, 0}; return true; }
    int w = 0, h = 0;
    char tail = 0;
    if (sscanf(word, " %d x %d%c", &w, &h, &tail) != 2 || w <= 0 || h <= 0)
        return false;
    *out = {w, h};
    return true;
}

void finalise()
{
    if (s.finalised) return;
    s.finalised = true;
    if (!s.kind_set && !s.list_set && s.legacy_seen) {
        s.kind = s.legacy_kind;
        s.list = s.legacy_list;
        DISPLAYWARN("INGAME_RES/FRONTEND_RES are replaced by DISPLAY_MODE and RESOLUTION; using INGAME_RES this time");
    } else if (s.legacy_seen) {
        DISPLAYWARN("INGAME_RES/FRONTEND_RES are ignored because DISPLAY_MODE or RESOLUTION is set");
    } else if (s.frontend_res_seen) {
        DISPLAYWARN("FRONTEND_RES is no longer used; menus and movies share the game window");
    }
    if (s.list.empty()) s.list.push_back({0, 0});
    if (s.pos < 0 || s.pos >= (int32_t)s.list.size()) s.pos = 0;
}
}

extern "C" void DisplaySettings_Reset(void) { s = Settings(); }

extern "C" TbBool DisplaySettings_SetKindWord(const char *word)
{
    static const struct { const char *name; enum DisplayWindowKind kind; } names[] = {
        {"WINDOWED", DWK_Windowed}, {"BORDERLESS", DWK_Borderless},
        {"FULLSCREEN", DWK_Fullscreen}, {"SPAN_ALL", DWK_SpanAll}};
    for (const auto &n : names)
        if (strcasecmp(word, n.name) == 0) { s.kind = n.kind; s.kind_set = true; return 1; }
    return 0;
}

extern "C" void DisplaySettings_ClearResolutions(void) { s.list.clear(); s.list_set = true; }

extern "C" TbBool DisplaySettings_AddResolutionWord(const char *word)
{
    Size sz;
    if (!parse_size(word, &sz)) { DISPLAYWARN("Skipping resolution \"%s\": expected DESKTOP or WxH", word); return 0; }
    s.list.push_back(sz);
    s.list_set = true;
    return 1;
}

extern "C" void DisplaySettings_SetMonitor(int32_t index) { s.monitor = index < 0 ? 0 : index; }

extern "C" void DisplaySettings_ClearLegacyModes(void)
{
    s.legacy_list.clear();
    s.legacy_kind = DWK_Borderless;
    s.legacy_seen = false;
}

/** One INGAME_RES token: WxHxBPP fullscreen, WxHwBPP windowed, DESKTOP/DESKTOP_FULL borderless, ALL span. */
extern "C" TbBool DisplaySettings_AddLegacyModeWord(const char *word)
{
    enum DisplayWindowKind kind;
    Size sz = {0, 0};
    int w = 0, h = 0, bpp = 0;
    if (strncasecmp(word, "ALL", 3) == 0)               kind = DWK_SpanAll;
    else if (strncasecmp(word, "DESKTOP", 7) == 0)      kind = DWK_Borderless;   // covers DESKTOP_FULL
    else if (sscanf(word, " %d x %d x %d", &w, &h, &bpp) == 3) { kind = DWK_Fullscreen; sz = {w, h}; }
    else if (sscanf(word, " %d x %d w %d", &w, &h, &bpp) == 3) { kind = DWK_Windowed;   sz = {w, h}; }
    else { DISPLAYWARN("Skipping INGAME_RES entry \"%s\"", word); return 0; }
    if (!s.legacy_seen) s.legacy_kind = kind;
    s.legacy_seen = true;
    s.legacy_list.push_back(sz);
    return 1;
}

extern "C" void DisplaySettings_NoteLegacyFrontendRes(void) { s.frontend_res_seen = true; }
extern "C" void DisplaySettings_SetListPosition(int32_t pos) { s.pos = pos; }

extern "C" int32_t DisplaySettings_ListCount(void) { finalise(); return (int32_t)s.list.size(); }
extern "C" int32_t DisplaySettings_ListPosition(void) { finalise(); return s.pos; }
extern "C" enum DisplayWindowKind DisplaySettings_Kind(void) { finalise(); return s.kind; }

extern "C" struct DisplayRequest DisplaySettings_RequestAt(int32_t pos)
{
    finalise();
    const Size &sz = s.list[(size_t)pos % s.list.size()];
    struct DisplayRequest r;
    r.kind = s.kind;
    r.width = sz.w;
    r.height = sz.h;
    r.display = s.monitor;
    return r;
}
