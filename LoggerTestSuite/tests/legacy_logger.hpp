#pragma once
// Keep the sample main out of the test translation unit.
#define LOGGER_NO_DEMO_MAIN
#include "../src/logger.cpp"
#undef LOGGER_NO_DEMO_MAIN

#include <filesystem>
#include <random>
inline std::filesystem::path makeTestDirectory() {
    std::random_device rd;
    for (int i = 0; i < 64; ++i) {
        auto path = std::filesystem::temp_directory_path() / ("logger-" + std::to_string(rd()));
        if (std::filesystem::create_directory(path)) return path;
    }
    throw std::runtime_error("Cannot create test directory");
}
