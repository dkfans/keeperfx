/******************************************************************************/
/** @file AudioLog.h
 *     Log macros for the audio code.
 */
/******************************************************************************/
#ifndef KFX_AUDIOLOG_H
#define KFX_AUDIOLOG_H

#include "kfx/log/KfxLog.h"

#define AUDIOLOG(format, ...) KfxLog("audio", KfxLog_Info, format, ##__VA_ARGS__)
#define AUDIOWARN(format, ...) KfxLog("audio", KfxLog_Warning, format, ##__VA_ARGS__)
#define AUDIOERR(format, ...) KfxLog("audio", KfxLog_Error, format, ##__VA_ARGS__)

#endif
