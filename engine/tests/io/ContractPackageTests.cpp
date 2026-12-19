#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/ContractError.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/io/PackageProvider.hpp"
#include "haylen/io/PackageReader.hpp"
#include "haylen/io/PackageReaderClient.hpp"
#include "io/ContractPackage.hpp"
#include "io/LentPackageReader.hpp"

namespace haylen::io {

// A plugin that hands the files of a package in memory to the engine through `haylen.io.Package`.
class ContractPackageTest : public ::testing::Test {
  protected:
    class Files final : public PackageProvider {
      public:
        explicit Files(const Package& served) noexcept : package(served) {}

        void list(std::string_view directory, HaylenSink sink) override {
            for (const std::string& path : package.list(directory)) {
                const HaylenIoPackageFile file = PackageClient::File::toC({.path = path});
                sink.write(sink.user, &file);
            }
        }
        [[nodiscard]] bool exists(std::string_view path) override {
            return package.exists(path);
        }
        [[nodiscard]] std::uint64_t getSize(std::string_view path) override {
            return package.getFileSize(path);
        }
        [[nodiscard]] PackageReaderClient open(std::string_view path) override {
            return LentPackageReader::lend(package.openReader(path));
        }

      private:
        const Package& package;
    };

    MemoryPackage source{"plugin", {{"content/maps/one.json", {'{', '}'}}, {"content/maps/two.json", {'[', '1', ']'}}, {"content/logo.png", {1, 2, 3, 4}}}};
    Files files{source};
};

TEST_F(ContractPackageTest, ReadsTheFilesOfAPackageOfAPlugin) {
    const ContractPackage package(files.getClient(), "maps");
    EXPECT_EQ(package.getName(), "maps");
    EXPECT_EQ(package.list("content/maps"), (std::vector<std::string>{"content/maps/one.json", "content/maps/two.json"}));
    EXPECT_TRUE(package.exists("content/logo.png"));
    EXPECT_FALSE(package.exists("content/missing.png"));
    EXPECT_EQ(package.getFileSize("content/logo.png"), 4U);

    // A file streams through a reader of the contract, and the package reads its assets as every package does.
    const std::unique_ptr<PackageReader> reader = package.openReader("content/logo.png");
    std::array<std::uint8_t, 2> middle{};
    EXPECT_EQ(reader->read(1, middle), 2U);
    EXPECT_EQ(middle, (std::array<std::uint8_t, 2>{2, 3}));
    EXPECT_EQ(package.readAssetText("maps/two.json"), "[1]");

    // A failure of the plugin reaches the caller with the reason of the plugin.
    EXPECT_THROW(static_cast<void>(package.getFileSize("content/missing.png")), core::ContractError);
}

} // namespace haylen::io
