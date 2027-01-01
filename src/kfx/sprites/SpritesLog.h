/** @file SpritesLog.h
 *     Log macros for the creature sprite store. */
#ifndef KFX_SPRITES_SPRITESLOG_H
#define KFX_SPRITES_SPRITESLOG_H

#include "globals.h"   // SYNCDBG
#include "kfx/log/KfxLog.h"

#define SPRITESLOG(format, ...) KfxLog("sprites", KfxLog_Info, format, ##__VA_ARGS__)
#define SPRITESWARN(format, ...) KfxLog("sprites", KfxLog_Warning, format, ##__VA_ARGS__)
#define SPRITESERROR(format, ...) KfxLog("sprites", KfxLog_Error, format, ##__VA_ARGS__)
// KfxLog has no debug level, so debug lines go through the game's own.
#define SPRITESDBG(level, format, ...) SYNCDBG(level, "[sprites] " format, ##__VA_ARGS__)

#endif
