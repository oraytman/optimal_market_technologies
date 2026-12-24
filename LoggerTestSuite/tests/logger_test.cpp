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
#include <sstream>
#include <system_error>
#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif
#include "test_directory.hpp"
#define LOGGER_TESTING
#define LOGGER_NO_DEMO_MAIN
#include "../src/logger.cpp"
#undef LOGGER_NO_DEMO_MAIN
#undef LOGGER_TESTING

using WallClock = Logger::WallClock;

namespace fs = std::filesystem;
using testing::Return;
using testing::Invoke;
using testing::NiceMock;
using testing::MockFunction;

class FaultBuffer : public std::stringbuf {
public:
    enum class Fault { none, full, write, flush };
    Fault fault = Fault::none;
    bool triggered = false;

protected:
    std::streamsize xsputn(const char* data, std::streamsize count) override {
        if (fault == Fault::full) {
            triggered = true;
            throw std::ios_base::failure("Disk full", std::make_error_code(std::errc::no_space_on_device));
        }
        if (fault == Fault::write && count > 0) {
            triggered = true;
            return std::stringbuf::xsputn(data, count - 1);
        }
        return std::stringbuf::xsputn(data, count);
    }
    int sync() override {
        if (fault != Fault::flush) return std::stringbuf::sync();
        triggered = true;
        return -1;
    }
};

class LoggerTest : public testing::Test {
protected:
    // The buffer must outlive the logger, including its final repeat summary.
    static void Redirect(Logger& logger, FaultBuffer& buffer) {
        static_cast<std::ostream&>(logger.m_file).rdbuf(&buffer);
    }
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

TEST_F(LoggerTest, StreamInsertionDemoPreservesOrderAndLastError) {
    auto logger = MakeLogger(path);
    logDemoEntries(logger);
    EXPECT_EQ(logger.getMessagesLastSecond(), 8u);
    EXPECT_EQ(logger.getLastError(), "Order 10002 rejected for client GLOBEX: price out of range");

    std::istringstream records(Read());
    std::string line;
    for (const auto& expected : {
        "[DEBUG] MarketData: AAPL 261218C00200000 bid=5.10 ask=5.20",
        "[DEBUG] MarketData: AAPL 261218C00200000 bid=5.11 ask=5.21",
        "[DEBUG] MarketData: AAPL 261218C00200000 bid=5.12 ask=5.22",
        "[DEBUG] MarketData: AAPL 261218C00200000 bid=5.13 ask=5.23",
        "[DEBUG] MarketData: AAPL 261218C00200000 bid=5.14 ask=5.24",
        "[ERROR] OrderRouter: Order 10001 rejected for client ACME: price out of range",
        "[ERROR] OrderRouter: Order 10002 rejected for client GLOBEX: price out of range",
        "[INFO] Session: Heartbeat from exchange CBOE"}) {
        ASSERT_TRUE(std::getline(records, line));
        ASSERT_GE(line.size(), 16u);
        EXPECT_EQ(line.substr(16), expected);
    }
    EXPECT_FALSE(std::getline(records, line));
}

TEST_F(LoggerTest, StreamInsertionChainsEntriesAndPreservesLiteralText) {
    auto logger = MakeLogger(path);
    const Logger::Entry error{LOG_LEVEL_ERROR, "Order%Router", "100% rejected: %s"};
    logger << error << error << Logger::Entry{LOG_LEVEL_INFO, "Session", "ready"};
    EXPECT_EQ(logger.getMessagesLastSecond(), 3u);
    EXPECT_EQ(logger.getLastError(), error.message);
    const auto data = Read();
    EXPECT_NE(data.find("[ERROR] Order%Router: 100% rejected: %s\n"), std::string::npos);
    EXPECT_NE(data.find("previous message repeated 1 time\n"), std::string::npos);
    EXPECT_NE(data.find("[INFO] Session: ready\n"), std::string::npos);
}

TEST_F(LoggerTest, StreamInsertionReturnsSameLoggerAndFlushesInfo) {
    auto logger = MakeLogger(path);
    Logger& result = logger << Logger::Entry{LOG_LEVEL_INFO, "Session", "connected"};
    EXPECT_EQ(&result, &logger);
    EXPECT_NE(Read().find("[INFO] Session: connected\n"), std::string::npos);
}

TEST_F(LoggerTest, StreamInsertionMatchesLogForEverySeverity) {
    const auto reference = dir / "reference.log";
    {
        auto direct = MakeLogger(reference);
        auto streamed = MakeLogger(path);
        for (int level = LOG_LEVEL_DEBUG; level <= LOG_LEVEL_ERROR; ++level) {
            Advance(12345);
            direct.log(level, "Feed", "quote");
            streamed << Logger::Entry{level, "Feed", "quote"};
        }
    }
    std::ifstream input(reference);
    ASSERT_TRUE(input);
    const std::string expected{std::istreambuf_iterator<char>(input), {}};
    ASSERT_EQ(std::count(expected.begin(), expected.end(), '\n'), 4);
    EXPECT_EQ(Read(), expected);
}

TEST_F(LoggerTest, StreamInsertionPreservesLongTextAndEmbeddedNulls) {
    auto logger = MakeLogger(path);
    const std::string component(512, 'C');
    const std::string message = std::string(8192, 'X') + std::string("\0tail", 5);
    logger << Logger::Entry{LOG_LEVEL_DEBUG, component, message};
    EXPECT_NE(Read().find("[DEBUG] " + component + ": " + message + "\n"), std::string::npos);
}

TEST_F(LoggerTest, StreamInsertionCopiesErrorBeforeEntryIsReused) {
    auto logger = MakeLogger(path);
    Logger::Entry entry{LOG_LEVEL_ERROR, "Router", "rejected"};
    logger << entry;
    entry.level = LOG_LEVEL_INFO;
    entry.message = "accepted";
    logger << entry;
    EXPECT_EQ(logger.getLastError(), "rejected");
    EXPECT_NE(Read().find("[ERROR] Router: rejected\n"), std::string::npos);
}

TEST_F(LoggerTest, StreamInsertionRejectsInvalidLevelAndStopsChain) {
    auto logger = MakeLogger(path);
    const Logger::Entry invalid{LOG_LEVEL_ERROR + 1, "Test", "invalid"};
    const Logger::Entry valid{LOG_LEVEL_INFO, "Test", "valid"};
    EXPECT_THROW(logger << invalid << valid, std::invalid_argument);
    EXPECT_EQ(logger.getMessagesLastSecond(), 0u);
    EXPECT_FALSE(logger.getLastError().has_value());
    logger << valid;
    const auto data = Read();
    EXPECT_EQ(std::count(data.begin(), data.end(), '\n'), 1);
    EXPECT_NE(data.find("[INFO] Test: valid\n"), std::string::npos);
}

TEST_F(LoggerTest, StreamInsertionSharesRepeatWindowWithLog) {
    auto logger = MakeLogger(path);
    const Logger::Entry entry{LOG_LEVEL_INFO, "Feed", "retry"};
    logger << entry;
    Advance(999999);
    logger.log(entry.level, entry.component, entry.message);
    Advance(1);
    logger << entry;
    const auto data = Read();
    EXPECT_EQ(std::count(data.begin(), data.end(), '\n'), 3);
    const auto summary = data.find("[INFO] Feed: previous message repeated 1 time\n");
    ASSERT_NE(summary, std::string::npos);
    EXPECT_LT(data.find("[INFO] Feed: retry\n"), summary);
    ASSERT_NE(data.rfind("[INFO] Feed: retry\n"), std::string::npos);
    EXPECT_GT(data.rfind("[INFO] Feed: retry\n"), summary);
    EXPECT_EQ(logger.getMessagesLastSecond(), 2u);
}

TEST_F(LoggerTest, SustainedLoginFailureFloodEmitsOneSummaryPerSecond) {
    auto logger = MakeLogger(path);
    const Logger::Entry failure{LOG_LEVEL_ERROR, "Auth", "Login failed"};
    for (int second = 0; second < 3; ++second) {
        for (int i = 0; i < 1000; ++i) {
            logger << failure;
            Advance(1000); // One simulated millisecond per message.
        }
        // The first record in this second is now exactly one second old.
        EXPECT_EQ(logger.getMessagesLastSecond(), 999u);
    }

    logger << Logger::Entry{LOG_LEVEL_INFO, "Auth", "Login succeeded"};
    EXPECT_EQ(logger.getMessagesLastSecond(), 1000u);
    EXPECT_EQ(logger.getLastError(), "Login failed");

    std::istringstream records(Read());
    std::string line;
    for (int second = 0; second < 3; ++second) {
        ASSERT_TRUE(std::getline(records, line));
        EXPECT_THAT(line, testing::EndsWith(".000000 [ERROR] Auth: Login failed"));
        ASSERT_TRUE(std::getline(records, line));
        EXPECT_THAT(line, testing::EndsWith(".999000 [ERROR] Auth: previous message repeated 999 times"));
    }
    ASSERT_TRUE(std::getline(records, line));
    EXPECT_THAT(line, testing::EndsWith(".000000 [INFO] Auth: Login succeeded"));
    EXPECT_FALSE(std::getline(records, line));
    Advance(1000000);
    EXPECT_EQ(logger.getMessagesLastSecond(), 0u);
}

TEST_F(LoggerTest, CollapsesBurstBeforeNextMessageWithoutLosingCounts) {
    auto logger = MakeLogger(path);
    for (int i = 0; i < 100; ++i) Log(logger, LOG_LEVEL_INFO, "offline");
    EXPECT_EQ(logger.getMessagesLastSecond(), 100u);
    const auto first = Read();
    EXPECT_EQ(std::count(first.begin(), first.end(), '\n'), 1);
    Log(logger, LOG_LEVEL_INFO, "online");
    const auto data = Read();
    EXPECT_EQ(std::count(data.begin(), data.end(), '\n'), 3);
    const auto summary = data.find("[INFO] Test: previous message repeated 99 times\n");
    EXPECT_LT(data.find("Test: offline\n"), summary);
    EXPECT_LT(summary, data.find("Test: online\n"));
    EXPECT_NE(data.find("Test: online\n"), std::string::npos);
}

TEST_F(LoggerTest, WritesPendingRepeatsOnCloseAndPreservesLastError) {
    {
        auto logger = MakeLogger(path);
        Log(logger, LOG_LEVEL_ERROR, "timeout");
        Log(logger, LOG_LEVEL_ERROR, "timeout");
        EXPECT_EQ(logger.getLastError(), "timeout");
    }
    const auto data = Read();
    EXPECT_EQ(std::count(data.begin(), data.end(), '\n'), 2);
    EXPECT_NE(data.find("[ERROR] Test: previous message repeated 1 time\n"), std::string::npos);
}

TEST_F(LoggerTest, KeepsDifferentLevelsComponentsAndValuesSeparate) {
    {
        auto logger = MakeLogger(path);
        Log(logger, LOG_LEVEL_INFO, "bid 10", "A");
        Log(logger, LOG_LEVEL_WARN, "bid 10", "A");
        Log(logger, LOG_LEVEL_WARN, "bid 10", "B");
        Log(logger, LOG_LEVEL_WARN, "bid 11", "B");
        Log(logger, LOG_LEVEL_WARN, "bid 10", "B");
    }
    const auto data = Read();
    EXPECT_EQ(std::count(data.begin(), data.end(), '\n'), 5);
    EXPECT_EQ(data.find("previous message repeated"), std::string::npos);
}

TEST_F(LoggerTest, RepeatsStartNewWindowAtOneSecond) {
    auto logger = MakeLogger(path);
    Log(logger, LOG_LEVEL_INFO, "retry");
    Advance(999999);
    Log(logger, LOG_LEVEL_INFO, "retry");
    Advance(1);
    Log(logger, LOG_LEVEL_INFO, "retry");
    const auto data = Read();
    EXPECT_EQ(std::count(data.begin(), data.end(), '\n'), 3);
    EXPECT_NE(data.find("previous message repeated 1 time\n"), std::string::npos);
    EXPECT_NE(data.find("Test: retry\n"), data.rfind("Test: retry\n"));
}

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
TEST_F(LoggerTest, DiskFullIsReported) {
    FaultBuffer buffer;
    auto logger = MakeLogger(path);
    Redirect(logger, buffer);
    Log(logger, LOG_LEVEL_INFO, "first record");
    ASSERT_NE(buffer.str().find("first record"), std::string::npos);
    buffer.fault = FaultBuffer::Fault::full;
    EXPECT_THROW(Log(logger, LOG_LEVEL_INFO, "second record"), std::ios_base::failure);
    EXPECT_TRUE(buffer.triggered);
}

#ifdef __linux__
TEST_F(LoggerTest, LinuxDevFullRejectsFlushedRecord) {
    const fs::path full("/dev/full");
    if (!fs::is_character_file(full) || access("/dev/full", W_OK) != 0)
        GTEST_SKIP() << "/dev/full is unavailable";
    auto logger = MakeLogger(full);
    EXPECT_THROW(Log(logger, LOG_LEVEL_INFO), std::ios_base::failure);
}
#endif

TEST_F(LoggerTest, WriteFailureIsReported) {
    FaultBuffer buffer;
    auto logger = MakeLogger(path);
    Redirect(logger, buffer);
    buffer.fault = FaultBuffer::Fault::write;
    EXPECT_THROW(Log(logger, LOG_LEVEL_WARN), std::ios_base::failure);
    EXPECT_TRUE(buffer.triggered);
}

TEST_F(LoggerTest, FlushFailureIsReported) {
    FaultBuffer buffer;
    auto logger = MakeLogger(path);
    Redirect(logger, buffer);
    buffer.fault = FaultBuffer::Fault::flush;
    EXPECT_THROW(Log(logger, LOG_LEVEL_INFO), std::ios_base::failure);
    EXPECT_TRUE(buffer.triggered);
    EXPECT_NE(buffer.str().find("Test: message\n"), std::string::npos);
}

TEST_F(LoggerTest, DestructorDoesNotThrowOnWriteFailure) {
    FaultBuffer buffer;
    {
        auto logger = MakeLogger(path);
        Redirect(logger, buffer);
        Log(logger, LOG_LEVEL_INFO, "retry");
        Log(logger, LOG_LEVEL_INFO, "retry");
        buffer.fault = FaultBuffer::Fault::write;
    }
    EXPECT_TRUE(buffer.triggered);
}

TEST_F(LoggerTest, AccessDeniedIsReported) {
#ifdef _WIN32
    // Windows refuses a normal file handle with write access to a directory.
    EXPECT_THROW((void)MakeLogger(dir), std::ios_base::failure);
#else
    fs::permissions(dir, fs::perms::owner_read | fs::perms::owner_exec);
    const bool canWrite = access(dir.c_str(), W_OK) == 0;
    if (!canWrite) {
        EXPECT_THROW((void)MakeLogger(path), std::ios_base::failure);
    }
    fs::permissions(dir, fs::perms::owner_all);
    if (canWrite) GTEST_SKIP() << "Directory permissions are not enforced for this user";
#endif
}

TEST_F(LoggerTest, ReadOnlyFileIsRejected) {
    { std::ofstream out(path); out << "original\n"; }
    fs::permissions(path, fs::perms::owner_read);
#ifndef _WIN32
    if (access(path.c_str(), W_OK) == 0) {
        fs::permissions(path, fs::perms::owner_all);
        GTEST_SKIP() << "This user can write read-only files";
    }
#endif
    EXPECT_THROW((void)MakeLogger(path), std::ios_base::failure);
    fs::permissions(path, fs::perms::owner_read | fs::perms::owner_write);
    EXPECT_EQ(Read(), "original\n");
}

#ifdef _WIN32
TEST_F(LoggerTest, LockedFileIsRejected) {
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    ASSERT_NE(file, INVALID_HANDLE_VALUE);
    EXPECT_THROW((void)MakeLogger(path), std::ios_base::failure);
    ASSERT_TRUE(CloseHandle(file));
    EXPECT_NO_THROW((void)MakeLogger(path));
}
#endif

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

TEST(ThreadSafeListTest, SizeTracksEveryRemovalPath) {
    ThreadSafeList<int> items;
    int value = 0;
    items.pop_front();
    EXPECT_FALSE(items.try_pop_front(value));
    EXPECT_EQ(items.size(), 0u);
    for (int i = 0; i < 5; ++i) items.push_back(i);
    EXPECT_EQ(items.size(), 5u);
    ASSERT_TRUE(items.try_pop_front(value));
    EXPECT_EQ(value, 0);
    EXPECT_EQ(items.size(), 4u);
    items.pop_front();
    EXPECT_EQ(items.size(), 3u);
    items.pop_front_while([](int n) { return n < 4; });
    EXPECT_EQ(items.size(), 1u);
    ASSERT_TRUE(items.try_pop_front(value));
    EXPECT_EQ(value, 4);
    EXPECT_EQ(items.size(), 0u);
}
