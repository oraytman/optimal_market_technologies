#pragma once
#include <chrono>
#include <functional>
#include <optional>
#ifdef LOGGER_USE_NEW
#include "../src/logger-new.cpp"
using WallClock = Logger::WallClock;
#else
#ifdef _WIN32
#include <winsock2.h>
#else
#include <sys/time.h>
#endif

using WallClock = std::chrono::system_clock;
inline std::function<WallClock::time_point()> testClock = WallClock::now;
inline void readTestClock(timeval& value) {
    const auto us = std::chrono::duration_cast<std::chrono::microseconds>(
        testClock().time_since_epoch()).count();
    value.tv_sec = static_cast<decltype(value.tv_sec)>(us / 1000000);
    value.tv_usec = static_cast<long>(us % 1000000);
}
#include "logger_test_impl.hpp"
#endif
#include "test_directory.hpp"

