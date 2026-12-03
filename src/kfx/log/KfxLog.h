/** @file KfxLog.h
 *     The log every src/kfx subsystem writes through. */
#ifndef KFX_LOG_KFXLOG_H
#define KFX_LOG_KFXLOG_H

#include "bflib_basics.h"

#ifdef __cplusplus
extern "C" {
#endif

/** How serious a subsystem log line is. */
enum KfxLogLevel {
    KfxLog_Info = 0, ///< "[audio] text"
    KfxLog_Warning,  ///< "[audio] [warning] text"
    KfxLog_Error,    ///< "[audio] [error] text"
};

/** Writes one line; the newline is added. Safe from any thread.
 *  Subsystems wrap this in their own macros (AUDIOWARN, GLERR...) instead of calling it directly. */
void KfxLog(const char *subsystem, enum KfxLogLevel level, const char *format, ...)
    __attribute__ ((format(printf, 3, 4), nonnull(1, 3)));

#ifdef __cplusplus
}
#endif
#endif
