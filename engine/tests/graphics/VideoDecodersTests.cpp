#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "graphics/VideoDecodersService.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/graphics/VideoDecoderClient.hpp"
#include "haylen/graphics/VideoDecodersClient.hpp"
#include "haylen/io/MemoryReader.hpp"
#include "haylen/platform/VideoReaderClient.hpp"
#include "haylen/test/FakeGraphicsVideoDecoder.hpp"
#include "io/ContractPackageReader.hpp"
#include "io/LentPackageReader.hpp"
#include "platform/NativeVideoDecoder.hpp"
#include "platform/VideoReaderService.hpp"
#include "support/EngineFixture.hpp"
#include "support/FakeVideoDecoder.hpp"
#include "support/Owners.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::graphics {

class VideoDecodersTest : public ::testing::Test {
  protected:
    // A file whose reader the test watches, so it sees when the decoders let it go.
    [[nodiscard]] io::PackageReaderClient lendFile(std::string_view contents) {
        const auto bytes = std::make_shared<const std::vector<std::uint8_t>>(contents.begin(), contents.end());
        auto reader = std::make_shared<io::MemoryReader>(bytes);
        file = reader;
        return io::LentPackageReader::lend(reader);
    }

    // The decoders of the platform of the headless device, which name each file they open in `opened`.
    void useSystemDecoders(test::EngineFixture& fixture) {
        // clang-format off
        fixture.device().setVideoOpener([this](std::shared_ptr<io::PackageReader>, std::string_view path) -> std::unique_ptr<platform::NativeVideoDecoder> {
            opened.emplace_back("system " + std::string(path));
            return std::make_unique<test::FakeVideoDecoder>(test::FakeVideoDecoder::Settings{}, log);
        });
        // clang-format on
    }

    // A decoder of a plugin of the files that start with "MOVIE", whose readers have 8 pixels in a row.
    void answerMovies(test::FakeGraphicsVideoDecoder& fake) {
        // clang-format off
        fake.answers.listExtensions = [](HaylenSink extensions) {
            const HaylenGraphicsVideoDecoderExtension extension = VideoDecoderClient::Extension::toC({.text = ".movie", .next = nullptr});
            extensions.write(extensions.user, &extension);
        };
        fake.answers.recognizes = [](io::PackageReaderClient reader) {
            std::array<std::uint8_t, 5> start{};
            const varn::dataview::DataView view = varn::dataview::DataView::wrap(start.data(), start.size(), {});
            if (reader.getSize() < start.size() || reader.read(0, view.handle()) != start.size()) {
                return false;
            }

            return std::string_view(reinterpret_cast<const char*>(start.data()), start.size()) == "MOVIE";
        };
        fake.answers.open = [this](io::PackageReaderClient reader, std::string_view path) {
            opened.emplace_back("plugin " + std::string(path));
            test::FakeVideoDecoder::Settings settings;
            settings.info.width = 8;
            return platform::VideoReaderService::lend(std::make_unique<test::FakeVideoDecoder>(settings, log), std::make_shared<io::ContractPackageReader>(reader));
        };
        // clang-format on
    }

    [[nodiscard]] static HaylenResult resultOf(const std::function<void()>& call) {
        try {
            call();
        } catch (const core::ContractError& error) {
            return error.getResult();
        }

        return HAYLEN_RESULT_OK;
    }

    std::weak_ptr<io::PackageReader> file;
    std::vector<std::string> opened;
    std::shared_ptr<test::FakeVideoDecoder::Log> log = std::make_shared<test::FakeVideoDecoder::Log>();
};

// A file whose first bytes the decoder of a plugin recognizes opens through it while its owner lives, and every other file opens through the decoders of the platform.
TEST_F(VideoDecodersTest, OpensTheFilesOfAPluginThroughItsDecoderAndTheRestThroughThePlatform) {
    test::EngineFixture fixture;
    useSystemDecoders(fixture);
    const VideoDecodersClient decoders(fixture.engine().findObject(core::Names::intern(VideoDecodersClient::kName)));
    const core::LifetimesClient lifetimes(fixture.engine().findObject(core::Names::intern(core::LifetimesClient::kName)));
    test::FakeGraphicsVideoDecoder fake;
    answerMovies(fake);
    const HaylenOwner owner = lifetimes.create({.parent = 0, .next = nullptr});
    decoders.add(fake.getClient(), owner);

    const platform::VideoReaderClient movie = decoders.open(lendFile("MOVIE frames"), "videos/intro.movie");
    EXPECT_EQ(movie.getInfo().width, 8);
    movie.release();
    EXPECT_TRUE(file.expired());

    const platform::VideoReaderClient other = decoders.open(lendFile("ftyp frames"), "videos/intro.mp4");
    EXPECT_EQ(other.getInfo().width, 4);
    other.release();

    lifetimes.end(owner);
    const platform::VideoReaderClient after = decoders.open(lendFile("MOVIE frames"), "videos/outro.movie");
    after.release();
    EXPECT_EQ(opened, (std::vector<std::string>{"plugin videos/intro.movie", "system videos/intro.mp4", "system videos/outro.movie"}));
}

// A decoder needs the extensions of its files, each with its dot, and a decoder that left fails its removal as stale.
TEST_F(VideoDecodersTest, RefusesADecoderWithoutExtensionsAndAStaleRemoval) {
    test::EngineFixture fixture;
    const VideoDecodersClient decoders(fixture.engine().findObject(core::Names::intern(VideoDecodersClient::kName)));
    test::FakeGraphicsVideoDecoder silent;
    EXPECT_EQ(resultOf([&] { decoders.add(silent.getClient(), test::Owners::make(fixture.engine())); }), HAYLEN_RESULT_INVALID);

    test::FakeGraphicsVideoDecoder dotless;
    // clang-format off
    dotless.answers.listExtensions = [](HaylenSink extensions) {
        const HaylenGraphicsVideoDecoderExtension extension = VideoDecoderClient::Extension::toC({.text = "mkv", .next = nullptr});
        extensions.write(extensions.user, &extension);
    };
    // clang-format on
    EXPECT_EQ(resultOf([&] { decoders.add(dotless.getClient(), test::Owners::make(fixture.engine())); }), HAYLEN_RESULT_INVALID);

    test::FakeGraphicsVideoDecoder fake;
    answerMovies(fake);
    const HaylenHandle handle = decoders.add(fake.getClient(), test::Owners::make(fixture.engine()));
    decoders.remove(handle);
    EXPECT_EQ(resultOf([&] { decoders.remove(handle); }), HAYLEN_RESULT_STALE);
}

// Without decoders of the platform a file that no plugin decoder recognizes fails with `unsupported`, and a decoder whose look at the file fails keeps its result, while the lent file goes at once in both cases.
TEST_F(VideoDecodersTest, ReleasesTheFileThatNoDecoderOpens) {
    test::EngineFixture fixture;
    VideoDecodersService service;
    service.start(core::Owners(fixture.engine().getKernel()), {});
    EXPECT_EQ(resultOf([&] { static_cast<void>(service.getClient().open(lendFile("ftyp frames"), "videos/intro.mp4")); }), HAYLEN_RESULT_UNSUPPORTED);
    EXPECT_TRUE(file.expired());

    test::FakeGraphicsVideoDecoder failing;
    answerMovies(failing);
    failing.answers.recognizes = [](io::PackageReaderClient) -> bool { throw core::ContractError(HAYLEN_RESULT_FAILED, "The decoder could not read the file."); };
    service.getClient().add(failing.getClient(), test::Owners::make(fixture.engine()));
    EXPECT_EQ(resultOf([&] { static_cast<void>(service.getClient().open(lendFile("MOVIE frames"), "videos/intro.movie")); }), HAYLEN_RESULT_FAILED);
    EXPECT_TRUE(file.expired());
    service.stop();
}

} // namespace haylen::graphics
