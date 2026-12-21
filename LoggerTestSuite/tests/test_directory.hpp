#pragma once
#include <filesystem>
#include <random>
#include <string>
#include <stdexcept>
inline std::filesystem::path makeTestDirectory() {
    std::random_device rd;
    for (int i = 0; i < 64; ++i) {
        auto path = std::filesystem::temp_directory_path() / ("logger-" + std::to_string(rd()));
        if (std::filesystem::create_directory(path)) return path;
    }
    throw std::runtime_error("Cannot create test directory");
}

