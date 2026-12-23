#include <atomic>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <thread>
#include <vector>
#include <cstdlib>
#include "test_directory.hpp"
#define LOGGER_NO_DEMO_MAIN
#include "../src/logger.cpp"
#undef LOGGER_NO_DEMO_MAIN

int main(int argc, char** argv) {
    if (argc != 2) { std::cerr << "Usage: sanitizer_driver memory|threads|undefined\n"; return 2; }
    const std::string mode = argv[1];
    const auto dir = makeTestDirectory();
    int result = 0;
    {
        Logger logger((dir / "app.log").string());
        if (mode == "memory") {
            // Check ownership without dereferencing a deallocated buffer.
            std::vector<char> message(64);
            std::strcpy(message.data(), "Order rejected");
            logger.log(LOG_LEVEL_ERROR, "OrderRouter", message.data());
            std::strcpy(message.data(), "Heartbeat");
            const auto last = logger.getLastError();
            if (last != "Order rejected") {
                std::cerr << "Expected Order rejected after buffer reuse, got "
                          << last.value_or("(null)") << std::endl;
                result = 1;
            }
        } else if (mode == "threads") {
            std::atomic<bool> start{false};
            std::vector<std::thread> threads;
            // Static buffer remains alive, so TSan focuses on shared Logger state.
            static char message[] = "Concurrent message";
            for (int i = 0; i < 4; ++i) {
                threads.emplace_back([&] {
                    while (!start.load(std::memory_order_acquire)) std::this_thread::yield();
                    for (int j = 0; j < 1000; ++j) {
                        logger.log(j % 4, "Worker", message);
                        (void)logger.getMessagesLastSecond();
                        (void)logger.getLastError();
                    }
                });
            }
            start.store(true, std::memory_order_release);
            for (auto& t : threads) t.join();
        } else if (mode == "undefined") {
            char message[] = "valid input";
            for (int i = 0; i < 500; ++i) logger.log(i % 4, "Test", message);
        } else { return 2; }
    }
    std::filesystem::remove_all(dir);
    return result;
}
