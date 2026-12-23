#pragma once
#ifdef _MSC_VER
#include <winsock2.h>
#include <chrono>

// POSIX wall clock for the unmodified logger on Windows.
inline int gettimeofday(timeval* tv, void*) {
    if (!tv) return -1;
    using namespace std::chrono;
    const auto now = system_clock::now().time_since_epoch();
    const auto sec = floor<seconds>(now);
    tv->tv_sec = static_cast<long>(sec.count());
    tv->tv_usec = static_cast<long>(duration_cast<microseconds>(now - sec).count());
    return 0;
}
#endif
