#pragma once

#include <gtest/gtest.h>

#include <chrono>
#include <filesystem>

namespace haylen::test {

// Edits package files the way an editor does while a test watches them.
class PackageEditFixture : public ::testing::Test {
  protected:
    // File times can be coarser than a test runs, so changes move the time forward explicitly.
    static void touch(const std::filesystem::path& file, int seconds) {
        std::filesystem::last_write_time(file, std::filesystem::last_write_time(file) + std::chrono::seconds(seconds));
    }
};

} // namespace haylen::test
