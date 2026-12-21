#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Log.hpp"
#include "haylen/platform/VideoStream.hpp"
#import "runtime/apple/HaylenVideoStream+Runtime.h"

namespace haylen::platform::apple {

class HaylenVideoStreamTest : public ::testing::Test {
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

// A frame that the stream refuses, here one with no width, fails the push of the plugin and leaves an engine error that names the method, instead of a C++ exception that ends the process.
TEST_F(HaylenVideoStreamTest, TurnsAFailedPushIntoAnEngineError) {
    HaylenVideoStream* stream = [[HaylenVideoStream alloc] initWithStream:std::make_shared<VideoStream>(VideoStream::Format::Rgba8, 0, 0)];
    const std::array<std::uint8_t, 4> pixel{};

    const BOOL pushed = [stream pushPixels:pixel.data() width:0 height:1 stride:4 timestamp:0.0];

    EXPECT_EQ(pushed, NO);
    ASSERT_EQ(errors.size(), 1U);
    EXPECT_NE(errors[0].find("\"-[HaylenVideoStream pushPixels:width:height:stride:timestamp:]\""), std::string::npos) << errors[0];
    EXPECT_NE(errors[0].find("positive width and height"), std::string::npos) << errors[0];
}

} // namespace haylen::platform::apple
