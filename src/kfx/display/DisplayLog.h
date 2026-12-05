/** @file DisplayLog.h
 *     Log macros for the display subsystem. Game thread only. */
#ifndef KFX_DISPLAY_DISPLAYLOG_H
#define KFX_DISPLAY_DISPLAYLOG_H

#include "kfx/log/KfxLog.h"

#define DISPLAYLOG(format, ...) KfxLog("display", KfxLog_Info, format, ##__VA_ARGS__)
#define DISPLAYWARN(format, ...) KfxLog("display", KfxLog_Warning, format, ##__VA_ARGS__)

#endif
