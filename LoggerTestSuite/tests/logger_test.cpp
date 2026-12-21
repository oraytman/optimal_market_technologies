#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include <algorithm>
#include <list>
#include <stdexcept>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <regex>
#include <string>
#include <cstring>
#include <cstdlib>
#include "legacy_logger.hpp"

namespace fs = std::filesystem;
using testing::Return;
using testing::Invoke;
using testing::NiceMock;
using testing::MockFunction;

#ifdef LOGGER_USE_NEW
static std::optional<std::string> errorValue(std::optional<std::string> value) { return value; }
#else
static std::optional<std::string> errorValue(const char* value) {
    if (!value) return std::nullopt;
    return std::string(value);
}
#endif

class LoggerTest : public testing::Test {
protected:
    fs::path dir, path;
    std::list<std::string> messages;
    WallClock::time_point now{std::chrono::seconds(1700000000)};
    std::chrono::steady_clock::time_point elapsed{std::chrono::seconds(100)};
    NiceMock<MockFunction<WallClock::time_point()>> clock;
    void SetUp() override {
        dir = makeTestDirectory();
        path = dir / "app.log";
        ON_CALL(clock, Call()).WillByDefault(Invoke([this] { return now; }));
    }
    void TearDown() override {
#ifndef LOGGER_USE_NEW
        testClock = WallClock::now;
#endif
        if (!dir.empty()) {
            std::error_code ec;
            fs::remove_all(dir, ec);
        }
    }
    void Advance(long microseconds) {
        now += std::chrono::microseconds(microseconds);
        elapsed += std::chrono::microseconds(microseconds);
    }
    Logger MakeLogger(const fs::path& file) {
#ifdef LOGGER_USE_NEW
        return Logger(file.string(), [this] { return clock.Call(); }, [this] { return elapsed; });
#else
        testClock = [this] { return clock.Call(); };
        return Logger(file.string());
#endif
    }
    std::string Read() const {
        std::ifstream in(path);
        return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    }
    void Log(Logger& logger, int level, const std::string& text = "message",
             const std::string& component = "Test") {
        messages.push_back(text);
        logger.log(level, component, messages.back().data());
    }
};

TEST_F(LoggerTest, InitialState) {
    auto logger = MakeLogger(path);
    EXPECT_EQ(logger.getMessagesLastSecond(), 0);
    EXPECT_FALSE(logger.getLastError());
}
TEST_F(LoggerTest, CreatesFile) {
    { auto logger = MakeLogger(path); }
    EXPECT_TRUE(fs::is_regular_file(path));
}
TEST_F(LoggerTest, AllSeverityLabelsAndOrdering) {
    {
        auto logger = MakeLogger(path);
        Log(logger, LOG_LEVEL_DEBUG, "debug");
        Log(logger, LOG_LEVEL_INFO, "info");
        Log(logger, LOG_LEVEL_WARN, "warn");
        Log(logger, LOG_LEVEL_ERROR, "error");
    }
    const auto data = Read();
    const auto d = data.find("[DEBUG] Test: debug\n");
    const auto i = data.find("[INFO] Test: info\n");
    const auto w = data.find("[WARN] Test: warn\n");
    const auto e = data.find("[ERROR] Test: error\n");
    ASSERT_NE(d, std::string::npos);
    ASSERT_NE(i, std::string::npos);
    ASSERT_NE(w, std::string::npos);
    ASSERT_NE(e, std::string::npos);
    EXPECT_LT(d, i); EXPECT_LT(i, w); EXPECT_LT(w, e);
    EXPECT_EQ(std::count(data.begin(), data.end(), '\n'), 4);
}
TEST_F(LoggerTest, TimestampHasSixDigitMicroseconds) {
    now += std::chrono::microseconds(42);
    { auto logger = MakeLogger(path); Log(logger, LOG_LEVEL_INFO, "hello", "MarketData"); }
    EXPECT_TRUE(std::regex_match(Read(),
        std::regex(R"([0-9]{2}:[0-9]{2}:[0-9]{2}\.000042 \[INFO\] MarketData: hello\n)")));
}
TEST_F(LoggerTest, EmptyMessageAndComponent) {
    { auto logger = MakeLogger(path); Log(logger, LOG_LEVEL_INFO, "", ""); }
    EXPECT_NE(Read().find("[INFO] : \n"), std::string::npos);
}
TEST_F(LoggerTest, LongMessageIsNotTruncated) {
    const std::string message(8192, 'X');
    { auto logger = MakeLogger(path); Log(logger, LOG_LEVEL_INFO, message); }
    EXPECT_NE(Read().find(message + "\n"), std::string::npos);
}
TEST_F(LoggerTest, OpensInAppendMode) {
    { std::ofstream out(path); out << "existing record\n"; }
    { auto logger = MakeLogger(path); Log(logger, LOG_LEVEL_INFO, "new record"); }
    const auto data = Read();
    EXPECT_EQ(data.find("existing record\n"), 0u);
    EXPECT_NE(data.find("new record\n"), std::string::npos);
}
TEST_F(LoggerTest, DebugFlushesImmediately) {
    auto logger = MakeLogger(path);
    Log(logger, LOG_LEVEL_DEBUG, "debug");
    EXPECT_NE(Read().find("[DEBUG] Test: debug\n"), std::string::npos);
}
TEST_F(LoggerTest, InfoFlushesImmediately) {
    auto logger = MakeLogger(path);
    Log(logger, LOG_LEVEL_INFO, "info");
    EXPECT_NE(Read().find("[INFO] Test: info\n"), std::string::npos);
}
TEST_F(LoggerTest, WarnAndErrorPersistAfterDestruction) {
    { auto logger = MakeLogger(path);
      Log(logger, LOG_LEVEL_WARN, "warn"); Log(logger, LOG_LEVEL_ERROR, "error"); }
    const auto data = Read();
    EXPECT_NE(data.find("[WARN] Test: warn\n"), std::string::npos);
    EXPECT_NE(data.find("[ERROR] Test: error\n"), std::string::npos);
}
TEST_F(LoggerTest, LatestErrorWins) {
    auto logger = MakeLogger(path);
    Log(logger, LOG_LEVEL_ERROR, "first");
    Log(logger, LOG_LEVEL_ERROR, "second");
    Log(logger, LOG_LEVEL_WARN, "not an error");
    EXPECT_EQ(errorValue(logger.getLastError()), std::optional<std::string>{"second"});
}
TEST_F(LoggerTest, LastErrorSurvivesCallerBufferReuse) {
    auto logger = MakeLogger(path);
    char buffer[64] = "Order rejected";
    logger.log(LOG_LEVEL_ERROR, "OrderRouter", buffer);
    std::memcpy(buffer, "Heartbeat", sizeof "Heartbeat");
    logger.log(LOG_LEVEL_INFO, "Session", buffer);
    EXPECT_EQ(errorValue(logger.getLastError()), std::optional<std::string>{"Order rejected"});
}
TEST_F(LoggerTest, LastErrorSurvivesCallerMutation) {
    auto logger = MakeLogger(path);
    char buffer[] = "error";
    logger.log(LOG_LEVEL_ERROR, "Test", buffer);
    buffer[0] = 'X';
    EXPECT_EQ(errorValue(logger.getLastError()), std::optional<std::string>{"error"});
}
TEST_F(LoggerTest, CountsEveryMessageWithinWindow) {
    auto logger = MakeLogger(path);
    for (int j = 0; j < 5; ++j) { Log(logger, j % 4); Advance(100000); }
    EXPECT_EQ(logger.getMessagesLastSecond(), 5);
}
TEST_F(LoggerTest, RemovesSingleExpiredMessage) {
    auto logger = MakeLogger(path);
    Log(logger, LOG_LEVEL_INFO);
    Advance(1000001);
    Log(logger, LOG_LEVEL_INFO);
    EXPECT_EQ(logger.getMessagesLastSecond(), 1);
}
TEST_F(LoggerTest, RemovesAllExpiredMessagesAfterBurst) {
    auto logger = MakeLogger(path);
    for (int j = 0; j < 5; ++j) Log(logger, LOG_LEVEL_INFO);
    Advance(1000001);
    Log(logger, LOG_LEVEL_INFO);
    EXPECT_EQ(logger.getMessagesLastSecond(), 1);
}
TEST_F(LoggerTest, RetainsUnexpiredMessagesAcrossSecondBoundary) {
    now += std::chrono::microseconds(900000);
    auto logger = MakeLogger(path);
    Log(logger, LOG_LEVEL_INFO);
    Advance(200000);
    Log(logger, LOG_LEVEL_INFO);
    EXPECT_EQ(logger.getMessagesLastSecond(), 2);
}
TEST_F(LoggerTest, CountExpiresDuringIdlePeriod) {
    auto logger = MakeLogger(path);
    Log(logger, LOG_LEVEL_INFO);
    Advance(1000001);
    EXPECT_EQ(logger.getMessagesLastSecond(), 0);
}
TEST_F(LoggerTest, TimestampUsesMockClock) {
    EXPECT_CALL(clock, Call()).Times(1).WillOnce(Return(WallClock::time_point{std::chrono::seconds(1700000000) + std::chrono::microseconds(654321)}));
    { auto logger = MakeLogger(path); Log(logger, LOG_LEVEL_INFO); }
    EXPECT_NE(Read().find(".654321 [INFO]"), std::string::npos);
}

// Required behavior: a half-open interval (now - 1 second, now].
TEST_F(LoggerTest, ExactOneSecondBoundary) {
    auto logger = MakeLogger(path);
    Log(logger, LOG_LEVEL_INFO);
    Advance(1000000);
    Log(logger, LOG_LEVEL_INFO);
    EXPECT_EQ(logger.getMessagesLastSecond(), 1);
}
// Required behavior: invalid levels must not produce an unlabeled record.
TEST_F(LoggerTest, InvalidLevelRejected) {
    {
        auto logger = MakeLogger(path);
        EXPECT_THROW(Log(logger, 99, "invalid"), std::invalid_argument);
        EXPECT_THROW(Log(logger, -1, "invalid"), std::invalid_argument);
        EXPECT_EQ(logger.getMessagesLastSecond(), 0u);
    }
    EXPECT_TRUE(Read().empty());
}
// Required behavior: report open failure with an exception; current API has no status.
TEST_F(LoggerTest, OpenFailureIsReported) {
    EXPECT_THROW({ auto logger = MakeLogger(dir / "missing" / "app.log"); }, std::ios_base::failure);
}

TEST_F(LoggerTest, RollingCountIgnoresWallClockAdjustment) {
    auto logger = MakeLogger(path);
    Log(logger, LOG_LEVEL_INFO);
    now -= std::chrono::hours(1);
    elapsed += std::chrono::milliseconds(999);
    EXPECT_EQ(logger.getMessagesLastSecond(), 1u);
    now += std::chrono::hours(24);
    elapsed += std::chrono::milliseconds(1);
    EXPECT_EQ(logger.getMessagesLastSecond(), 0u);
}
TEST_F(LoggerTest, LastErrorSnapshotRemainsStable) {
    auto logger = MakeLogger(path);
    Log(logger, LOG_LEVEL_ERROR, "first");
    const auto snapshot = logger.getLastError();
    Log(logger, LOG_LEVEL_ERROR, "second");
    EXPECT_EQ(errorValue(snapshot), std::optional<std::string>{"first"});
    EXPECT_EQ(errorValue(logger.getLastError()), std::optional<std::string>{"second"});
}


