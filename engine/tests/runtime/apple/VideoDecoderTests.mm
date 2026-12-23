#include <gtest/gtest.h>

#include <memory>
#include <utility>

#import "runtime/apple/VideoDecoder.hpp"
#include "support/TurnedVideo.hpp"

namespace haylen::platform::apple {

TEST(AppleVideoDecoderTest, ShowsAVideoThatAPhoneRecordedTurnedUpright) {
    std::shared_ptr<io::PackageReader> file = test::TurnedVideo::open();
    auto decoder = std::make_unique<VideoDecoder>(file, "turned.mp4");
    test::TurnedVideo::expectUpright(std::move(decoder), std::move(file));
}

} // namespace haylen::platform::apple
