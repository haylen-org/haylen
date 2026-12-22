#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Log.hpp"
#include "haylen/graphics/ExternalTexture.hpp"
#include "haylen/platform/VideoStream.hpp"
#import "runtime/apple/HaylenVideoStream+Runtime.h"

#import <CoreVideo/CoreVideo.h>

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

    // A pixel buffer of 4 by 2 pixels in BGRA8, over an IOSurface or in memory of its own, which the test releases.
    [[nodiscard]] static CVPixelBufferRef makeBuffer(bool overSurface) {
        NSDictionary* surface = @{(__bridge NSString*)kCVPixelBufferIOSurfacePropertiesKey : @{}};
        NSDictionary* attributes = overSurface ? surface : @{};
        CVPixelBufferRef buffer = nullptr;
        const CVReturn made = CVPixelBufferCreate(kCFAllocatorDefault, 4, 2, kCVPixelFormatType_32BGRA, (__bridge CFDictionaryRef)attributes, &buffer);
        return made == kCVReturnSuccess ? buffer : nullptr;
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

// A pixel buffer over an IOSurface reaches the stream without a copy, which holds it until the stream ends, while a buffer in memory of its own fails the push with an engine error that says how to make one.
TEST_F(HaylenVideoStreamTest, HoldsAPixelBufferOverAnIOSurfaceWithoutACopy) {
    CVPixelBufferRef surface = makeBuffer(true);
    CVPixelBufferRef plain = makeBuffer(false);
    ASSERT_NE(surface, nullptr);
    ASSERT_NE(plain, nullptr);

    @autoreleasepool {
        auto stream = std::make_shared<VideoStream>(VideoStream::Format::Rgba8, 0, 0);
        HaylenVideoStream* pushing = [[HaylenVideoStream alloc] initWithStream:stream];
        EXPECT_EQ([pushing pushPixelBuffer:surface timestamp:1.0], YES);
        EXPECT_TRUE(stream->getExternalTexture()->hasNewFrame());
        EXPECT_EQ(CFGetRetainCount(surface), 2) << "The stream holds the buffer until the engine lets go of it.";

        EXPECT_EQ([pushing pushPixelBuffer:plain timestamp:2.0], NO);
        EXPECT_EQ(CFGetRetainCount(plain), 1);
        ASSERT_EQ(errors.size(), 1U);
        EXPECT_NE(errors[0].find("only over an IOSurface"), std::string::npos) << errors[0];

        pushing = nil;
        stream.reset();
    }

    EXPECT_EQ(CFGetRetainCount(surface), 1) << "A stream that ends lets go of the buffer that no engine received.";
    CVPixelBufferRelease(surface);
    CVPixelBufferRelease(plain);
}

} // namespace haylen::platform::apple
