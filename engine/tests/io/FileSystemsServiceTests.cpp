#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/assets/Manager.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/io/FileSystemsClient.hpp"
#include "haylen/io/MemoryReader.hpp"
#include "haylen/io/PackageClient.hpp"
#include "haylen/io/PackageProvider.hpp"
#include "haylen/io/PackageReaderClient.hpp"
#include "io/LentPackageReader.hpp"
#include "support/EngineFixture.hpp"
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

    // The file system outlives the engine, as a plugin keeps its file system until the engine releases it.
    PickedFiles picked;
    test::EngineFixture fixture;
};

TEST_F(FileSystemsServiceTest, AFileOfAFileSystemLoadsAsATextureByItsAddress) {
    fixture.frames(1);
    core::Engine& engine = fixture.engine();
    const auto fileSystems = engine.getClient<FileSystemsClient>();
    const HaylenHandle mounted = fileSystems.add("picked", picked.getClient(), 0);

    // The file system receives the address as the app wrote it and streams the file through a reader.
    const graphics::Texture photo = engine.getAssets().load<graphics::Texture>("texture", PickedFiles::kPhoto);
    EXPECT_EQ(photo.getWidth(), 64);
    EXPECT_EQ(picked.opened, (std::vector<std::string>{std::string(PickedFiles::kPhoto)}));
    EXPECT_FALSE(engine.getPackage().assetExists("picked://shots/13"));

    // A scheme that a file system reads takes no second one, and once the file system leaves, nothing reads its addresses.
    EXPECT_THROW(static_cast<void>(fileSystems.add("picked", picked.getClient(), 0)), core::ContractError);
    EXPECT_THROW(static_cast<void>(fileSystems.add("Picked", picked.getClient(), 0)), core::ContractError);
    fileSystems.remove(mounted);
    EXPECT_EQ(picked.releases, 1);
    EXPECT_FALSE(engine.getPackage().assetExists(PickedFiles::kPhoto));
    EXPECT_THROW(static_cast<void>(engine.getPackage().readAsset(PickedFiles::kPhoto)), std::runtime_error);
}

} // namespace haylen::io
