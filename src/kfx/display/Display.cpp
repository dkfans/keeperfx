#include "pre_inc.h"
#include "kfx/display/Display.h"
#include "kfx/display/DisplaySettings.h"
#include "kfx/display/DisplayLog.h"
#include "config_settings.h"
#include "kfx/platform/PlatformManager.h"
#include "kfx/renderer/RendererManager.h"
#include "bflib_video.h"
#include "front_simple.h"         // engine_palette
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "post_inc.h"

namespace {
const char *kind_name(enum DisplayWindowKind kind)
{
    switch (kind) {
        case DWK_Windowed:   return "windowed";
        case DWK_Borderless: return "borderless";
        case DWK_Fullscreen: return "fullscreen";
        case DWK_SpanAll:    return "span all";
    }
    return "unknown";
}

struct Resolved { DisplayRequest req; int32_t pos_x, pos_y; unsigned int window_flags; };

// Smallest window: the original game's low resolution.
const int32_t MIN_WIDTH = 320;
const int32_t MIN_HEIGHT = 200;
// Smallest surface the menus can be drawn on.
const int32_t MENU_WIDTH = 640;
const int32_t MENU_HEIGHT = 480;

void raise_to_minimum(DisplayRequest *req)
{
    req->width = std::max<int32_t>(MIN_WIDTH, req->width);
    req->height = std::max<int32_t>(MIN_HEIGHT, req->height);
}

unsigned int flags_for(enum DisplayWindowKind kind)
{
    switch (kind) {
        case DWK_Windowed:   return 0;
        case DWK_Borderless: return KFX_WF_FULLSCREEN_DESKTOP;   // DESKTOP / DESKTOP_FULL
        case DWK_Fullscreen: return KFX_WF_FULLSCREEN_EXCLUSIVE;
        case DWK_SpanAll:    return KFX_WF_BORDERLESS;           // ALL
    }
    return 0;
}

/** Resolves a request into window state: desktop sizes, span bounds, clamps, mode check. */
bool resolve(const DisplayRequest &in, Resolved *out)
{
    Resolved r = {};
    r.req = in;
    LbDisplayCentredPos((uint16_t)in.display, &r.pos_x, &r.pos_y);
    r.window_flags = flags_for(in.kind);
    const uint32_t sdl_id = LbDisplaySdlIdFromIndex((uint16_t)in.display);
    if (in.kind == DWK_SpanAll) {
        // Union of all display bounds, as bflib_video.c did for ALL.
        int top = 0, left = 0, bottom = 0, right = 0;
        const int n = PlatformManager_GetNumVideoDisplays();
        if (n <= 0) {
            DISPLAYWARN("Can't count the monitors");
            return false;
        }
        for (int d = 0; d < n; d++) {
            int x = 0, y = 0, w = 0, h = 0;
            if (PlatformManager_GetDisplayBounds(d, &x, &y, &w, &h) != 0) {
                DISPLAYWARN("Can't read the bounds of monitor %d", d);
                return false;
            }
            left = std::min(left, x); top = std::min(top, y);
            right = std::max(right, x + w); bottom = std::max(bottom, y + h);
        }
        r.req.width = std::abs(left - right); r.req.height = std::abs(top - bottom);
        if (r.req.width == 0 || r.req.height == 0) {
            DISPLAYWARN("No monitor has a usable size for span all");
            return false;
        }
        r.pos_x = left; r.pos_y = top;
        raise_to_minimum(&r.req);
        *out = r;
        return true;
    }
    int dw = 0, dh = 0;
    const bool have_desktop = PlatformManager_GetDesktopDisplayMode((int)sdl_id, &dw, &dh) == 0;
    // A sized window doesn't need the desktop size, so the last startup fallback can't fail on it.
    const bool sized_window = in.kind == DWK_Windowed && in.width != 0 && in.height != 0;
    if (!have_desktop && !sized_window) {
        DISPLAYWARN("Can't read the desktop size of monitor %d", (int)in.display);
        return false;
    }
    if (in.kind == DWK_Borderless || in.width == 0 || in.height == 0) {
        r.req.width = dw; r.req.height = dh;
    }
    raise_to_minimum(&r.req);
    if (r.req.kind == DWK_Windowed && have_desktop) {
        r.req.width  = std::max<int32_t>(MIN_WIDTH, std::min<int32_t>(r.req.width, dw));
        r.req.height = std::max<int32_t>(MIN_HEIGHT, std::min<int32_t>(r.req.height, dh));
    }
    if (r.req.kind == DWK_Fullscreen && !PlatformManager_ForcesAllModesAvailable()) {
        int cw = 0, ch = 0;
        if (PlatformManager_GetClosestDisplayMode((int)sdl_id, r.req.width, r.req.height, &cw, &ch) == 0
            || cw != r.req.width || ch != r.req.height) {
            DISPLAYWARN("Monitor %d has no %dx%d fullscreen mode", (int)in.display, (int)r.req.width, (int)r.req.height);
            return false;
        }
    }
    *out = r;
    return true;
}

/** Applies the resolved window state: fullscreen, border, size, position, or creates the window. */
bool apply_window(const Resolved &r)
{
    if (PlatformManager_HasWindow()) {
        const unsigned int fs_mask = KFX_WF_FULLSCREEN_EXCLUSIVE | KFX_WF_FULLSCREEN_DESKTOP;
        const unsigned int cur = PlatformManager_GetWindowFlags() & fs_mask;
        const unsigned int want = r.window_flags & fs_mask;
        if (want == KFX_WF_FULLSCREEN_EXCLUSIVE) {
            if (PlatformManager_SetWindowDisplayMode(r.req.width, r.req.height) != 0) {
                DISPLAYWARN("Can't set the %dx%d video mode", (int)r.req.width, (int)r.req.height);
                return false;
            }
            PlatformManager_SetWindowSize(r.req.width, r.req.height);
        }
        if (cur != want && PlatformManager_SetWindowFullscreen(want) != 0) {
            DISPLAYWARN("Can't change the window's fullscreen state");
            return false;
        }
        PlatformManager_SetWindowBordered((r.window_flags & KFX_WF_BORDERLESS) ? 0 : 1);
        if (want == 0) {
            PlatformManager_SetWindowSize(r.req.width, r.req.height);
            PlatformManager_SetWindowPosition(r.pos_x, r.pos_y);
        }
        return true;
    }
    // The renderer's required flags (e.g. KFX_WF_OPENGL) are baked in at creation.
    const unsigned int flags = r.window_flags | RendererGetRequiredWindowFlags((RendererType)requested_renderer_type);
    if (PlatformManager_CreateWindow(lbDrawAreaTitle, r.pos_x, r.pos_y, r.req.width, r.req.height, flags) == 0) {
        DISPLAYWARN("Can't create the game window");
        return false;
    }
    // A new exclusive-fullscreen window starts as desktop fullscreen.
    if (r.window_flags & KFX_WF_FULLSCREEN_EXCLUSIVE)
        PlatformManager_SetWindowDisplayMode(r.req.width, r.req.height);
    return true;
}

/** Window size for ALT+ENTER to windowed: a RESOLUTION entry smaller than the desktop, else 3/4 of it. */
void windowed_size(DisplayRequest *req)
{
    int dw = 0, dh = 0;
    if (PlatformManager_GetDesktopDisplayMode((int)LbDisplaySdlIdFromIndex((uint16_t)req->display), &dw, &dh) != 0) {
        req->width = 640; req->height = 480;
        return;
    }
    const auto fits = [dw, dh](const DisplayRequest &e) {
        return e.width != 0 && e.height != 0 && e.width < dw && e.height < dh;
    };
    // The current entry first, so a configured window keeps its size.
    if (fits(*req))
        return;
    const int32_t count = DisplaySettings_ListCount();
    for (int32_t i = 0; i < count; i++) {
        const DisplayRequest e = DisplaySettings_RequestAt(i);
        if (fits(e)) {
            req->width = e.width; req->height = e.height;
            return;
        }
    }
    req->width = std::max<int32_t>(640, (dw * 3 / 4) & ~7);
    req->height = std::max<int32_t>(480, (dh * 3 / 4) & ~7);
}
}

namespace kfx::display {

class Display {
public:
    bool Startup();
    bool Apply(const DisplayRequest &req);
    DisplayCycleResult CycleResolution();
    void ToggleFullscreen();
    bool UseMenuSurface(bool menus);
    const DisplayInfo &Current() const { return m_current; }
    const DisplayRequest &Window() const { return m_window; }
    void Subscribe(DisplayStage stage, DisplayListener fn) { (stage == DS_Before ? m_before : m_after).push_back(fn); }

private:
    void Notify(const std::vector<DisplayListener> &list, bool startup) const;
    bool ApplyResolved(const Resolved &r, bool startup);
    bool SetupSurface(int32_t window_w, int32_t window_h, bool startup);
    bool ApplyWithChain(const DisplayRequest &req, bool startup);

    DisplayInfo m_current = {};
    DisplayRequest m_window = {};
    bool m_menu_surface = true;
    // Set by a successful ALT+ENTER; until then ALT+R uses the configured kind, not a startup fallback.
    DisplayWindowKind m_toggled_kind = DWK_Windowed;
    bool m_has_toggled = false;
    std::vector<DisplayListener> m_before;
    std::vector<DisplayListener> m_after;
};

void Display::Notify(const std::vector<DisplayListener> &list, bool startup) const
{
    for (DisplayListener fn : list)
        fn(&m_current, startup ? 1 : 0);
}

/** Makes the draw surface for a window of this size and stores its size in m_current. */
bool Display::SetupSurface(int32_t window_w, int32_t window_h, bool startup)
{
    // A whole multiple of the window keeps its shape, so there are no bars.
    int32_t scale = 1;
    while (m_menu_surface && (window_w * scale < MENU_WIDTH || window_h * scale < MENU_HEIGHT))
        scale++;
    const unsigned short draw_flags = RendererGetDrawFlags();
    // The new surface's palette starts white; at runtime carry over the current one (it may be a fade).
    unsigned char kept[PALETTE_SIZE];
    unsigned char *palette = engine_palette;
    if (startup) {
        LbPaletteDataFillBlack(engine_palette);
    } else {
        const unsigned char *current = LbPaletteGetReadonly();
        palette = current ? kept : NULL;
        if (current)
            memcpy(kept, current, PALETTE_SIZE);
    }
    if (LbScreenSetupSurface(window_w * scale, window_h * scale, palette) != Lb_SUCCESS)
        return false;
    RendererClearScreen(0);
    RendererPresentFrame();
    RendererSetDrawFlags(draw_flags);
    m_current.width = window_w * scale;
    m_current.height = window_h * scale;
    return true;
}

bool Display::UseMenuSurface(bool menus)
{
    if (m_menu_surface == menus)
        return true;
    m_menu_surface = menus;
    // At 640x480 and up both surfaces are the same.
    if (m_window.width >= MENU_WIDTH && m_window.height >= MENU_HEIGHT)
        return true;
    if (!SetupSurface(m_window.width, m_window.height, false))
        return false;
    DISPLAYLOG("Drawing at %dx%d in a %dx%d window", (int)m_current.width, (int)m_current.height,
               (int)m_window.width, (int)m_window.height);
    return true;
}

bool Display::ApplyResolved(const Resolved &r, bool startup)
{
    if (!apply_window(r))
        return false;
    if (!SetupSurface(r.req.width, r.req.height, startup))
        return false;
    m_window = r.req;
    m_current.kind = r.req.kind;
    m_current.display = r.req.display;
    m_current.generation++;
    Notify(m_after, startup);
    DISPLAYLOG("Display is %dx%d (%s) on monitor %d, %dx%d 8-bit indexed draw surface", (int)m_window.width,
               (int)m_window.height, kind_name(m_current.kind), (int)m_current.display + 1,
               (int)m_current.width, (int)m_current.height);
    return true;
}

/** Startup only: requested -> borderless desktop -> 640x480 windowed. */
bool Display::ApplyWithChain(const DisplayRequest &req, bool startup)
{
    const DisplayRequest chain[3] = {
        req,
        {DWK_Borderless, 0, 0, req.display},
        {DWK_Windowed, 640, 480, req.display},
    };
    for (int i = 0; i < 3; i++) {
        Resolved r;
        if (resolve(chain[i], &r) && ApplyResolved(r, startup))
            return true;
        DISPLAYWARN("Couldn't set %s %dx%d; trying the next fallback", kind_name(chain[i].kind),
                    (int)chain[i].width, (int)chain[i].height);
    }
    return false;
}

bool Display::Startup()
{
    const DisplayRequest req = DisplaySettings_RequestAt(DisplaySettings_ListPosition());
    // AUTO only asks for OpenGL where it works, so falling back needs no dialog.
    const bool automatic = (requested_renderer_type == RENDERER_AUTO);
    const auto report_fallback = [automatic](const char *reason) {
        if (automatic)
            DISPLAYLOG("RENDERER=AUTO: using the software renderer (%s)", reason);
        else
            RendererReportSoftwareFallback(reason);
    };
    for (int attempt = 0; attempt < 2; attempt++) {
        if (!ApplyWithChain(req, true)) {
            if (requested_renderer_type != RENDERER_SOFTWARE) {
                PlatformManager_DestroyWindow();
                report_fallback("the game window could not be created for OpenGL");
                requested_renderer_type = RENDERER_SOFTWARE;
                continue;
            }
            return false;
        }
        // Same order the old renderer startup used: on a hardware failure tear down and retry as software.
        const RendererType type = RendererResolveType((RendererType)requested_renderer_type);
        if (RendererInit(type))
            return true;
        if (type == RENDERER_SOFTWARE)
            return false;
        const char *failed = RendererGetInitFailureReason();
        const std::string reason = failed ? failed : "the graphics driver could not start it";
        RendererShutdown();
        LbScreenReset(false);
        PlatformManager_DestroyWindow();
        // Shown while no window exists, so it can't open behind a fullscreen one.
        report_fallback(reason.c_str());
        requested_renderer_type = RENDERER_SOFTWARE;
    }
    return false;
}

bool Display::Apply(const DisplayRequest &req)
{
    const DisplayRequest back = m_window;
    DisplayRequest want = req;
    // Follow the monitor the window is on, except when it currently spans all of them.
    if (PlatformManager_HasWindow() && m_current.kind != DWK_SpanAll)
        want.display = (int32_t)LbGetCurrentDisplayIndex();
    Resolved r;
    if (!resolve(want, &r)) {
        DISPLAYWARN("Can't switch to %s %dx%d; keeping the current display", kind_name(want.kind),
                    (int)want.width, (int)want.height);
        return false;
    }
    // Exactly one after per before, unless both attempts fail.
    Notify(m_before, false);
    if (ApplyResolved(r, false))
        return true;
    // Runtime failures restore the previous display; they never walk the fallback chain.
    DISPLAYWARN("Couldn't switch to %s %dx%d; restoring the previous display", kind_name(want.kind),
                (int)want.width, (int)want.height);
    if (!(resolve(back, &r) && ApplyResolved(r, false)))
        DISPLAYWARN("Couldn't restore the previous display either");
    // The requested change did not happen, even when the restore worked.
    return false;
}

DisplayCycleResult Display::CycleResolution()
{
    const enum DisplayWindowKind kind = m_has_toggled ? m_toggled_kind : DisplaySettings_Kind();
    if (kind == DWK_Borderless || kind == DWK_SpanAll) {
        DISPLAYLOG("ALT+R has no effect in %s mode; set DISPLAY_MODE to WINDOWED or FULLSCREEN to cycle RESOLUTION",
                   kind_name(kind));
        return DCR_NotInThisMode;
    }
    // Skip entries this monitor can't do; a failed one restores the previous display.
    const int32_t count = DisplaySettings_ListCount();
    const int32_t pos = DisplaySettings_ListPosition();
    for (int32_t k = 1; k < count; k++) {
        const int32_t next = (pos + k) % count;
        DisplayRequest req = DisplaySettings_RequestAt(next);
        req.kind = kind;
        if (Apply(req)) {
            DisplaySettings_SetListPosition(next);
            settings.display_resolution_index = next;
            save_settings();
            return DCR_Changed;
        }
    }
    DISPLAYWARN("No other RESOLUTION entry can be applied");
    return DCR_NoOtherSize;
}

void Display::ToggleFullscreen()
{
    const enum DisplayWindowKind configured = DisplaySettings_Kind();
    const enum DisplayWindowKind full = (configured == DWK_Windowed) ? DWK_Borderless : configured;
    DisplayRequest req = DisplaySettings_RequestAt(DisplaySettings_ListPosition());
    req.kind = (m_current.kind == DWK_Windowed) ? full : DWK_Windowed;
    if (req.kind == DWK_Windowed) {
        if (PlatformManager_HasWindow() && m_current.kind != DWK_SpanAll)
            req.display = (int32_t)LbGetCurrentDisplayIndex();
        windowed_size(&req);
    }
    if (Apply(req)) {
        m_toggled_kind = req.kind;
        m_has_toggled = true;
    }
}

static Display &Instance()
{
    static Display display;
    return display;
}

}

using kfx::display::Instance;

extern "C" TbBool Display_Startup(void) { return Instance().Startup() ? 1 : 0; }
extern "C" TbBool Display_Apply(const struct DisplayRequest *req) { return Instance().Apply(*req) ? 1 : 0; }
extern "C" enum DisplayCycleResult Display_CycleResolution(void) { return Instance().CycleResolution(); }
extern "C" void Display_ToggleFullscreen(void) { Instance().ToggleFullscreen(); }
extern "C" TbBool Display_UseMenuSurface(TbBool menus) { return Instance().UseMenuSurface(menus != 0) ? 1 : 0; }
extern "C" const struct DisplayInfo *Display_Current(void) { return &Instance().Current(); }
extern "C" void Display_Subscribe(enum DisplayStage stage, DisplayListener fn) { Instance().Subscribe(stage, fn); }

extern "C" void Display_Describe(char *buf, size_t len)
{
    const DisplayRequest &cur = Instance().Window();
    snprintf(buf, len, "%dx%d %s", (int)cur.width, (int)cur.height, kind_name(cur.kind));
}
