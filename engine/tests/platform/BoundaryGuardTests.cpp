#include <gtest/gtest.h>

#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Log.hpp"
#include "platform/BoundaryGuard.hpp"

namespace haylen::platform {

class BoundaryGuardTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        listener = core::Log::addListener([this](core::Log::Level level, std::string_view line) {
            if (level == core::Log::Level::Error) {
                errors.emplace_back(line);
            }
        });
        // clang-format on
    }

    void TearDown() override {
        core::Log::removeListener(listener);
    }

    std::vector<std::string> errors;
    std::uint64_t listener = 0;
};

// An entry that fails becomes an engine error that names it and the reason, and no exception reaches the caller.
TEST_F(BoundaryGuardTest, TurnsAFailedEntryIntoAnEngineError) {
    bool ran = false;
    BoundaryGuard::run("haylen_web_restart", [&ran] { ran = true; });
    EXPECT_NO_THROW(BoundaryGuard::run("haylen_web_emit", [] { throw std::runtime_error("The payload is not valid JSON."); }));

    EXPECT_TRUE(ran);
    ASSERT_EQ(errors.size(), 1U);
    EXPECT_NE(errors[0].find("\"haylen_web_emit\""), std::string::npos) << errors[0];
    EXPECT_NE(errors[0].find("The payload is not valid JSON."), std::string::npos) << errors[0];
}

// An entry that answers a value answers its own value, or the value of its failure once it fails.
TEST_F(BoundaryGuardTest, AnswersTheValueOfTheFailureOnceAnEntryFails) {
    const int answered = BoundaryGuard::run("haylen_web_stop", -1, [] { return 7; });
    const int failed = BoundaryGuard::run("haylen_web_stop", -1, []() -> int { throw std::invalid_argument("No app runs."); });

    EXPECT_EQ(answered, 7);
    EXPECT_EQ(failed, -1);
    ASSERT_EQ(errors.size(), 1U);
    EXPECT_NE(errors[0].find("No app runs."), std::string::npos) << errors[0];
}

// A value that is no C++ exception, such as one that a library of C++ throws, stops at the entry as well.
TEST_F(BoundaryGuardTest, StopsAFailureThatIsNoStandardException) {
    EXPECT_NO_THROW(BoundaryGuard::run("Java_dev_haylen_HaylenBridge_nativeEmit", [] { throw 3; }));

    ASSERT_EQ(errors.size(), 1U);
    EXPECT_NE(errors[0].find("\"Java_dev_haylen_HaylenBridge_nativeEmit\""), std::string::npos) << errors[0];
    EXPECT_NE(errors[0].find("not a C++ exception"), std::string::npos) << errors[0];
}

} // namespace haylen::platform
