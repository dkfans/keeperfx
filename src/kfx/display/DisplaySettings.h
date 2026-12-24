/** @file DisplaySettings.h
 *     Display settings filled by the cfg parser: window kind, resolution list, monitor, list position. */
#ifndef KFX_DISPLAY_DISPLAYSETTINGS_H
#define KFX_DISPLAY_DISPLAYSETTINGS_H

#include <stdint.h>
#include "bflib_basics.h"
#include "kfx/display/Display.h"

#ifdef __cplusplus
extern "C" {
#endif

void   DisplaySettings_Reset(void);
/** WINDOWED | BORDERLESS | FULLSCREEN | SPAN_ALL */
TbBool DisplaySettings_SetKindWord(const char *word);
void   DisplaySettings_ClearResolutions(void);
/** DESKTOP or WxH; bad entries are logged and skipped. */
TbBool DisplaySettings_AddResolutionWord(const char *word);
/** 0-based monitor index. */
void   DisplaySettings_SetMonitor(int32_t index);
/** Called per INGAME_RES line, so a later cfg replaces the list instead of adding to it. */
void   DisplaySettings_ClearLegacyModes(void);
/** One INGAME_RES token, translated only if the new keys are absent. */
TbBool DisplaySettings_AddLegacyModeWord(const char *word);
void   DisplaySettings_NoteLegacyFrontendRes(void);
void   DisplaySettings_SetListPosition(int32_t pos);
int32_t DisplaySettings_ListPosition(void);
/** Applies the legacy translation if needed and returns the request for list position pos. */
struct DisplayRequest DisplaySettings_RequestAt(int32_t pos);
int32_t DisplaySettings_ListCount(void);
enum DisplayWindowKind DisplaySettings_Kind(void);

#ifdef __cplusplus
}
#endif
#endif
