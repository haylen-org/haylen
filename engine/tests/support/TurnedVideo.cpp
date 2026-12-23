#include "support/TurnedVideo.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <utility>

#include "graphics/PictureTurn.hpp"
#include "haylen/platform/VideoReaderClient.hpp"
#include "io/FileReader.hpp"
#include "platform/VideoReaderService.hpp"
#include "support/TestPaths.hpp"

namespace haylen::test {

std::shared_ptr<io::PackageReader> TurnedVideo::open() {
    return std::make_shared<io::FileReader>(TestPaths::getData() / kFile, "turned.mp4");
}

void TurnedVideo::expectUpright(std::unique_ptr<platform::NativeVideoDecoder> decoder, std::shared_ptr<io::PackageReader> file) {
    const platform::VideoReaderClient reader = platform::VideoReaderService::lend(std::move(decoder), std::move(file));
    const platform::VideoReaderClient::Info stored = reader.getInfo();
    const platform::VideoReaderClient::Info info = graphics::PictureTurn::makeUpright(stored);
    graphics::ExternalTexture::Frame frame;
    const platform::VideoReaderClient::Frame picture = reader.readFrame();
    const bool shown = picture.read == platform::VideoReaderClient::Read::Frame;
    if (shown) {
        graphics::PictureTurn::write(stored, picture, frame);
    }

    reader.release();
    ASSERT_TRUE(shown);
    EXPECT_EQ(info.width, 64);
    EXPECT_EQ(info.height, 96);
    ASSERT_EQ(frame.width, 64);
    ASSERT_EQ(frame.height, 96);
    expectColor(frame, 16, 16, {0, 0, 255});
    expectColor(frame, 48, 16, {255, 0, 0});
    expectColor(frame, 16, 48, {255, 255, 255});
    expectColor(frame, 48, 48, {0, 255, 0});
    expectColor(frame, 32, 80, {0, 0, 0});
}

void TurnedVideo::expectColor(const graphics::ExternalTexture::Frame& frame, int column, int row, std::array<int, 3> color) {
    const std::size_t pixel = static_cast<std::size_t>(row * frame.width + column) * 4U;
    for (std::size_t channel = 0; channel < color.size(); ++channel) {
        EXPECT_NEAR(static_cast<int>(frame.pixels[pixel + channel]), color[channel], kTolerance) << "Channel " << channel << " of the pixel " << column << ", " << row << ".";
    }
}

} // namespace haylen::test
