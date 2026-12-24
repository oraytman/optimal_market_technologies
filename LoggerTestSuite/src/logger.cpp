#include <chrono>
#include <cstdio>
#include <ctime>
#include <functional>
#include <mutex>
#include <stdexcept>
#include <utility>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "threadsafelist.hpp"

#define LOG_LEVEL_DEBUG 0
#define LOG_LEVEL_INFO  1
#define LOG_LEVEL_WARN  2
#define LOG_LEVEL_ERROR 3

class Logger {
public:
    using WallClock = std::chrono::system_clock;
    using SteadyClock = std::chrono::steady_clock;

    Logger(const std::string& filename,
           std::function<WallClock::time_point()> wall = WallClock::now,
           std::function<SteadyClock::time_point()> steady = SteadyClock::now)
        : wall_(std::move(wall)), steady_(std::move(steady)) {
        m_file.exceptions(std::ios::failbit | std::ios::badbit);
        m_file.open(filename, std::ios::app);
        m_levelNames[LOG_LEVEL_DEBUG] = "DEBUG";
        m_levelNames[LOG_LEVEL_INFO] = "INFO";
        m_levelNames[LOG_LEVEL_WARN] = "WARN";
        m_levelNames[LOG_LEVEL_ERROR] = "ERROR";
    }

    ~Logger() noexcept {
        try {
            writeRepeatSummary();
        } catch (...) {
            // A final formatting or write failure must not escape the destructor.
        }
    }

    struct Entry {
        int level;
        std::string component;
        std::string message;
    };

    Logger& operator<<(const Entry& entry) {
        log(entry.level, entry.component, entry.message);
        return *this;
    }

    void log(int level, const std::string& component, std::string_view message) {
        if (level < LOG_LEVEL_DEBUG || level > LOG_LEVEL_ERROR)
            throw std::invalid_argument("Invalid log level");
        std::lock_guard<std::mutex> lock(mutex_);
        const auto now = wall_();
        const auto tick = steady_();
        expire(tick);
        m_recent.try_emplace_back(tick);

        if (previous_ && previous_->level == level && previous_->component == component &&
            previous_->message == message && tick - previous_->start < std::chrono::seconds(1)) {
            ++previous_->repeats;
            previous_->last = now;
            return;
        }

        writeRepeatSummary();
        if (level == LOG_LEVEL_ERROR) {
            m_lastError = std::optional<std::string>(message);
        }

        writeLine(now, level, component, message);

        if (level <= LOG_LEVEL_INFO) m_file.flush();
        previous_ = Record{level, component, std::string(message), tick, now, 0};
    }

    size_t getMessagesLastSecond() {
        std::lock_guard<std::mutex> lock(mutex_);
        expire(steady_());
        return m_recent.size();
    }

    std::optional<std::string> getLastError() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return m_lastError;
    }

private:
#ifdef LOGGER_TESTING
    friend class LoggerTest;
#endif
    struct Record {
        int level;
        std::string component;
        std::string message;
        SteadyClock::time_point start;
        WallClock::time_point last;
        std::size_t repeats;
    };
    std::optional<Record> previous_;

    void writeLine(WallClock::time_point time, int level, const std::string& component,
                   std::string_view message) {
        char prefix[64];
        const int length = std::snprintf(prefix, sizeof prefix, "%s [%s] ",
                                         getTimestamp(time).c_str(), m_levelNames.at(level).c_str());
        if (length < 0 || static_cast<std::size_t>(length) >= sizeof prefix)
            throw std::runtime_error("Log prefix formatting failed");
        m_file.write(prefix, length);
        m_file.write(component.data(), static_cast<std::streamsize>(component.size()));
        m_file.write(": ", 2);
        if (!message.empty())
            m_file.write(message.data(), static_cast<std::streamsize>(message.size()));
        m_file.put('\n');
    }

    void writeRepeatSummary() {
        if (!previous_ || !previous_->repeats) return;
        const auto& record = *previous_;
        char summary[80];
        const int length = std::snprintf(summary, sizeof summary,
            "previous message repeated %zu time%s", record.repeats, record.repeats == 1 ? "" : "s");
        if (length < 0 || static_cast<std::size_t>(length) >= sizeof summary)
            throw std::runtime_error("Repeat summary formatting failed");
        writeLine(record.last, record.level, record.component, summary);
        previous_->repeats = 0;
    }

    void expire(SteadyClock::time_point tick) {
        m_recent.pop_front_while([tick](SteadyClock::time_point oldest) {
            return tick - oldest >= std::chrono::seconds(1);
        });
    }

    std::string getTimestamp(WallClock::time_point now) {
        const auto whole = std::chrono::floor<std::chrono::seconds>(now);
        const auto fraction = std::chrono::duration_cast<std::chrono::microseconds>(now - whole);
        std::time_t seconds = WallClock::to_time_t(whole);
        std::tm local{};
#ifdef _WIN32
        if (localtime_s(&local, &seconds) != 0) return {};        
#else
        if (!localtime_r(&seconds, &local)) return {};
#endif
        char timeOfDay[16]{};
        std::strftime(timeOfDay, sizeof timeOfDay, "%H:%M:%S", &local);
        char result[32]{};
        std::snprintf(result, sizeof result, "%s.%06ld", timeOfDay,
                      static_cast<long>(fraction.count()));
        return result;
    }

    mutable std::mutex mutex_;
    std::function<WallClock::time_point()> wall_;
    std::function<SteadyClock::time_point()> steady_;
    std::ofstream m_file;
    std::map<int, std::string> m_levelNames;
    ThreadSafeList<SteadyClock::time_point> m_recent;
    std::optional<std::string> m_lastError;
};

#if !defined(LOGGER_NO_DEMO_MAIN) || defined(LOGGER_TESTING)
static void logDemoEntries(Logger& logger) {
    char buf[256];

    for (int i = 0; i < 5; ++i) {
        std::snprintf(buf, sizeof buf, "AAPL 261218C00200000 bid=%.2f ask=%.2f",
                      5.10 + i * 0.01, 5.20 + i * 0.01);
        logger << Logger::Entry{LOG_LEVEL_DEBUG, "MarketData", buf};
    }

    std::snprintf(buf, sizeof buf, "Order %d rejected for client %s: %s",
                  10001, "ACME", "price out of range");
    const Logger::Entry firstOrder{LOG_LEVEL_ERROR, "OrderRouter", buf};

    std::snprintf(buf, sizeof buf, "Order %d rejected for client %s: %s",
                  10002, "GLOBEX", "price out of range");
    logger << firstOrder
           << Logger::Entry{LOG_LEVEL_ERROR, "OrderRouter", buf}
           << Logger::Entry{LOG_LEVEL_INFO, "Session", "Heartbeat from exchange CBOE"};
}
#endif

#ifndef LOGGER_NO_DEMO_MAIN
int main() {
    Logger logger("app.log");
    logDemoEntries(logger);

    std::cout << "Messages in last second: "
              << logger.getMessagesLastSecond() << '\n';
    if (auto error = logger.getLastError()) {
        std::cout << "Last error: " << *error << '\n';
    }
    return 0;
}
#endif
