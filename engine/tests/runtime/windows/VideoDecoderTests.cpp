#include <gtest/gtest.h>

#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/ContractError.hpp"
#include "io/FileReader.hpp"
#include "runtime/windows/MediaFoundation.hpp"
#include "runtime/windows/VideoDecoder.hpp"
#include "support/TestPaths.hpp"
#include "support/TurnedVideo.hpp"

namespace haylen::platform::windows {

class WindowsVideoDecoderTest : public ::testing::Test {
  protected:
    // More pictures than the clip made for the tests holds, which bounds a read to its end.
    static constexpr int kMaxFrames = 10000;

    [[nodiscard]] static std::shared_ptr<io::PackageReader> open(const char* name) {
        return std::make_shared<io::FileReader>(test::TestPaths::getData() / "video" / name, name);
    }

    std::shared_ptr<MediaFoundation> foundation = std::make_shared<MediaFoundation>();
};

// The clip made for the tests plays through Media Foundation: its size and length, pictures in order as RGBA rows, the sound and a seek.
TEST_F(WindowsVideoDecoderTest, DecodesPicturesAndSoundOfAClip) {
    VideoDecoder decoder(foundation, open("clip.mp4"), "clip.mp4");
    const NativeVideoDecoder::Info& info = decoder.getInfo();
    ASSERT_GT(info.width, 0);
    ASSERT_GT(info.height, 0);
    EXPECT_GT(info.duration, 0.0);

    NativeVideoDecoder::Frame frame;
    double last = -1.0;
    for (int index = 0; index < 5; ++index) {
        ASSERT_EQ(decoder.readFrame(frame), NativeVideoDecoder::Read::Frame);
        EXPECT_EQ(frame.width, info.width);
        EXPECT_EQ(frame.pixels.size(), static_cast<std::size_t>(info.width) * static_cast<std::size_t>(info.height) * 4U);
        EXPECT_GT(frame.time, last);
        last = frame.time;
    }

    if (info.channels > 0) {
        std::vector<float> samples;
        decoder.readAudio(samples, 0.5);
        EXPECT_FALSE(samples.empty());
    }

    decoder.seek(info.duration * 0.5);
    ASSERT_EQ(decoder.readFrame(frame), NativeVideoDecoder::Read::Frame);
    EXPECT_GE(frame.time, info.duration * 0.5 - 0.5);

    int frames = 0;
    while (decoder.readFrame(frame) == NativeVideoDecoder::Read::Frame) {
        ASSERT_LT(++frames, kMaxFrames) << "The clip never ends.";
    }

    EXPECT_EQ(decoder.readFrame(frame), NativeVideoDecoder::Read::End);
}

TEST_F(WindowsVideoDecoderTest, ShowsAVideoThatAPhoneRecordedTurnedUpright) {
    std::shared_ptr<io::PackageReader> file = test::TurnedVideo::open();
    auto turned = std::make_unique<VideoDecoder>(foundation, file, "turned.mp4");
    test::TurnedVideo::expectUpright(std::move(turned), std::move(file));
}

TEST_F(WindowsVideoDecoderTest, RefusesFilesThatAreNoVideo) {
    EXPECT_THROW(VideoDecoder(foundation, std::make_shared<io::FileReader>(test::TestPaths::getData() / "audio" / "tone.ogg", "tone.ogg"), "tone.ogg"), std::runtime_error);
}

// An N edition of Windows lacks Media Foundation, so a video there answers with what to install, each time it opens, and nothing else of the app needs those libraries.
TEST_F(WindowsVideoDecoderTest, SaysWhatToInstallOnAWindowsWithoutMediaFoundation) {
    const auto missing = std::make_shared<MediaFoundation>(L"haylen-missing.dll");
    for (int attempt = 0; attempt < 2; ++attempt) {
        try {
            const VideoDecoder decoder(missing, open("clip.mp4"), "clip.mp4");
            FAIL() << "The video opened without Media Foundation.";
        } catch (const core::ContractError& error) {
            EXPECT_EQ(error.getResult(), HAYLEN_RESULT_UNSUPPORTED);
            EXPECT_NE(std::string_view(error.what()).find(MediaFoundation::kInstall), std::string_view::npos);
        }
    }
}

} // namespace haylen::platform::windows
