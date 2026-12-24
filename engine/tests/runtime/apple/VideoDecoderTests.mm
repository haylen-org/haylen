#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <span>
#include <utility>
#include <vector>

#import "runtime/apple/VideoDecoder.hpp"
#include "support/TurnedVideo.hpp"

namespace haylen::platform::apple {

class AppleVideoDecoderTest : public ::testing::Test {
  protected:
    // A video of the tests followed by an empty box of many megabytes, which stands for the rest of a long video, with the bytes that its readers read.
    class LongVideo final : public io::PackageReader {
      public:
        static constexpr std::uint64_t kRestBytes = std::uint64_t{64} << 20U;

        LongVideo() : video(test::TurnedVideo::open()->readWhole()) {
            // The size of the box, 64 megabytes in four bytes with the first one first, and its type.
            constexpr std::array<std::uint8_t, 8> kBox{0x04, 0x00, 0x00, 0x00, 'f', 'r', 'e', 'e'};
            size = video.size() + kRestBytes;
            video.insert(video.end(), kBox.begin(), kBox.end());
        }

        [[nodiscard]] std::uint64_t getSize() const noexcept override {
            return size;
        }

        [[nodiscard]] std::size_t read(std::uint64_t offset, std::span<std::uint8_t> target) override {
            const std::size_t count = static_cast<std::size_t>(std::min<std::uint64_t>(target.size(), size - std::min(offset, size)));
            for (std::size_t index = 0; index < count; ++index) {
                target[index] = offset + index < video.size() ? video[static_cast<std::size_t>(offset + index)] : std::uint8_t{0};
            }

            readBytes += count;
            return count;
        }

        [[nodiscard]] std::uint64_t getReadBytes() const noexcept {
            return readBytes;
        }

      private:
        std::vector<std::uint8_t> video;
        std::uint64_t size = 0;
        std::atomic<std::uint64_t> readBytes{0};
    };
};

TEST_F(AppleVideoDecoderTest, ShowsAVideoThatAPhoneRecordedTurnedUpright) {
    std::shared_ptr<io::PackageReader> file = test::TurnedVideo::open();
    auto decoder = std::make_unique<VideoDecoder>(file, "turned.mp4");
    test::TurnedVideo::expectUpright(std::move(decoder), std::move(file));
}

// AVFoundation keeps every byte that it asked for, so a phone runs out of memory on a long video whose rest it asks for at once.
TEST_F(AppleVideoDecoderTest, ReadsOnlyTheStartOfALongVideoToShowIt) {
    const auto file = std::make_shared<LongVideo>();
    test::TurnedVideo::expectUpright(std::make_unique<VideoDecoder>(file, "turned.mp4"), file);
    EXPECT_LT(file->getReadBytes(), LongVideo::kRestBytes / 4);
}

} // namespace haylen::platform::apple
