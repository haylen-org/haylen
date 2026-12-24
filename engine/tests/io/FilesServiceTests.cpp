#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/io/FilesClient.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/io/MountsClient.hpp"
#include "haylen/io/PackageClient.hpp"
#include "haylen/io/PackageReaderClient.hpp"
#include "support/EngineFixture.hpp"
#include "support/Owners.hpp"
#include "support/PluginPackage.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::io {

// Plugins and language runtimes of any language read the files of the app through `haylen.io.Files`, such as the banks of a sound engine.
class FilesServiceTest : public ::testing::Test {
  protected:
    [[nodiscard]] static std::string readAll(const PackageReaderClient& reader) {
        const varn::dataview::DataView view = varn::dataview::DataView::allocate(static_cast<std::size_t>(reader.getSize()));
        const std::uint64_t count = reader.read(0, view.handle());
        reader.release();
        return {reinterpret_cast<const char*>(view.data()), static_cast<std::size_t>(count)};
    }

    [[nodiscard]] static HaylenResult failureOf(const FilesClient& files, std::string_view path) {
        try {
            files.open(path).release();
            return HAYLEN_RESULT_OK;
        } catch (const core::ContractError& failure) {
            return failure.getResult();
        }
    }

    static void collect(void* user, const void* item) {
        const PackageClient::File file = PackageClient::File::fromC(*static_cast<const HaylenIoPackageFile*>(item));
        static_cast<std::vector<std::string>*>(user)->emplace_back(file.path);
    }

    MemoryPackage modFiles{"castle-mod", {{"content/banks/city.bank", {'m', 'o', 'd'}}}};
    test::PluginPackage mod{modFiles};
    test::EngineFixture fixture{{{"content/banks/city.bank", "city"}, {"content/banks/sea.bank", "sea waves"}, {"source/tiny/enemies.tiny", "log enemies"}}};
};

TEST_F(FilesServiceTest, APluginReadsTheFilesOfTheAppAndOfItsMounts) {
    fixture.frames(1);
    core::Engine& engine = fixture.engine();
    const auto files = engine.getClient<FilesClient>();
    EXPECT_TRUE(files.exists("banks/sea.bank"));
    EXPECT_EQ(files.getSize("banks/sea.bank"), 9U);
    EXPECT_EQ(readAll(files.open("banks/sea.bank")), "sea waves");

    std::vector<std::string> banks;
    files.list("banks", {.write = &FilesServiceTest::collect, .user = &banks});
    EXPECT_EQ(banks, (std::vector<std::string>{"banks/city.bank", "banks/sea.bank"}));

    engine.getClient<MountsClient>().add("castle-mod", mod.getClient(), test::Owners::make(engine));
    EXPECT_EQ(readAll(files.open("banks/city.bank")), "mod");
}

TEST_F(FilesServiceTest, ALanguageRuntimeReadsItsSourcesFromThePackage) {
    fixture.frames(1);
    const PackageClient package = fixture.engine().getClient<FilesClient>().getPackage();
    EXPECT_EQ(readAll(package.open("source/tiny/enemies.tiny")), "log enemies");
    EXPECT_FALSE(package.exists("source/tiny/bosses.tiny"));
}

TEST_F(FilesServiceTest, TellsAMissingFileFromABadPath) {
    fixture.frames(1);
    const auto files = fixture.engine().getClient<FilesClient>();
    EXPECT_FALSE(files.exists("banks/forest.bank"));
    EXPECT_EQ(failureOf(files, "banks/forest.bank"), HAYLEN_RESULT_NOT_FOUND);
    EXPECT_EQ(failureOf(files, "../haylen.json"), HAYLEN_RESULT_INVALID);
}

} // namespace haylen::io
