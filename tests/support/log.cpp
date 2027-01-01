#include "support/log.h"
#include "kfx/log/KfxLog.h"

#include <cstdarg>
#include <cstdio>
#include <mutex>

namespace {
std::mutex lines_mutex;
std::vector<std::string> lines;
}

extern "C" void KfxLog(const char* subsystem, enum KfxLogLevel level, const char* format, ...)
{
    char text[512];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    const char* tag = level == KfxLog_Warning ? "[warning] " : level == KfxLog_Error ? "[error] " : "";
    std::lock_guard<std::mutex> lock(lines_mutex);
    lines.push_back(std::string("[") + subsystem + "] " + tag + text);
}

std::vector<std::string> TestLogLines()
{
    std::lock_guard<std::mutex> lock(lines_mutex);
    return lines;
}

void TestLogClear()
{
    std::lock_guard<std::mutex> lock(lines_mutex);
    lines.clear();
}
