/******************************************************************************/
/** @file GLLog.h
 *     Log macros for the OpenGL renderer.
 */
/******************************************************************************/
#ifndef KFX_GLLOG_H
#define KFX_GLLOG_H

#include "kfx/log/KfxLog.h"

#define GLLOG(format, ...) KfxLog("gl", KfxLog_Info, format, ##__VA_ARGS__)
#define GLWARN(format, ...) KfxLog("gl", KfxLog_Warning, format, ##__VA_ARGS__)
#define GLERR(format, ...) KfxLog("gl", KfxLog_Error, format, ##__VA_ARGS__)

#endif
