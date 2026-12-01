#include <gtest/gtest.h>

#include <stdexcept>
#include <string>

#include "support/MaterialShaders.hpp"

namespace haylen::test {

// A material that the tooling refuses fails the test with the exit status of the command and everything it printed, so the reason of a failure is never lost.
class MaterialShadersTest : public ::testing::Test {
  protected:
    // clang-format off
    static constexpr const char* kTwoProgramsSource = R"(@include haylen/material.glsl

@fs first_fs
@include_block haylen_fragment
void main() {
    haylen_output(color);
}
@end

@program first haylen_vs first_fs
@program second haylen_vs first_fs
)";
    // clang-format on
};

TEST_F(MaterialShadersTest, ThrowsTheOutputOfACommandThatFails) {
    std::string message;
    try {
        static_cast<void>(MaterialShaders::compile("twice", kTwoProgramsSource));
    } catch (const std::runtime_error& error) {
        message = error.what();
    }

    EXPECT_NE(message.find("failed with the exit status 1 and printed:"), std::string::npos) << message;
    EXPECT_NE(message.find("must declare exactly one"), std::string::npos) << message;
}

} // namespace haylen::test
