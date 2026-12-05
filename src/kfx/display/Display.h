/** @file Display.h
 *     The game window and draw surface: one Apply path for every size or kind change. */
#ifndef KFX_DISPLAY_DISPLAY_H
#define KFX_DISPLAY_DISPLAY_H

#include <stddef.h>
#include <stdint.h>
#include "bflib_basics.h"

#ifdef __cplusplus
extern "C" {
#endif

/** How the game window covers the screen. */
enum DisplayWindowKind {
    DWK_Windowed = 0, ///< bordered window, size from the request
    DWK_Borderless,   ///< desktop fullscreen at the monitor's desktop size
    DWK_Fullscreen,   ///< exclusive fullscreen at a monitor video mode
    DWK_SpanAll,      ///< one borderless window covering every monitor
};

struct DisplayRequest {
    enum DisplayWindowKind kind;
    int32_t width;   ///< 0x0 = desktop size
    int32_t height;
    int32_t display; ///< 0-based monitor index
};

/** What was actually made; the only thing callers read. */
struct DisplayInfo {
    enum DisplayWindowKind kind;
    int32_t width;   ///< game surface, pixels; larger than a small window while in the menus
    int32_t height;
    int32_t display;
    uint32_t generation; ///< bumps on every successful Apply
};

/** When a listener runs relative to a display change. */
enum DisplayStage {
    DS_Before = 0, ///< before a runtime change; release anything tied to the old size
    DS_After,      ///< after every successful change, startup included
};

typedef void (*DisplayListener)(const struct DisplayInfo *info, TbBool startup);

/** What ALT+R did; callers turn the failures into an on-screen hint. */
enum DisplayCycleResult {
    DCR_Changed = 0,   ///< moved to another RESOLUTION entry
    DCR_NotInThisMode, ///< borderless or span all; the size is the desktop's
    DCR_NoOtherSize,   ///< no other entry could be applied
};

/** Makes the first window from the settings, then starts the renderer (falls back to software). */
TbBool Display_Startup(void);
/** Runtime change; on failure restores the previous display. */
TbBool Display_Apply(const struct DisplayRequest *req);
/** ALT+R: next RESOLUTION entry that can be applied. */
enum DisplayCycleResult Display_CycleResolution(void);
/** ALT+ENTER: windowed <-> the configured fullscreen kind. */
void   Display_ToggleFullscreen(void);
/** The menus have no art for screens under 640x480, so they draw on a surface at least that big, scaled
 *  into the window. Starts on; levels turn it off. Doesn't touch the window or notify listeners. */
TbBool Display_UseMenuSurface(TbBool menus);
const struct DisplayInfo *Display_Current(void);
void   Display_Subscribe(enum DisplayStage stage, DisplayListener fn);
/** Writes the window's size and kind, e.g. "1920x1080 borderless". */
void   Display_Describe(char *buf, size_t len);

#ifdef __cplusplus
}
#endif
#endif
