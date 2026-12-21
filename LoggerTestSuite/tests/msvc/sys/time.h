#pragma once
// The original logger uses the POSIX clock. Supply it only for MSVC harnesses.
#include <winsock2.h>
#include <chrono>

inline int gettimeofday(timeval* value, void*) {
    if (!value) return -1;
    using namespace std::chrono;
    const auto now = system_clock::now().time_since_epoch();
    const auto sec = floor<seconds>(now);
    value->tv_sec = static_cast<long>(sec.count());
    value->tv_usec = static_cast<long>(duration_cast<microseconds>(now - sec).count());
    return 0;
}
