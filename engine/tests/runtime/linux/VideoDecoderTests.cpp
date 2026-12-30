#include <gtest/gtest.h>

#include <filesystem>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/ContractError.hpp"
#include "io/FileReader.hpp"
#include "runtime/linux/Gstreamer.hpp"
#include "runtime/linux/VideoDecoder.hpp"
#include "support/MissingPackage.hpp"
#include "support/TestPaths.hpp"
#include "support/TurnedVideo.hpp"

namespace haylen::platform::linux {

class LinuxVideoDecoderTest : public ::testing::Test {
  protected:
    // More pictures than the clip made for the tests holds, which bounds a read to its end.
    static constexpr int kMaxFrames = 10000;

    [[nodiscard]] static std::shared_ptr<io::PackageReader> open(const std::filesystem::path& file) {
        return std::make_shared<io::FileReader>(test::TestPaths::getData() / file, file.filename().string());
    }

    // Opens the file, or returns the sentence of a system that lacks GStreamer or the plugins of its format, which the test skips with.
    [[nodiscard]] std::optional<std::string> openDecoder(const std::filesystem::path& file) {
        try {
            decoder.emplace(gstreamer, open(file), file.filename().string());
        } catch (const core::ContractError& failure) {
            if (failure.getResult() != HAYLEN_RESULT_UNSUPPORTED) {
                throw;
            }

            return failure.what();
        }

        return std::nullopt;
    }

    std::shared_ptr<Gstreamer> gstreamer = std::make_shared<Gstreamer>();
    std::optional<VideoDecoder> decoder;
};

// The clip made for the tests plays through GStreamer: its size and length, pictures in order as RGBA rows, the sound and a seek.
TEST_F(LinuxVideoDecoderTest, DecodesPicturesAndSoundOfAClip) {
    if (const std::optional<std::string> missing = openDecoder("video/clip.mp4")) {
        GTEST_SKIP() << test::MissingPackage::report(*missing);
    }

    ASSERT_TRUE(decoder.has_value());
    const NativeVideoDecoder::Info& info = decoder->getInfo();
    ASSERT_GT(info.width, 0);
    ASSERT_GT(info.height, 0);
    EXPECT_GT(info.duration, 0.0);

    NativeVideoDecoder::Frame frame;
    double last = -1.0;
    for (int index = 0; index < 5; ++index) {
        ASSERT_EQ(decoder->readFrame(frame), NativeVideoDecoder::Read::Frame);
        EXPECT_EQ(frame.width, info.width);
        EXPECT_EQ(frame.pixels.size(), static_cast<std::size_t>(info.width) * static_cast<std::size_t>(info.height) * 4U);
        EXPECT_GT(frame.time, last);
        last = frame.time;
    }

    if (info.channels > 0) {
        std::vector<float> samples;
        decoder->readAudio(samples, 0.5);
        EXPECT_FALSE(samples.empty());
    }

    decoder->seek(info.duration * 0.5);
    ASSERT_EQ(decoder->readFrame(frame), NativeVideoDecoder::Read::Frame);
    EXPECT_GE(frame.time, info.duration * 0.5 - 0.5);

    int frames = 0;
    while (decoder->readFrame(frame) == NativeVideoDecoder::Read::Frame) {
        ASSERT_LT(++frames, kMaxFrames) << "The clip never ends.";
    }

    EXPECT_EQ(decoder->readFrame(frame), NativeVideoDecoder::Read::End);
}

TEST_F(LinuxVideoDecoderTest, ShowsAVideoThatAPhoneRecordedTurnedUpright) {
    if (const std::optional<std::string> missing = openDecoder(test::TurnedVideo::kFile)) {
        GTEST_SKIP() << test::MissingPackage::report(*missing);
    }

    std::shared_ptr<io::PackageReader> file = test::TurnedVideo::open();
    auto turned = std::make_unique<VideoDecoder>(gstreamer, file, "turned.mp4");
    test::TurnedVideo::expectUpright(std::move(turned), std::move(file));
}

// A file of sound alone opens through GStreamer and fails, since a video needs a picture.
TEST_F(LinuxVideoDecoderTest, RefusesFilesThatHoldNoPicture) {
    try {
        if (const std::optional<std::string> missing = openDecoder("audio/tone.ogg")) {
            GTEST_SKIP() << test::MissingPackage::report(*missing);
        }

        FAIL() << "A file of sound alone opened as a video.";
    } catch (const std::runtime_error& failure) {
        EXPECT_NE(std::string(failure.what()).find("holds no picture"), std::string::npos) << failure.what();
    }
}

} // namespace haylen::platform::linux
