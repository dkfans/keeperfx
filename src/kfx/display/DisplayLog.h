/** @file DisplayLog.h
 *     Log macros for the display subsystem. Game thread only. */
#ifndef KFX_DISPLAY_DISPLAYLOG_H
#define KFX_DISPLAY_DISPLAYLOG_H

#include "bflib_basics.h"

#define DISPLAYLOG(format, ...)  LbJustLog("[display] " format "\n", ##__VA_ARGS__)
#define DISPLAYWARN(format, ...) LbWarnLog("[display] " format "\n", ##__VA_ARGS__)

#endif
