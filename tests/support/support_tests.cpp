#include "doctest.h"
#include "kfx/log/KfxLog.h"
#include "support/log.h"

TEST_CASE("log stand-in records lines in the game's format")
{
    TestLogClear();
    KfxLog("audio", KfxLog_Warning, "voice %d stolen", 3);
    KfxLog("gl", KfxLog_Info, "ready");
    const std::vector<std::string> lines = TestLogLines();
    REQUIRE(lines.size() == 2);
    CHECK(lines[0] == "[audio] [warning] voice 3 stolen");
    CHECK(lines[1] == "[gl] ready");
}

TEST_CASE("log stand-in starts empty after a clear")
{
    KfxLog("audio", KfxLog_Error, "x");
    TestLogClear();
    CHECK(TestLogLines().empty());
}
