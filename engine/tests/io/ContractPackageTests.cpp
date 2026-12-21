#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "haylen/core/ContractError.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/io/PackageReader.hpp"
#include "io/ContractPackage.hpp"
#include "support/PluginPackage.hpp"

namespace haylen::io {

// A plugin hands the files of a package in memory to the engine through `haylen.io.Package`.
class ContractPackageTest : public ::testing::Test {
  protected:
    MemoryPackage source{"plugin", {{"content/maps/one.json", {'{', '}'}}, {"content/maps/two.json", {'[', '1', ']'}}, {"content/logo.png", {1, 2, 3, 4}}}};
    test::PluginPackage files{source};
};

TEST_F(ContractPackageTest, ReadsTheFilesOfAPackageOfAPlugin) {
    {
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
        EXPECT_EQ(files.getReleases(), 0);
    }

    // The package lets the object of the plugin go once as it ends.
    EXPECT_EQ(files.getReleases(), 1);
}

} // namespace haylen::io
