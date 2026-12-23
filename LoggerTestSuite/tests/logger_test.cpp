#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include <algorithm>
#include <stdexcept>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <regex>
#include <string>
#include <cstdlib>
#include <chrono>
#include <functional>
#include "test_directory.hpp"
#define LOGGER_NO_DEMO_MAIN
#include "../src/logger.cpp"
#undef LOGGER_NO_DEMO_MAIN

using WallClock = Logger::WallClock;

namespace fs = std::filesystem;
using testing::Return;
using testing::Invoke;
using testing::NiceMock;
using testing::MockFunction;

class LoggerTest : public testing::Test {
protected:
    fs::path dir, path;
    WallClock::time_point now{ std::chrono::seconds(1700000000) };
    std::chrono::steady_clock::time_point elapsed{ std::chrono::seconds(100) };
    NiceMock<MockFunction<WallClock::time_point()>> clock;
    void SetUp() override {
        dir = makeTestDirectory();
        path = dir / "app.log";
        ON_CALL(clock, Call()).WillByDefault(Invoke([this] { return now; }));
    }
    void TearDown() override {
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
        return Logger(file.string(), [this] { return clock.Call(); }, [this] { return elapsed; });
    }
    std::string Read() const {
        std::ifstream in(path);
        return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    }
    void Log(Logger& logger, int level, std::string text = std::string("message"),
        const std::string& component = "Test") {
        logger.log(level, component, text);
    }
};

TEST_F(LoggerTest, InitialState) {
    auto logger = MakeLogger(path);
    EXPECT_EQ(logger.getMessagesLastSecond(), 0);
    EXPECT_FALSE(logger.getLastError().has_value());
}
TEST_F(LoggerTest, EmptyErrorIsDistinctFromNoError) {
    auto logger = MakeLogger(path);
    Log(logger, LOG_LEVEL_ERROR, "");
    EXPECT_EQ(logger.getLastError(), std::optional<std::string>{""});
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
    EXPECT_EQ(logger.getLastError(), "second");
}
TEST_F(LoggerTest, LastErrorSurvivesCallerBufferReuse) {
    auto logger = MakeLogger(path);
    std::string buffer = "Order rejected";
    logger.log(LOG_LEVEL_ERROR, "OrderRouter", buffer);
    buffer = "Heartbeat";
    logger.log(LOG_LEVEL_INFO, "Session", buffer);
    EXPECT_EQ(logger.getLastError(), "Order rejected");
}
TEST_F(LoggerTest, LastErrorSurvivesCallerMutation) {
    auto logger = MakeLogger(path);
    std::string buffer = "error";
    logger.log(LOG_LEVEL_ERROR, "Test", buffer);
    buffer[0] = 'X';
    EXPECT_EQ(logger.getLastError(), "error");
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
    EXPECT_EQ(snapshot, "first");
    EXPECT_EQ(logger.getLastError(), "second");
}
TEST_F(LoggerTest, LastErrorOutlivesLoggerAndSource) {
    std::optional<std::string> snapshot;
    {
        auto logger = MakeLogger(path);
        Log(logger, LOG_LEVEL_ERROR, std::string("failure-extra", 7));
        snapshot = logger.getLastError();
    }
    EXPECT_EQ(snapshot, "failure");
}
