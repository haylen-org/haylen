#pragma once

#include <gtest/gtest.h>

#include <string>

namespace haylen::test {

// A package of the system that a test needs and that this machine lacks. A test that skips for it tells the sentence through this class, so the results of the run tell such a skip apart from a limit of the platform, and `haylen engine test --require-packages` fails on it.
class MissingPackage final {
  public:
    MissingPackage() = delete;

    // Marks the running test and returns the sentence that it skips with.
    [[nodiscard]] static std::string report(const std::string& reason) {
        testing::Test::RecordProperty("missingPackage", "true");
        return reason;
    }
};

} // namespace haylen::test
