#include <chrono>
#include <ctime>
#include <deque>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <cstdio>
#define LOG_LEVEL_DEBUG 0
#define LOG_LEVEL_INFO  1
#define LOG_LEVEL_WARN  2
#define LOG_LEVEL_ERROR 3

class Logger {
public:
    using WallClock = std::chrono::system_clock;
    using SteadyClock = std::chrono::steady_clock;
    explicit Logger(const std::string& filename,
        std::function<WallClock::time_point()> wall = WallClock::now,
        std::function<SteadyClock::time_point()> steady = SteadyClock::now)
        : wall_(wall), steady_(steady) {
        file_.exceptions(std::ios::failbit | std::ios::badbit);
        file_.open(filename, std::ios::app);
    }
    void log(int level, const std::string& component, const std::string& message) {
        static constexpr const char* names[] = {"DEBUG", "INFO", "WARN", "ERROR"};
        if (level < 0 || level > LOG_LEVEL_ERROR) throw std::invalid_argument("invalid level");
        std::lock_guard<std::mutex> guard(lock_);
        const auto now = wall_();
        const auto seconds = std::chrono::floor<std::chrono::seconds>(now);
        const auto micros = std::chrono::duration_cast<std::chrono::microseconds>(now - seconds);
        const auto time = WallClock::to_time_t(seconds);
        std::tm local{};
#ifdef _WIN32
        if (localtime_s(&local, &time) != 0)
#else
        if (!localtime_r(&time, &local))
#endif
            throw std::runtime_error("invalid local time");
        file_ << std::put_time(&local, "%H:%M:%S") << '.' << std::setfill('0')
              << std::setw(6) << micros.count() << " [" << names[level] << "] "
              << component << ": " << message << '\n';
        if (level <= LOG_LEVEL_INFO) file_.flush();
        if (level == LOG_LEVEL_ERROR) last_ = message;
        const auto tick = steady_();
        expire(tick);
        recent_.push_back(tick);
    }
    std::size_t getMessagesLastSecond() {
        std::lock_guard<std::mutex> guard(lock_);
        expire(steady_());
        return recent_.size();
    }
    std::optional<std::string> getLastError() const {
        std::lock_guard<std::mutex> guard(lock_);
        return last_;
    }
private:
    // Called under lock_. The window is (tick - 1 second, tick].
    void expire(SteadyClock::time_point tick) {
        while (!recent_.empty() && tick - recent_.front() >= std::chrono::seconds(1))
            recent_.pop_front();
    }
    mutable std::mutex lock_;
    std::function<WallClock::time_point()> wall_;
    std::function<SteadyClock::time_point()> steady_;
    std::ofstream file_;
    std::optional<std::string> last_;
    std::deque<SteadyClock::time_point> recent_;
};

#ifndef LOGGER_NO_DEMO_MAIN
int main() {
    Logger logger("app.log");
    char buf[256];

    for (int i = 0; i < 5; ++i) {
        std::snprintf(buf, sizeof buf, "AAPL 261218C00200000 bid=%.2f ask=%.2f",
                5.10 + i * 0.01, 5.20 + i * 0.01);
        logger.log(LOG_LEVEL_DEBUG, "MarketData", buf);
    }

    std::snprintf(buf, sizeof buf, "Order %d rejected for client %s: %s",
            10001, "ACME", "price out of range");
    logger.log(LOG_LEVEL_ERROR, "OrderRouter", buf);

    std::snprintf(buf, sizeof buf, "Order %d rejected for client %s: %s",
            10002, "GLOBEX", "price out of range");
    logger.log(LOG_LEVEL_ERROR, "OrderRouter", buf);

    std::snprintf(buf, sizeof buf, "Heartbeat from exchange %s", "CBOE");
    logger.log(LOG_LEVEL_INFO, "Session", buf);

    std::cout << "Messages in last second: "
              << logger.getMessagesLastSecond() << '\n';
    if (const auto error = logger.getLastError()) {
        std::cout << "Last error: " << *error << '\n';
    }
    return 0;
}
#endif
