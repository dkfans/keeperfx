#include "pre_inc.h"
#include "kfx/log/KfxLog.h"
#include <SDL3/SDL.h>
#include <cstdarg>
#include "post_inc.h"

static const char *level_tag(enum KfxLogLevel level)
{
    switch (level) {
        case KfxLog_Info:    return "";
        case KfxLog_Warning: return "[warning] ";
        case KfxLog_Error:   return "[error] ";
    }
    return "";
}

extern "C" void KfxLog(const char *subsystem, enum KfxLogLevel level, const char *format, ...)
{
    char *message = nullptr;
    va_list args;
    va_start(args, format);
    const int length = SDL_vasprintf(&message, format, args);
    va_end(args);
    if (length < 0)
        return;
    LbJustLog("[%s] %s%s\n", subsystem, level_tag(level), message);
    SDL_free(message);
}
