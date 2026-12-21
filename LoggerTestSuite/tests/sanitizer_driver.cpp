#include <atomic>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <thread>
#include <vector>
#include <chrono>
#include "test_directory.hpp"

// Keep the production clock and class intact. Never call the sample program.
#ifdef LOGGER_USE_NEW
#include "../src/logger-new.cpp"
#else
#define main logger_unused_demo
#include "../src/logger.cpp"
#undef main
#endif

static bool exercise(Logger& logger, const std::string& mode) {
    if (mode == "memory") {
        for (std::size_t length : {0, 1, 63, 4096, 65536}) {
            std::vector<char> message(length + 1, 'x');
            message.back() = '\0';
            logger.log(LOG_LEVEL_ERROR, "Router", message.data());
            const auto last = logger.getLastError();
#ifdef LOGGER_USE_NEW
            if (!last || *last != message.data()) return false;
#else
            if (!last || std::strcmp(last, message.data()) != 0) return false;
#endif
        }
        return true;
    }
    if (mode == "threads") {
        // A single writer owns the stream. Readers query the same Logger.
        char message[] = "Concurrent message";
        std::atomic<bool> start{false};
        std::thread reader([&] {
            while (!start.load(std::memory_order_acquire)) std::this_thread::yield();
            for (int i = 0; i < 10000; ++i) {
                const auto last = logger.getLastError();
                volatile int count = logger.getMessagesLastSecond();
                (void)last;
                (void)count;
            }
        });
        start.store(true, std::memory_order_release);
        for (int i = 0; i < 1000; ++i)
            logger.log(LOG_LEVEL_ERROR, "Worker", message);
        reader.join();
        return static_cast<bool>(logger.getLastError());
    }
    if (mode == "undefined") {
        char message[] = "valid input";
        logger.log(LOG_LEVEL_INFO, "Test", message);
        std::this_thread::sleep_for(std::chrono::milliseconds(1050));
        for (int i = 0; i < 500; ++i)
            logger.log(i % 4, "Test", message);
        return logger.getMessagesLastSecond() > 0;
    }
    return false;
}

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    const auto dir = makeTestDirectory();
    bool ok;
    {
        Logger logger((dir / "app.log").string());
        ok = exercise(logger, argv[1]);
    }
    std::filesystem::remove_all(dir);
    std::cout << argv[1] << (ok ? " passed" : " failed") << '\n';
    return ok ? 0 : 1;
}


