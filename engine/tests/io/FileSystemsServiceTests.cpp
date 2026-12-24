#include <gtest/gtest.h>

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/assets/Handle.hpp"
#include "haylen/assets/LoadError.hpp"
#include "haylen/assets/LoadState.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/audio/Sound.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/io/FileSystemsClient.hpp"
#include "haylen/io/MemoryReader.hpp"
#include "haylen/io/PackageClient.hpp"
#include "haylen/io/PackageProvider.hpp"
#include "haylen/io/PackageReader.hpp"
#include "haylen/io/PackageReaderClient.hpp"
#include "io/LentPackageReader.hpp"
#include "support/EngineFixture.hpp"
#include "support/Owners.hpp"
#include "support/TestFiles.hpp"

namespace haylen::io {

// Plugins of every language mount file systems by scheme through `haylen.io.FileSystems`, so a file that the person picked loads as an asset by its address.
class FileSystemsServiceTest : public ::testing::Test {
  protected:
    // The files that the person picked, which a plugin reads by their addresses and streams to the engine through readers, so no whole file crosses as bytes.
    class PickedFiles final : public PackageProvider {
      public:
        static constexpr std::string_view kPhoto = "picked://shots/12";

        void list(std::string_view, HaylenSink) override {}
        [[nodiscard]] bool exists(std::string_view path) override {
            return path == kPhoto;
        }
        [[nodiscard]] std::uint64_t getSize(std::string_view path) override {
            return require(path).size();
        }
        [[nodiscard]] PackageReaderClient open(std::string_view path) override {
            opened.emplace_back(path);
            return LentPackageReader::lend(std::make_unique<MemoryReader>(photo));
        }
        void release() noexcept override {
            ++releases;
        }

        std::vector<std::string> opened;
        int releases = 0;

      private:
        [[nodiscard]] const std::vector<std::uint8_t>& require(std::string_view path) const {
            if (path != kPhoto) {
                throw std::runtime_error("The person picked no such file.");
            }

            return *photo;
        }

        std::shared_ptr<const std::vector<std::uint8_t>> photo = std::make_shared<const std::vector<std::uint8_t>>(test::TestFiles::pngImage(64, 32, 0xFFFFFFFFU));
    };

    // A file system that cannot wait for its source, as a server seen from a page, whose answer and bytes arrive when the test lets them.
    class ArrivingFiles final : public PackageProvider {
      public:
        static constexpr std::string_view kPhoto = "arriving://photos/3";

        // The reader of the file, which reads only the bytes that arrived.
        class Reader final : public PackageReader {
          public:
            explicit Reader(ArrivingFiles& value) noexcept : files(value) {}

            [[nodiscard]] std::uint64_t getSize() const noexcept override {
                return files.photo.size();
            }

            [[nodiscard]] std::size_t read(std::uint64_t offset, std::span<std::uint8_t> target) override {
                const std::uint64_t size = files.photo.size();
                const std::uint64_t there = files.arrived.load();
                if (offset < size && offset >= there) {
                    throw Waiting("The bytes of the photo have not arrived.", offset);
                }

                const std::size_t count = static_cast<std::size_t>(std::min<std::uint64_t>(target.size(), std::min(size, there) - std::min(offset, size)));
                std::memcpy(target.data(), files.photo.data() + offset, count);
                return count;
            }

            [[nodiscard]] bool isWaiting(std::uint64_t offset) noexcept override {
                const std::uint64_t size = files.photo.size();
                return offset < size && std::min(size, offset + kReadyBytes) > files.arrived.load();
            }

          private:
            ArrivingFiles& files;
        };

        void list(std::string_view, HaylenSink) override {}
        [[nodiscard]] bool exists(std::string_view path) override {
            return path == kPhoto;
        }
        [[nodiscard]] std::uint64_t getSize(std::string_view) override {
            requireAnswer();
            return photo.size();
        }
        [[nodiscard]] PackageReaderClient open(std::string_view) override {
            requireAnswer();
            return LentPackageReader::lend(std::make_shared<Reader>(*this));
        }
        void release() noexcept override {}

        std::vector<std::uint8_t> photo = test::TestFiles::pngImage(64, 32, 0xFFFFFFFFU);
        std::atomic<bool> answered{false};
        std::atomic<std::uint64_t> arrived{0};

      private:
        void requireAnswer() const {
            if (!answered.load()) {
                throw core::ContractError(HAYLEN_RESULT_WAITING, "The source of the photo has not answered yet.");
            }
        }
    };

    // The file systems outlive the engine, as a plugin keeps its file system until the engine releases it.
    PickedFiles picked;
    ArrivingFiles arriving;
    test::EngineFixture fixture;
};

TEST_F(FileSystemsServiceTest, AFileOfAFileSystemLoadsAsATextureByItsAddress) {
    fixture.frames(1);
    core::Engine& engine = fixture.engine();
    const auto fileSystems = engine.getClient<FileSystemsClient>();
    const HaylenHandle mounted = fileSystems.add("picked", "file-picker", picked.getClient(), test::Owners::make(engine));

    // The file system receives the address as the app wrote it and streams the file through a reader.
    const graphics::Texture photo = engine.getAssets().load<graphics::Texture>("texture", PickedFiles::kPhoto);
    EXPECT_EQ(photo.getWidth(), 64);
    EXPECT_EQ(picked.opened, (std::vector<std::string>{std::string(PickedFiles::kPhoto)}));
    EXPECT_FALSE(engine.getPackage().assetExists("picked://shots/13"));

    // A scheme that a file system reads takes no second one, and once the file system leaves, nothing reads its addresses.
    try {
        fileSystems.add("picked", "photo-library", picked.getClient(), test::Owners::make(engine));
        FAIL() << "Two file systems read the addresses of one scheme.";
    } catch (const core::ContractError& error) {
        EXPECT_NE(std::string(error.what()).find("\"file-picker\""), std::string::npos) << error.what();
    }

    EXPECT_THROW(fileSystems.add("Picked", "photo-library", picked.getClient(), test::Owners::make(engine)), core::ContractError);
    fileSystems.remove(mounted);
    EXPECT_EQ(picked.releases, 1);
    EXPECT_FALSE(engine.getPackage().assetExists(PickedFiles::kPhoto));
    EXPECT_THROW(static_cast<void>(engine.getPackage().readAsset(PickedFiles::kPhoto)), std::runtime_error);
}

// A load that returns the asset at once never waits, while an asynchronous load or read of bytes opens the file again until its source answered and goes on from the bytes it read once more of them arrived.
TEST_F(FileSystemsServiceTest, AnAsynchronousLoadGoesOnOnceTheBytesOfItsFileArrived) {
    fixture.frames(1);
    core::Engine& engine = fixture.engine();
    const auto fileSystems = engine.getClient<FileSystemsClient>();
    const HaylenHandle mounted = fileSystems.add("arriving", "arriving-files", arriving.getClient(), test::Owners::make(engine));

    try {
        static_cast<void>(engine.getAssets().load<graphics::Texture>("texture", ArrivingFiles::kPhoto));
        FAIL() << "A load that returns the asset at once waited for bytes that had not arrived.";
    } catch (const std::exception& error) {
        EXPECT_NE(std::string(error.what()).find("\"loadAsync\""), std::string::npos) << error.what();
    }

    const assets::Handle<graphics::Texture> photo = engine.getAssets().loadAsync<graphics::Texture>("texture", ArrivingFiles::kPhoto);
    std::optional<std::vector<std::uint8_t>> tail;
    // clang-format off
    engine.getAssets().bytesAsync(ArrivingFiles::kPhoto, 8, arriving.photo.size(), [&tail](core::Result<std::vector<std::uint8_t>, assets::LoadError> bytes) {
        ASSERT_TRUE(bytes.isOk()) << bytes.getFailure().what();
        tail = std::move(bytes).getValue();
    });
    // clang-format on
    fixture.frames(5);
    EXPECT_EQ(photo.getState(), assets::LoadState::Loading);

    // A decoder that reads its file itself meets the same bytes that have not arrived.
    arriving.answered = true;
    try {
        static_cast<void>(engine.getAssets().load<std::shared_ptr<audio::SoundData>>("sound", ArrivingFiles::kPhoto, core::Json{{"stream", true}}));
        FAIL() << "A load that returns the asset at once waited for bytes that its decoder reads.";
    } catch (const assets::LoadError& error) {
        EXPECT_NE(std::string(error.what()).find("\"loadAsync\""), std::string::npos) << error.what();
    }

    arriving.arrived = arriving.photo.size() / 2;
    fixture.frames(5);
    EXPECT_EQ(photo.getState(), assets::LoadState::Loading);

    EXPECT_FALSE(tail.has_value());

    arriving.arrived = arriving.photo.size();
    ASSERT_TRUE(fixture.frameUntil([&photo, &tail] { return photo.getState() != assets::LoadState::Loading && tail.has_value(); }));
    EXPECT_EQ(*tail, std::vector<std::uint8_t>(arriving.photo.begin() + 8, arriving.photo.end()));
    ASSERT_EQ(photo.getError(), nullptr) << photo.getError()->what();
    EXPECT_EQ(photo.get().getWidth(), 64);
    fileSystems.remove(mounted);
}

} // namespace haylen::io
