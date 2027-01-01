/** @file TileSetsLog.h
 *     Log macros for tile set loading. Game thread only. */
#ifndef KFX_TILESETS_TILESETSLOG_H
#define KFX_TILESETS_TILESETSLOG_H

#include "kfx/log/KfxLog.h"

#define TILESETLOG(format, ...) KfxLog("tilesets", KfxLog_Info, format, ##__VA_ARGS__)
#define TILESETWARN(format, ...) KfxLog("tilesets", KfxLog_Warning, format, ##__VA_ARGS__)

#endif
