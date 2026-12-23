#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/io/MemoryReader.hpp"
#include "haylen/platform/SystemVideoDecodersClient.hpp"
#include "haylen/platform/VideoReaderClient.hpp"
#include "io/LentPackageReader.hpp"
#include "platform/SystemVideoDecodersService.hpp"
#include "support/FakeVideoDecoder.hpp"

namespace haylen::platform {

class SystemVideoDecodersServiceTest : public ::testing::Test {
  protected:
    // A file of the package whose reader the test watches, so it sees when the decoder lets the reader go.
    [[nodiscard]] std::shared_ptr<io::PackageReader> openFile() {
        const auto content = std::make_shared<const std::vector<std::uint8_t>>(std::vector<std::uint8_t>{'h', 'a', 'y', 'l', 'e', 'n'});
        auto reader = std::make_shared<io::MemoryReader>(content);
        file = reader;
        return reader;
    }

    std::weak_ptr<io::PackageReader> file;
    std::shared_ptr<test::FakeVideoDecoder::Log> log = std::make_shared<test::FakeVideoDecoder::Log>();
};

// A decoder of a platform reads its file through the reader that the contract lends it, and hands its frames, its samples and its clock back through the contract until the caller releases it with the reader.
TEST_F(SystemVideoDecodersServiceTest, OpensADecoderThatReadsThePackageThroughTheContract) {
    std::string read;
    // clang-format off
    SystemVideoDecodersService decoders([this, &read](std::shared_ptr<io::PackageReader> reader, std::string_view path) -> std::unique_ptr<NativeVideoDecoder> {
        std::array<std::uint8_t, 3> start{};
        reader->readExactly(reader->getSize() - start.size(), start);
        read = std::string(start.begin(), start.end()) + " " + std::string(path);
        return std::make_unique<test::FakeVideoDecoder>(test::FakeVideoDecoder::Settings{}, log);
    });
    // clang-format on

    const VideoReaderClient decoder = decoders.getClient().open(io::LentPackageReader::lend(openFile()), "videos/intro.mp4");
    EXPECT_EQ(read, "len videos/intro.mp4");
    EXPECT_EQ(decoder.getInfo().width, 4);
    EXPECT_EQ(decoder.getInfo().channels, 2U);

    const VideoReaderClient::Frame frame = decoder.readFrame();
    ASSERT_EQ(frame.read, VideoReaderClient::Read::Frame);
    EXPECT_EQ(frame.pixels.size(), 4U * 2U * 4U);
    EXPECT_EQ(frame.width, 4);

    const VideoReaderClient::Audio audio = decoder.readAudio(0.5);
    EXPECT_FALSE(audio.samples.empty());
    EXPECT_FALSE(audio.ended);

    decoder.play(1.5);
    decoder.pause();
    EXPECT_EQ(log->controls, (std::vector<std::string>{"play 1.5", "pause"}));
    EXPECT_FALSE(file.expired());

    decoder.release();
    EXPECT_TRUE(file.expired());
}

// A file that the platform cannot decode fails the call with the reason of the decoder, and the reader that the call lent goes at once.
TEST_F(SystemVideoDecodersServiceTest, ReleasesTheReaderOfAFileThatDoesNotOpen) {
    SystemVideoDecodersService decoders([](std::shared_ptr<io::PackageReader>, std::string_view) -> std::unique_ptr<NativeVideoDecoder> { throw std::runtime_error("The file is no video this platform decodes."); });

    try {
        static_cast<void>(decoders.getClient().open(io::LentPackageReader::lend(openFile()), "videos/broken.mp4"));
        FAIL() << "The decoders opened a file that the platform cannot decode.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_FAILED);
        EXPECT_EQ(std::string(error.what()), "The file is no video this platform decodes.");
    }

    EXPECT_TRUE(file.expired());
}

} // namespace haylen::platform
