// Dependency-free deterministic regression checks for environments without GoogleTest.
#include <stdexcept>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <cstring>
#include <cstdlib>
#include <optional>
#include <regex>
#include "../tests/legacy_logger.hpp"

namespace fs = std::filesystem;

static Logger::WallClock::time_point now{std::chrono::seconds(1700000000)};
static Logger::SteadyClock::time_point elapsed{std::chrono::seconds(100)};
static Logger MakeLogger(const fs::path& path) {
    return Logger(path.string(), [] { return now; }, [] { return elapsed; });
}
static void Advance(std::chrono::seconds by) { now += by; elapsed += by; }
int main() {
    const auto dir = makeTestDirectory();
    int failures = 0, passes = 0;
    auto check = [&](bool condition, const char* name) {
        std::cout << (condition ? "PASS " : "FAIL ") << name << '\n';
        condition ? ++passes : ++failures;
    };
    char message[] = "message";
    {
        auto logger = MakeLogger(dir / "format.log");
        check(!logger.getLastError() && logger.getMessagesLastSecond() == 0, "initial state");
        now += std::chrono::microseconds(42);
        logger.log(LOG_LEVEL_INFO, "Test", message);
        std::ifstream in(dir / "format.log");
        const std::string content{std::istreambuf_iterator<char>(in), {}};
        check(std::regex_match(content, std::regex(R"([0-9]{2}:[0-9]{2}:[0-9]{2}\.000042 \[INFO\] Test: message\n)")), "timestamp, INFO label and immediate flush");
        check(logger.getMessagesLastSecond() == 1, "message count");
    }
    {
        auto logger = MakeLogger(dir / "reuse.log");
        char buffer[64] = "Order rejected";
        logger.log(LOG_LEVEL_ERROR, "OrderRouter", buffer);
        std::memcpy(buffer, "Heartbeat", sizeof "Heartbeat");
        logger.log(LOG_LEVEL_INFO, "Session", buffer);
        check(logger.getLastError() == std::optional<std::string>{"Order rejected"}, "last error owns a copy");
    }
    {
        auto logger = MakeLogger(dir / "burst.log");
        for (int i = 0; i < 5; ++i) logger.log(LOG_LEVEL_INFO, "Test", message);
        Advance(std::chrono::seconds(2));
        logger.log(LOG_LEVEL_INFO, "Test", message);
        check(logger.getMessagesLastSecond() == 1, "all expired messages removed");
    }
    {
        auto logger = MakeLogger(dir / "idle.log");
        logger.log(LOG_LEVEL_INFO, "Test", message);
        Advance(std::chrono::seconds(2));
        check(logger.getMessagesLastSecond() == 0, "idle count expires");
    }
    {
        auto logger = MakeLogger(dir / "boundary.log");
        logger.log(LOG_LEVEL_INFO, "Test", message);
        Advance(std::chrono::seconds(1));
        logger.log(LOG_LEVEL_INFO, "Test", message);
        check(logger.getMessagesLastSecond() == 1, "half-open one-second boundary");
    }
    {
        auto logger = MakeLogger(dir / "invalid.log");
        bool rejected = false;
        try { logger.log(99, "Test", message); } catch (const std::invalid_argument&) { rejected = true; }
        check(rejected && logger.getMessagesLastSecond() == 0, "invalid level rejected without counting");
    }
    {
        std::ifstream in(dir / "invalid.log");
        const std::string content{std::istreambuf_iterator<char>(in), {}};
        check(content.empty(), "invalid level handling");
    }
    {
        bool reported = false;
        try { auto logger = MakeLogger(dir / "not-created" / "file.log"); }
        catch (...) { reported = true; }
        check(reported, "file-open failure reporting");
    }
    {
        auto logger = MakeLogger(dir / "clock.log");
        logger.log(LOG_LEVEL_INFO, "Test", message);
        now -= std::chrono::hours(24);
        elapsed += std::chrono::milliseconds(999);
        bool within = logger.getMessagesLastSecond() == 1;
        now += std::chrono::hours(48);
        elapsed += std::chrono::milliseconds(1);
        check(within && logger.getMessagesLastSecond() == 0, "rolling window ignores wall-clock jumps");
    }
    fs::remove_all(dir);
    std::cout << "Summary: " << passes << " passed, " << failures << " failed\n";
    return failures ? 1 : 0;
}
